#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>

#include <linux/i2c-dev.h>
#include <linux/i2c.h>
#include <sys/ioctl.h>
#include <sys/file.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <time.h>

#include "nanokvm_update_edid.h"
#include "../../mpi/nanokvm_receiver_lock.h"
#include "../../mpi/nanokvm_i2c.h"
#include "../../mpi/nanokvm_receiver_recovery.h"


int client = -1;
// UXC is physically qualified for repeated-START; C/D keep their framing.
static int combined_i2c;
static int select_receiver(chip_version_t chip)
{
    combined_i2c = chip == CHIP_LT6911UXC;
    if (combined_i2c && nanokvm_i2c_capable(client) < 0) return -1;
    return ioctl(client, I2C_SLAVE, I2C_ADDRESS);
}

// =======================================================================================================

int get_edid_from_file(const char *filename, uint8_t *edid_data, uint16_t *edid_size) {
    FILE *file = fopen(filename, "rb");
    if (!file) {
        perror("Failed to open EDID file");
        return -1;
    }

    *edid_size = fread(edid_data, 1, EDID_BUFFER_SIZE, file);
    int extra = fgetc(file);
    int failed = ferror(file);
    if (fclose(file) != 0) failed = 1;
    if (failed || extra != EOF) {
        fprintf(stderr, "EDID file read failed or exceeds %d bytes\n", EDID_BUFFER_SIZE);
        return -1;
    }
    return 0;
}

int check_edid(uint8_t *edid_data, uint16_t edid_size)
{
    uint16_t i;
    // Check if the EDID data length is valid
    if (edid_size != EDID_BUFFER_SIZE) {
        fprintf(stderr, "EDID data length is not %d bytes\n", EDID_BUFFER_SIZE);
        return -1; // EDID data length is not enough
    }

    // Check EDID header
    if (edid_data[0] != 0x00 || edid_data[1] != 0xFF ||
        edid_data[2] != 0xFF || edid_data[3] != 0xFF ||
        edid_data[4] != 0xFF || edid_data[5] != 0xFF ||
        edid_data[6] != 0xFF || edid_data[7] != 0x00) {
        fprintf(stderr, "EDID header is invalid\n");
        return -1; // EDID header is invalid
    }

    // First 128 Bytes checksum
    uint8_t checksum1 = 0;
    for (i = 0; i < 127; i++) {
        checksum1 += edid_data[i];
    }
    checksum1 = 0x100 - checksum1; // Reverse
    if (checksum1 != edid_data[127]) {
        // Checksum for first 128 bytes is incorrect
        fprintf(stderr, "Checksum for first 128 bytes is incorrect\n");
        return -1;
    }

    // Second 128 Bytes checksum
    uint8_t checksum2 = 0;
    for (i = 128; i < 255; i++) {
        checksum2 += edid_data[i];
    }
    checksum2 = 0x100 - checksum2; // Reverse
    if (checksum2 != edid_data[255]) {
        // Checksum for second 128 bytes is incorrect
        fprintf(stderr, "Checksum for second 128 bytes is incorrect\n");
        return -1;
    }

    return 0; // EDID is valid
}

// =======================================================================================================

static int maintenance_lock(void)
{
    return nanokvm_receiver_lock(NANOKVM_RECEIVER_CONTROL_TIMEOUT_MS); /* Whole operation. */
}

int NanoKVM_PCIe_HDMI_Reset(chip_version_t chip)
{
    /* The nanokvm-hdmi-reset driver owns the line; no global GPIO fallback. */
    int fd = open("/sys/bus/platform/devices/hdmi-reset/pulse", O_WRONLY | O_CLOEXEC);
    if (fd < 0) return -1;
    int ret = nanokvm_reset_level(fd, 1);
    int saved = ret ? errno : 0;
    if (close(fd) < 0 && !ret) { ret = -1; saved = errno; }
    if (ret) { errno = saved; return ret; }
    // The pulse driver's own release delay is not a firmware-ready guarantee.
    // Programming is already blocking; wait before its first register access.
    return nanokvm_receiver_wait_ready_for(chip == CHIP_LT6911UXC ? 'u' :
        chip == CHIP_LT6911D ? 'd' : 'c');
}

// =======================================================================================================

// Qualified UXC uses one ioctl; C/D retain separate bank/register IO. Do not
// replay failed writes: even a short result may already have affected flash.
int i2c_write_byte(uint8_t offset, uint8_t reg, uint8_t data)
{
    return combined_i2c ? nanokvm_i2c_write(client, I2C_ADDRESS, offset, reg, &data, 1)
        : nanokvm_i2c_write_legacy(client, offset, reg, &data, 1);
}
int i2c_write_bytes(uint8_t offset, uint8_t reg, const uint8_t *data, size_t len)
{
    return combined_i2c ? nanokvm_i2c_write(client, I2C_ADDRESS, offset, reg, data, len)
        : nanokvm_i2c_write_legacy(client, offset, reg, data, len);
}
int i2c_read_byte(uint8_t offset, uint8_t reg, uint8_t *data)
{
    return combined_i2c ? nanokvm_i2c_read(client, I2C_ADDRESS, offset, reg, data, 1)
        : nanokvm_i2c_read_legacy(client, offset, reg, data, 1);
}
int i2c_read_bytes(uint8_t offset, uint8_t reg, uint8_t *data, size_t len)
{
    return combined_i2c ? nanokvm_i2c_read(client, I2C_ADDRESS, offset, reg, data, len)
        : nanokvm_i2c_read_legacy(client, offset, reg, data, len);
}

// =======================================================================================================

int lt6911_enable(void) {
    // Enable the LT6911UXC by writing to the appropriate register
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0xEE, 0x01) != 0) {
        fprintf(stderr, "Failed to enable LT6911UXC\n");
        return -1;
    }
    return 0;
}

int lt6911_disable(void) {
    // Disable the LT6911UXC by writing to the appropriate register
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0xEE, 0x00) != 0) {
        fprintf(stderr, "Failed to disable LT6911UXC\n");
        return -1;
    }
    return 0;
}

// =======================================================================================================

int lt6911uxc_edid_write(uint8_t *edid_data, uint16_t edid_size)
{
    uint8_t i;
    uint8_t chip_data[16] = {0};
    uint8_t wr_count = edid_size / LT6911UXC_WR_SIZE + 1;
    uint8_t version_str[32] = {0};

    fprintf(stdout, "Writing EDID....\n");

    // Start
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0xFF, 0x80) != 0) return -1;
    if (lt6911_enable() != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5E, 0xDF) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x58, 0x00) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x59, 0x51) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x10) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x00) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x58, 0x21) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0xFF, 0x80) != 0) return -1;
    if (lt6911_enable() != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x80) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x84) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x80) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5B, 0x01) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5C, 0x80) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5D, 0x00) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x81) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x80) != 0) return -1;
    // Waiting for erasure
    usleep(500000);

    if (i2c_read_byte(LT6911_SYS3_OFFSET, 0x08, chip_data) != 0) return -1;
    if (chip_data[0] != 0xEE) {
        fprintf(stderr, "Unsupported chip version\n");
        return -1;
    }
    if (i2c_write_byte(LT6911_SYS3_OFFSET, 0x08, 0xAE) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS3_OFFSET, 0x08, 0xEE) != 0) return -1;
    // Write
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0xFF, 0x80) != 0) return -1;
    if (lt6911_enable() != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x84) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x80) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x84) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x80) != 0) return -1;
    for (i = 0; i < wr_count; i++) {
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5E, 0xDF) != 0) return -1;
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x20) != 0) return -1;
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x00) != 0) return -1;
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x58, 0x21) != 0) return -1;
        if (i != wr_count-1) {
            if (i2c_write_bytes(LT6911_SYS_OFFSET, 0x59, edid_data+(LT6911UXC_WR_SIZE*i), LT6911UXC_WR_SIZE) != 0) return -1;
        } else {
            if (i2c_write_bytes(LT6911_SYS_OFFSET, 0x59, version_str, LT6911UXC_WR_SIZE) != 0) return -1;
        }
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5B, 0x01) != 0) return -1;
        if (i != wr_count-1) {
            if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5C, 0x80) != 0) return -1;
            if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5D, 0x00+(LT6911UXC_WR_SIZE*i)) != 0) return -1;
        } else {
            if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5C, 0x81) != 0) return -1;
            if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5D, 0x00) != 0) return -1;
        }
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5E, 0xC0) != 0) return -1;
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x90) != 0) return -1;
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x80) != 0) return -1;
        if (i != wr_count-1) {
            if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x84) != 0) return -1;
        } else {
            if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x88) != 0) return -1;
        }
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x80) != 0) return -1;
    }
    if (i2c_read_byte(LT6911_SYS3_OFFSET, 0x08, chip_data) != 0) return -1;
    if (chip_data[0] != 0xEE) return -1;
    if (i2c_write_byte(LT6911_SYS3_OFFSET, 0x08, 0xAE) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS3_OFFSET, 0x08, 0xEE) != 0) return -1;

    fprintf(stdout, "EDID write completed\n");

    return 0;
}

int lt6911uxc_edid_read(uint8_t *edid_data, uint16_t edid_size)
{
    uint8_t i;
    uint8_t wr_count = edid_size / LT6911UXC_WR_SIZE;

    // Read EDID data from LT6911UXC
    fprintf(stdout, "Reading EDID...\n");
    // Read
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0xFF, 0x80) != 0) return -1;
    if (lt6911_enable() != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x84) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x80) != 0) return -1;
    for (i = 0; i < wr_count; i++) {
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5E, 0x5F) != 0) return -1;
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0xA0) != 0) return -1;
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x80) != 0) return -1;
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5B, 0x01) != 0) return -1;
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5C, 0x80) != 0) return -1;
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5D, 0x00+(LT6911UXC_WR_SIZE*i)) != 0) return -1;
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x90) != 0) return -1;
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x80) != 0) return -1;
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x58, 0x21) != 0) return -1;
        if (i2c_read_bytes(LT6911_SYS_OFFSET, 0x5F, edid_data+(LT6911UXC_WR_SIZE*i), LT6911UXC_WR_SIZE) != 0) return -1;
    }

    return 0;
}

int lt6911c_edid_write(uint8_t *edid_data, uint16_t edid_size)
{
    uint8_t i;
    uint8_t chip_data[16] = {0};
    uint8_t wr_count = edid_size / LT6911C_WR_SIZE;

    fprintf(stdout, "Writing EDID....\n");

    // Start
    if (lt6911_enable() != 0) return -1;
    if (i2c_read_bytes(LT6911_SYS4_OFFSET, 0x00, chip_data, 2) != 0) return -1;
    if (chip_data[0] != 0x16 || chip_data[1] != 0x05) {
        fprintf(stderr, "Unsupported chip version\n");
        return -1;
    }
    if (lt6911_disable() != 0) return -1;

    usleep(100000);

    if (i2c_write_byte(LT6911_SYS_OFFSET, 0xFF, 0x80) != 0) return -1;
    if (lt6911_enable() != 0) return -1;
    if (i2c_read_bytes(LT6911_SYS4_OFFSET, 0x00, chip_data, 2) != 0) return -1;
    if (chip_data[0] != 0x16 || chip_data[1] != 0x05) {
        fprintf(stderr, "Unsupported chip version\n");
        return -1;
    }
    if (lt6911_disable() != 0) return -1;

    if (i2c_write_byte(LT6911_SYS_OFFSET, 0xFF, 0x80) != 0) return -1;
    if (lt6911_enable() != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x82) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5E, 0xC0) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x58, 0x00) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x59, 0x51) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x92) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x82) != 0) return -1;

    if (i2c_write_byte(LT6911_SYS_OFFSET, 0xFF, 0x80) != 0) return -1;
    if (lt6911_enable() != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x82) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x86) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x82) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5B, 0x01) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5C, 0x80) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5D, 0x00) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x83) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x82) != 0) return -1;

    // waiting to clean
    usleep(500000);
    if (i2c_read_byte(LT6911_SYS2_OFFSET, 0x02, chip_data) != 0) return -1;
    if (chip_data[0] != 0xFF) {
        fprintf(stderr, "Clean Error\n");
        return -1;
    }
    if (i2c_write_byte(LT6911_SYS2_OFFSET, 0x02, 0xDF) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS2_OFFSET, 0x02, 0xFF) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0xFF, 0x80) != 0) return -1;
    if (lt6911_enable() != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x86) != 0) return -1;

    for (i = 0; i < wr_count; i++) {
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x82) != 0) return -1;
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x86) != 0) return -1;
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x82) != 0) return -1;
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5E, 0xEF) != 0) return -1;
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0xA2) != 0) return -1;
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x82) != 0) return -1;
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x58, 0x01) != 0) return -1;
        if (i2c_write_bytes(LT6911_SYS_OFFSET, 0x59, edid_data+(LT6911C_WR_SIZE*i), LT6911C_WR_SIZE) != 0) return -1;
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5B, 0x01) != 0) return -1;
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5C, 0x80) != 0) return -1;
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5D, 0x00+(LT6911C_WR_SIZE*i)) != 0) return -1;
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5E, 0xE0) != 0) return -1;
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x92) != 0) return -1;
    }
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x82) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x8A) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x82) != 0) return -1;
    if (i2c_read_byte(LT6911_SYS2_OFFSET, 0x02, chip_data) != 0) return -1;
    if (chip_data[0] != 0xFF) return -1;
    if (i2c_write_byte(LT6911_SYS2_OFFSET, 0x02, 0xDF) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS2_OFFSET, 0x02, 0xFF) != 0) return -1;

    fprintf(stdout, "EDID write completed\n");

    return 0;
}

int lt6911c_edid_read(uint8_t *edid_data, uint16_t edid_size)
{
    uint8_t i;
    uint8_t wr_count = edid_size / LT6911C_WR_SIZE;

    // Read EDID data from LT6911UXC
    fprintf(stdout, "Reading EDID...\n");
    // Read

    if (i2c_write_byte(LT6911_SYS_OFFSET, 0xFF, 0x80) != 0) return -1;
    if (lt6911_enable() != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x86) != 0) return -1;
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x82) != 0) return -1;

    for (i = 0; i < wr_count; i++) {
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5E, 0x6F) != 0) return -1;
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0xA2) != 0) return -1;
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x82) != 0) return -1;
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5B, 0x01) != 0) return -1;
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5C, 0x80) != 0) return -1;
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5D, 0x00+(LT6911C_WR_SIZE*i)) != 0) return -1;
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x92) != 0) return -1;
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x5A, 0x82) != 0) return -1;
        if (i2c_write_byte(LT6911_SYS_OFFSET, 0x58, 0x01) != 0) return -1;
        if (i2c_read_bytes(LT6911_SYS_OFFSET, 0x5F, edid_data+(LT6911C_WR_SIZE*i), LT6911C_WR_SIZE) != 0) return -1;
    }

    return 0;
}

int lt6911d_str_read(uint8_t *str)
{
    fprintf(stdout, "Reading LT6911D version data...\n");

    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0xEE, 0x01) != 0) return -1;
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5E, 0xDF) != 0) return -1;
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x58, 0x00) != 0) return -1;
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x59, 0x50) != 0) return -1;
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x10) != 0) return -1;
    usleep(1000);
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x00) != 0) return -1;
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x58, 0x21) != 0) return -1;
    if (i2c_write_byte(LT6911D_DATA_OFFSET, 0x03, 0xBF) != 0) return -1;
    usleep(1000);
    if (i2c_write_byte(LT6911D_DATA_OFFSET, 0x03, 0xFF) != 0) return -1;
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x04) != 0) return -1;
    usleep(1000);
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x00) != 0) return -1;
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5E, 0x5F) != 0) return -1;
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x20) != 0) return -1;
    usleep(1000);
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x00) != 0) return -1;
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5B, 0x00) != 0) return -1;
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5C, 0x81) != 0) return -1;
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5D, 0x00) != 0) return -1;
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x10) != 0) return -1;
    usleep(1000);
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x00) != 0) return -1;
    if (i2c_read_bytes(LT6911D_MANAGE_OFFSET, 0x5F, str, LT6911D_WR_SIZE) != 0) return -1;
    usleep(10000);
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x08) != 0) return -1;
    usleep(1000);
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x00) != 0) return -1;
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x58, 0x00) != 0) return -1;

    return 0;
}

int lt6911d_edid_write(uint8_t *edid_data, uint16_t edid_size)
{
    uint8_t i;
    uint8_t wr_count = edid_size / LT6911D_WR_SIZE + 1;
    // The version data is in the sector the write erases: it is read once,
    // before the first erase, so that writing the old EDID back after a
    // failed write also restores it.
    static uint8_t version_str[LT6911D_WR_SIZE];
    static int version_read;

    if (!version_read) {
        if (lt6911d_str_read(version_str) != 0) {
            fprintf(stderr, "Failed to read LT6911D version data\n");
            return -1;
        }
        version_read = 1;
    }

    fprintf(stdout, "Writing EDID....\n");

    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0xEE, 0x01) != 0) return -1;
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5E, 0xDF) != 0) return -1;
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x58, 0x00) != 0) return -1;
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x59, 0x50) != 0) return -1;
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x10) != 0) return -1;
    usleep(1000);
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x00) != 0) return -1;
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x58, 0x21) != 0) return -1;
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x04) != 0) return -1;
    usleep(1000);
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x00) != 0) return -1;
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5B, 0x00) != 0) return -1;
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5C, 0x80) != 0) return -1;
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5D, 0x00) != 0) return -1;
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x01) != 0) return -1;
    usleep(1000);
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x00) != 0) return -1;
    usleep(600000);

    for (i = 0; i < wr_count; i++) {
        if (i2c_write_byte(LT6911D_DATA_OFFSET, 0x03, 0xBF) != 0) return -1;
        usleep(1000);
        if (i2c_write_byte(LT6911D_DATA_OFFSET, 0x03, 0xFF) != 0) return -1;
        if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x04) != 0) return -1;
        usleep(1000);
        if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x00) != 0) return -1;
        if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5E, 0xDF) != 0) return -1;
        if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x20) != 0) return -1;
        usleep(1000);
        if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x00) != 0) return -1;
        if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x58, 0x21) != 0) return -1;
        if (i != wr_count - 1) {
            if (i2c_write_bytes(LT6911D_MANAGE_OFFSET, 0x59, edid_data + (LT6911D_WR_SIZE * i), LT6911D_WR_SIZE) != 0) return -1;
        } else {
            if (i2c_write_bytes(LT6911D_MANAGE_OFFSET, 0x59, version_str, LT6911D_WR_SIZE) != 0) return -1;
        }
        if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5B, 0x00) != 0) return -1;
        if (i != wr_count - 1) {
            if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5C, 0x80) != 0) return -1;
        } else {
            if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5C, 0x81) != 0) return -1;
        }
        if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5D, 0x00 + (LT6911D_WR_SIZE * i)) != 0) return -1;
        if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x10) != 0) return -1;
        usleep(5000);
        if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x00) != 0) return -1;
        usleep(10000);
    }
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x08) != 0) return -1;
    usleep(1000);
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x00) != 0) return -1;
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x58, 0x00) != 0) return -1;

    fprintf(stdout, "EDID write completed\n");

    return 0;
}

int lt6911d_edid_read(uint8_t *edid_data, uint16_t edid_size)
{
    uint8_t i;
    uint8_t wr_count = edid_size / LT6911D_WR_SIZE;

    fprintf(stdout, "Reading EDID...\n");

    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0xEE, 0x01) != 0) return -1;
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5E, 0xDF) != 0) return -1;
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x58, 0x00) != 0) return -1;
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x59, 0x50) != 0) return -1;
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x10) != 0) return -1;
    usleep(1000);
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x00) != 0) return -1;
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x58, 0x21) != 0) return -1;
    for (i = 0; i < wr_count; i++) {
        if (i2c_write_byte(LT6911D_DATA_OFFSET, 0x03, 0xBF) != 0) return -1;
        usleep(1000);
        if (i2c_write_byte(LT6911D_DATA_OFFSET, 0x03, 0xFF) != 0) return -1;
        if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x04) != 0) return -1;
        usleep(1000);
        if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x00) != 0) return -1;
        if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5E, 0x5F) != 0) return -1;
        if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x20) != 0) return -1;
        usleep(1000);
        if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x00) != 0) return -1;
        if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5B, 0x00) != 0) return -1;
        if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5C, 0x80) != 0) return -1;
        if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5D, 0x00 + (LT6911D_WR_SIZE * i)) != 0) return -1;
        if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x10) != 0) return -1;
        usleep(1000);
        if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x00) != 0) return -1;
        if (i2c_read_bytes(LT6911D_MANAGE_OFFSET, 0x5F, edid_data + (LT6911D_WR_SIZE * i), LT6911D_WR_SIZE) != 0) return -1;
        usleep(10000);
    }
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x08) != 0) return -1;
    usleep(1000);
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x5A, 0x00) != 0) return -1;
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0x58, 0x00) != 0) return -1;

    return 0;
}

// =======================================================================================================

/* Called while maintenance owns the receiver, before closing its I2C fd. */
static int finish_receiver(chip_version_t chip, int result)
{
    int primary = result != 0 ? errno : 0;
    uint8_t page = chip == CHIP_LT6911D ? LT6911D_MANAGE_OFFSET : LT6911_SYS_OFFSET;
    if (i2c_write_byte(page, 0xee, 0) != 0) {
        fprintf(stderr, "Failed to release receiver register access\n");
        result = -1;
    }
    if (close(client) != 0) result = -1;
    client = -1;
    if (primary) errno = primary;
    return result;
}

static long ms_since(const struct timespec *start)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (now.tv_sec - start->tv_sec) * 1000L + (now.tv_nsec - start->tv_nsec) / 1000000L;
}

// The HDMI input as the receiver measures it: 1 with a locked signal of a
// known size (*width x *height), 0 without, -1 when it cannot be read.
typedef int (*hdmi_input_fn)(int *width, int *height);

typedef enum {
    REPLUG_DROPPED,    // the source had a signal and dropped it: it reads the EDID again
    REPLUG_NO_SOURCE,  // no signal before HPD went low: the source reads the EDID when it comes
    REPLUG_UNCONFIRMED // the signal stayed, or could not be read: the source may keep the old EDID
} replug_result_t;

static int replug_done(replug_result_t result) { return result != REPLUG_UNCONFIRMED; }

// A software cable replug keeps HPD low from start until the source has
// dropped the link, for 2 s at least and 6 s at most. signal: input() before
// HPD went low (1 signal, 0 none: no link to drop, -1 unreadable).
static replug_result_t hold_hpd_low(hdmi_input_fn input, const struct timespec *start, int signal)
{
    int width = 0, height = 0;
    long dropped = -1;
    if (signal == 0) {
        fprintf(stdout, "No HDMI input before HPD low\n");
        while (ms_since(start) < 2000) usleep(100000);
        return REPLUG_NO_SOURCE;
    }
    if (signal < 0) {
        fprintf(stderr, "Cannot read the HDMI input before HPD low\n");
        while (ms_since(start) < 2000) usleep(100000);
        return REPLUG_UNCONFIRMED;
    }
    for (;;) {
        long t = ms_since(start);
        if (dropped < 0 && input(&width, &height) == 0) dropped = t;
        if (t >= 6000 || (t >= 2000 && dropped >= 0)) break;
        usleep(100000);
    }
    if (dropped >= 0) {
        fprintf(stdout, "HDMI link dropped %ld ms after HPD low\n", dropped);
        return REPLUG_DROPPED;
    }
    fprintf(stderr, "HDMI link did not drop while HPD was low\n");
    return REPLUG_UNCONFIRMED;
}

// A marker file on flash: it survives a reboot, as the receiver's state does.
// Written whole to a temporary file, synced and renamed over the marker, then
// the directory is synced: a failed or cut-short write leaves the earlier
// marker (or none), never a partial one.
static int write_marker(const char *path, const char *text)
{
    char tmp[256], dir[256];
    if (snprintf(tmp, sizeof(tmp), "%s.tmp", path) >= (int)sizeof(tmp)) { errno = ENAMETOOLONG; return -1; }
    snprintf(dir, sizeof(dir), "%s", path);
    char *slash = strrchr(dir, '/');
    if (slash == dir) slash[1] = '\0';
    else if (slash) *slash = '\0';
    else snprintf(dir, sizeof(dir), ".");
    int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    if (fd < 0) return -1;
    size_t len = strlen(text);
    int ret = len == 0 || write(fd, text, len) == (ssize_t)len ? 0 : -1;
    if (ret == 0) ret = fsync(fd);
    if (close(fd) != 0) ret = -1;
    if (ret == 0) ret = rename(tmp, path);
    if (ret != 0) {
        int saved = errno;
        unlink(tmp);
        errno = saved;
        return -1;
    }
    int dfd = open(dir, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (dfd < 0) return -1;
    ret = fsync(dfd);
    if (close(dfd) != 0) ret = -1;
    return ret;
}

static void clear_marker(const char *path)
{
    if (unlink(path) != 0 && errno != ENOENT)
        fprintf(stderr, "Failed to remove %s: %s\n", path, strerror(errno));
}

// After HPD goes high: waits up to 6 s for the source to return and prints the
// size the receiver measures. A source that stays out (switched off, asleep)
// is reported, not an error.
static void await_hdmi_input(hdmi_input_fn input)
{
    int width = 0, height = 0;
    struct timespec start;
    clock_gettime(CLOCK_MONOTONIC, &start);
    for (;;) {
        long t = ms_since(&start);
        if (input(&width, &height) == 1) {
            fprintf(stdout, "HDMI input %dx%d %ld ms after HPD high\n", width, height, t);
            return;
        }
        if (t >= 6000) break;
        usleep(100000);
    }
    fprintf(stdout, "No HDMI input 6 s after HPD high\n");
}

// The LT6911D's input size from its page E0 telemetry, read without opening
// register access (0xEE), as capture reads it: the firmware keeps running.
static int lt6911d_input(int *width, int *height)
{
    uint8_t h[2] = {0}, v[2] = {0};
    if (i2c_read_bytes(0xE0, 0x8C, h, 2) != 0 || i2c_read_bytes(0xE0, 0x8E, v, 2) != 0) return -1;
    unsigned hw = (unsigned)(h[0] << 8 | h[1]), vh = (unsigned)(v[0] << 8 | v[1]);
    if (!hw || !vh || hw == 0xFFFF || vh == 0xFFFF) return 0;
    *width = (int)hw * 2;
    *height = (int)vh;
    return 1;
}

// The LT6911D's firmware drives HPD (0xE808 bit 6) together with the input
// termination (0xE29D: 0x04 on, 0xA4 off), as it does on plug and unplug.
static int lt6911d_set_hpd(int high)
{
    uint8_t value = 0;
    int ret = i2c_write_byte(LT6911D_MANAGE_OFFSET, 0xEE, 0x01);
    if (ret == 0) ret = i2c_read_byte(0xE8, 0x08, &value);
    if (ret == 0) ret = i2c_write_byte(0xE8, 0x08, high ? (value | 0x40) : (value & ~0x40));
    if (ret == 0) ret = i2c_write_byte(0xE2, 0x9D, high ? 0x04 : 0xA4);
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0xEE, 0x00) != 0) ret = -1;
    return ret;
}

// A software cable replug of an LT6911D. Register access (0xEE = 1) holds off
// the firmware's handling of input events: a mode change the source made
// during an EDID write was missed, and the receiver kept the old timing and
// sent no frames until the cable was reconnected (measured on a Cube, in
// either direction). After a flash write the firmware reconnects the source
// by itself about 1.5 s after register access ends, and the source reads the
// new EDID, but the receiver can keep measuring the old mode: going from
// 2560x1440 to 1920x1080 on a Cube, it reported 2560x1440 until the replug
// below. With the firmware running, HPD and the termination are dropped until
// the source has dropped the link (about 0.65 s on a Cube) and restored: the
// source reads the EDID again, and the firmware measures the mode it sends
// (about 1.8 s after HPD high).
static int lt6911d_replug(void)
{
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0xEE, 0x00) != 0) return -1;
    // After the flash write the firmware needs a moment before it handles a
    // replug (at 0.2 s it did not; from a settled receiver it always did):
    // its own reconnect ends about 2.7 s after register access ends.
    sleep(3);
    int width = 0, height = 0;
    int signal = lt6911d_input(&width, &height);
    struct timespec start;
    clock_gettime(CLOCK_MONOTONIC, &start);
    int ret = lt6911d_set_hpd(0);
    replug_result_t result = hold_hpd_low(lt6911d_input, &start, signal);
    // Raised even when lowering failed half way: never leave the source out.
    if (lt6911d_set_hpd(1) != 0) ret = -1;
    await_hdmi_input(lt6911d_input);
    if (ret == 0 && !replug_done(result)) ret = -1;
    return ret;
}

// Present from before an LT6911D write until its replug completes. A retry of
// the same profile skips the flash write; with this file present it replugs
// again instead of reporting success while the source may still hold the old
// EDID. Kept on flash: a reboot does not reset a Cube's receiver.
#define LT6911D_REPLUG_PENDING "/var/lib/nanokvm/device/monitor_edid_replug_pending"

static int lt6911d_mark_replug_pending(void) { return write_marker(LT6911D_REPLUG_PENDING, ""); }
static void lt6911d_clear_replug_pending(void) { clear_marker(LT6911D_REPLUG_PENDING); }

// Completes a replug a failed earlier call left pending, or raises HPD and
// the termination when they were left off.
static int lt6911d_finish_pending_replug(void)
{
    if (access(LT6911D_REPLUG_PENDING, F_OK) == 0) {
        fprintf(stderr, "Previous HDMI reconnect did not complete; reconnecting\n");
        if (lt6911d_replug() != 0) return -1;
        lt6911d_clear_replug_pending();
        return 0;
    }
    uint8_t hpd = 0, termination = 0;
    int ret = i2c_write_byte(LT6911D_MANAGE_OFFSET, 0xEE, 0x01);
    if (ret == 0) ret = i2c_read_byte(0xE8, 0x08, &hpd);
    if (ret == 0) ret = i2c_read_byte(0xE2, 0x9D, &termination);
    if (i2c_write_byte(LT6911D_MANAGE_OFFSET, 0xEE, 0x00) != 0) ret = -1;
    if (ret != 0) return -1;
    if ((hpd & 0x40) && termination == 0x04) return 0;
    fprintf(stderr, "HDMI input was left disconnected; reconnecting\n");
    return lt6911d_set_hpd(1);
}

// The LT6911UXC's firmware copies the EDID from flash into its EDID memory
// only when it starts, and the source reads that memory. A Cube or Lite has no
// line to reset the receiver, so a new EDID is also written into the memory
// while the source sees the cable unplugged (HPD low). Register access as the
// capture code opens it: 0x80EE = 1, 0x8010 = 0 (the firmware watchdog).
static int uxc_open(void)
{
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0xEE, 0x01) != 0) return -1;
    return i2c_write_byte(LT6911_SYS_OFFSET, 0x10, 0x00);
}

// Called after every uxc_open, even a failed one: a failed write may have
// reached the chip.
static int uxc_close(int ret)
{
    if (i2c_write_byte(LT6911_SYS_OFFSET, 0xEE, 0x00) != 0) ret = -1;
    return ret;
}

// HPD is 0xB000 bit 0, as the firmware drives it during its start. Register
// access must be open: once it closes, the firmware drives HPD again (a
// cleared bit with access closed did not drop the source's link).
static int uxc_set_hpd(int high)
{
    uint8_t value = 0;
    int ret = i2c_read_byte(0xB0, 0x00, &value);
    if (ret == 0) ret = i2c_write_byte(0xB0, 0x00, high ? (value | 0x01) : (value & ~0x01));
    return ret;
}

// A signal the receiver has locked (0x86A3 = 0x55) and its size (0x85EA
// width, 0x85F0 height), as capture reads them; register access open.
static int uxc_input_open(int *width, int *height)
{
    uint8_t status = 0, h[2] = {0}, v[2] = {0};
    if (i2c_read_byte(0x86, 0xA3, &status) != 0) return -1;
    if (status != 0x55) return 0;
    if (i2c_read_bytes(0x85, 0xEA, h, 2) != 0 || i2c_read_bytes(0x85, 0xF0, v, 2) != 0) return -1;
    unsigned hw = (unsigned)(h[0] << 8 | h[1]), vh = (unsigned)(v[0] << 8 | v[1]);
    if (!hw || !vh || hw == 0xFFFF || vh == 0xFFFF) return 0;
    *width = (int)hw;
    *height = (int)vh;
    return 1;
}

// The same with the firmware running: register access only for the read.
static int uxc_input(int *width, int *height)
{
    int ret = uxc_open() == 0 ? uxc_input_open(width, height) : -1;
    if (uxc_close(0) != 0) return -1;
    return ret;
}

// The EDID memory: 0xB00B bit 2 low gives it to register access, 0xB00A
// selects a byte and 0xB0B0 reads or writes it. control: 0xB00B as the
// firmware keeps it (bit 2 set), written back after. Register access open.
static int uxc_memory(uint8_t *edid_data, int write, uint8_t control)
{
    int ret = i2c_write_byte(0xB0, 0x0B, control & ~0x04);
    for (int i = 0; ret == 0 && i < EDID_BUFFER_SIZE; i++) {
        ret = i2c_write_byte(0xB0, 0x0A, (uint8_t)i);
        if (ret == 0)
            ret = write ? i2c_write_byte(0xB0, 0xB0, edid_data[i]) : i2c_read_byte(0xB0, 0xB0, &edid_data[i]);
    }
    if (i2c_write_byte(0xB0, 0x0B, control) != 0) ret = -1;
    return ret;
}

static int edid_base_valid(const uint8_t *edid_data)
{
    static const uint8_t header[8] = {0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00};
    uint8_t sum = 0;
    for (int i = 0; i < 128; i++) sum += edid_data[i];
    return memcmp(edid_data, header, sizeof(header)) == 0 && sum == 0;
}

// The EDID memory update of an LT6911UXC, recorded on flash: a reboot does not
// reset a Cube's receiver. Written before 0xB00B is first changed and holding
// it as found, so a run cut short (killed, a failed register write, a link that
// did not drop) leaves the next one what to restore. Phase "read": only the
// memory was read; the next run restores 0xB00B and checks the receiver as
// usual. Phase "write", set once that check has passed and before HPD goes
// low: the next run also rewrites the memory and replugs, even though the
// memory may then not be a valid EDID or may already match.
#define UXC_REPLUG_PENDING "/var/lib/nanokvm/device/monitor_edid_memory_pending"

typedef enum { UXC_IDLE, UXC_READING, UXC_WRITING } uxc_phase_t;

// The phase with *control from the marker, UXC_IDLE without one; -1 for a
// marker that cannot be read (written whole by write_marker, so not partial).
static int uxc_pending(uint8_t *control)
{
    FILE *f = fopen(UXC_REPLUG_PENDING, "re");
    if (f == NULL) return errno == ENOENT ? UXC_IDLE : -1;
    unsigned value = 0;
    char phase[8] = {0};
    int ok = fscanf(f, "b00b=%x %7s", &value, phase) == 2 && value <= 0xFF && (value & 0x04);
    fclose(f);
    if (!ok) return -1;
    *control = (uint8_t)value;
    if (strcmp(phase, "read") == 0) return UXC_READING;
    if (strcmp(phase, "write") == 0) return UXC_WRITING;
    return -1;
}

static int uxc_mark(uint8_t control, uxc_phase_t phase)
{
    char text[24];
    snprintf(text, sizeof(text), "b00b=%02x %s\n", control, phase == UXC_WRITING ? "write" : "read");
    return write_marker(UXC_REPLUG_PENDING, text);
}

// Makes the source read edid_data, which the caller verified in the flash,
// from an LT6911UXC that runs: nothing when the EDID memory holds it, HPD is
// high and no earlier write was cut short; otherwise HPD low, the memory
// written and read back, HPD high. Register access stays open while HPD is
// low, and HPD stays low until the source has dropped the link (0.3-0.4 s
// after HPD low on a Cube), for 2 s at least and 6 s at most. HPD is raised on
// every path. Fails when the source had a signal and did not drop it: it may
// keep the old EDID, and the marker stays for the next run.
static int uxc_apply(const uint8_t *edid_data)
{
    uint8_t memory[EDID_BUFFER_SIZE] = {0}, control = 0, hpd = 0;
    int phase = uxc_pending(&control);
    if (phase < 0) {
        fprintf(stderr, "Cannot read %s\n", UXC_REPLUG_PENDING);
        return -1;
    }
    int writing = phase == UXC_WRITING;
    int ret = uxc_open();
    if (ret == 0 && phase == UXC_IDLE) {
        ret = i2c_read_byte(0xB0, 0x0B, &control);
        // The memory must be the firmware's before 0xB00B is recorded.
        if (ret == 0 && !(control & 0x04)) ret = -1;
        if (ret == 0 && uxc_mark(control, UXC_READING) != 0) {
            perror("Cannot record the EDID memory check; refusing to touch it");
            ret = -1;
        }
    }
    if (phase == UXC_READING) fprintf(stderr, "Restoring the EDID memory control after an interrupted check\n");
    // Also restores 0xB00B from the marker after an interrupted run.
    int got = ret == 0 ? uxc_memory(memory, 0, control) : -1;
    if (got == 0) got = i2c_read_byte(0xB0, 0x00, &hpd);
    // Unless a write was cut short, the memory must read as an EDID before
    // anything is written to it.
    if (got == 0 && !writing && !edid_base_valid(memory)) {
        fprintf(stderr, "The receiver's EDID memory does not hold a valid EDID; refusing to write it\n");
        uxc_close(0);
        clear_marker(UXC_REPLUG_PENDING);  // 0xB00B is restored
        return -1;
    }
    if (got != 0) {
        uxc_close(-1);
        fprintf(stderr, "Cannot read the receiver's EDID memory\n");
        return -1;
    }
    if (!writing && (hpd & 0x01) && memcmp(memory, edid_data, EDID_BUFFER_SIZE) == 0) {
        if (uxc_close(0) != 0) return -1;
        clear_marker(UXC_REPLUG_PENDING);
        puts("The receiver already serves this EDID");
        return 0;
    }
    if (writing) fprintf(stderr, "The previous EDID memory update did not complete; writing it again\n");
    else if (uxc_mark(control, UXC_WRITING) != 0) {
        perror("Cannot record the EDID memory update; refusing to write it");
        uxc_close(0);
        clear_marker(UXC_REPLUG_PENDING);  // 0xB00B is restored, nothing written
        return -1;
    }
    fprintf(stdout, "Reconnecting HDMI with the new EDID...\n");
    int width = 0, height = 0;
    int signal = uxc_input_open(&width, &height);
    struct timespec start;
    clock_gettime(CLOCK_MONOTONIC, &start);
    ret = uxc_set_hpd(0);
    if (ret == 0) {
        memcpy(memory, edid_data, EDID_BUFFER_SIZE);
        ret = uxc_memory(memory, 1, control);
    }
    if (ret == 0) ret = uxc_memory(memory, 0, control);
    if (ret == 0 && memcmp(memory, edid_data, EDID_BUFFER_SIZE) != 0) {
        fprintf(stderr, "The receiver's EDID memory does not hold the new EDID\n");
        ret = -1;
    }
    replug_result_t result = hold_hpd_low(uxc_input_open, &start, signal);
    // Raised even when an earlier step failed: never leave the source out.
    if (uxc_set_hpd(1) != 0) ret = -1;
    ret = uxc_close(ret);
    await_hdmi_input(uxc_input);
    if (ret == 0 && !replug_done(result)) ret = -1;
    if (ret == 0) clear_marker(UXC_REPLUG_PENDING);
    return ret;
}

static int lt6911_edid_read(chip_version_t chip_version, uint8_t *edid_data)
{
    if (chip_version == CHIP_LT6911UXC)
        return lt6911uxc_edid_read(edid_data, EDID_BUFFER_SIZE);
    if (chip_version == CHIP_LT6911C)
        return lt6911c_edid_read(edid_data, EDID_BUFFER_SIZE);
    if (chip_version == CHIP_LT6911D)
        return lt6911d_edid_read(edid_data, EDID_BUFFER_SIZE);
    fprintf(stderr, "Unknown chip version\n");
    return -1;
}

static int lt6911_edid_write(chip_version_t chip_version, uint8_t *edid_data)
{
    if (chip_version == CHIP_LT6911UXC)
        return lt6911uxc_edid_write(edid_data, EDID_BUFFER_SIZE);
    if (chip_version == CHIP_LT6911C)
        return lt6911c_edid_write(edid_data, EDID_BUFFER_SIZE);
    if (chip_version == CHIP_LT6911D)
        return lt6911d_edid_write(edid_data, EDID_BUFFER_SIZE);
    fprintf(stderr, "Unknown chip version\n");
    return -1;
}

// Content that may be written back after a failed write: a blank (erased)
// flash, or an EDID with a valid header and base block checksum. Anything
// else suggests a bad read, which must not be taken as the receiver's state.
static int edid_restorable(const uint8_t *edid_data)
{
    static const uint8_t header[8] = {0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00};
    int blank = 1;
    for (int i = 0; i < EDID_BUFFER_SIZE; i++) {
        if (edid_data[i] != 0xFF) {
            blank = 0;
            break;
        }
    }
    if (blank) return 1;
    if (memcmp(edid_data, header, sizeof(header)) != 0) return 0;
    uint8_t sum = 0;
    for (int i = 0; i < 128; i++) sum += edid_data[i];
    return sum == 0;
}

// Writes the EDID that was installed before a failed write and verifies it.
static int lt6911_edid_restore(chip_version_t chip_version, uint8_t *old_edid, int restorable)
{
    uint8_t edid_read_data[EDID_BUFFER_SIZE] = {0};
    if (!restorable) {
        fprintf(stderr, "EDID NOT RESTORED: no valid previous EDID; "
                        "write an EDID again before relying on HDMI input\n");
        return -1;
    }
    fprintf(stderr, "Writing the previous EDID back...\n");
    sleep(1);
    int ret = lt6911_edid_write(chip_version, old_edid);
    if (ret == 0) {
        sleep(1);
        ret = lt6911_edid_read(chip_version, edid_read_data);
    }
    if (ret != 0 || memcmp(old_edid, edid_read_data, EDID_BUFFER_SIZE) != 0) {
        fprintf(stderr, "EDID RESTORE FAILED: the receiver's EDID is in an unknown state; "
                        "write an EDID again before relying on HDMI input\n");
        return -1;
    }
    fprintf(stderr, "Previous EDID restored and verified; the EDID is unchanged\n");
    return 0;
}

#define UXC_NOT_APPLIED "The receiver's flash holds the new EDID, but the source does not have it yet; " \
    "power cycle the NanoKVM to apply it\n"

// replug: a Cube or Lite with an LT6911D or LT6911UXC, which has no receiver
// reset line; the new EDID reaches the source through a software replug.
int lt6911_edid_config(chip_version_t chip_version, uint8_t *edid_data, uint16_t edid_size, int replug)
{
    if (chip_version == CHIP_UNKNOWN)
    {
        fprintf(stderr, "Unknown chip version\n");
        return -1;
    }
    if (edid_size != EDID_BUFFER_SIZE) {
        fprintf(stderr, "EDID data length is not %d bytes\n", EDID_BUFFER_SIZE);
        return -1;
    }

    // open i2c device
    if ((client = open(I2C_DEVICE, O_RDWR)) < 0) {
        perror("Failed to open the i2c bus");
        return -1;
    }

    // // set the lt6911uxc address
    if (select_receiver(chip_version) < 0) {
        perror("Failed to acquire bus access and/or talk to slave");
        close(client);
        return -1;
    }

    // Avoid wearing the receiver's flash when the requested profile is already
    // installed. A failed read is not permission to overwrite unknown state.
    uint8_t current_edid[EDID_BUFFER_SIZE] = {0};
    if (lt6911_edid_read(chip_version, current_edid) != 0) {
        fprintf(stderr, "Cannot read existing EDID; refusing to program\n");
        return finish_receiver(chip_version, -1);
    }
    if (memcmp(current_edid, edid_data, EDID_BUFFER_SIZE) == 0) {
        // The server matches this line (write_skipped in server-cpp/src/video/monitor.cpp).
        puts("Requested EDID already installed; flash write skipped");
        if (replug && chip_version == CHIP_LT6911D && lt6911d_finish_pending_replug() != 0) {
            fprintf(stderr, "Failed to reconnect HDMI; reconnect the HDMI cable\n");
            return finish_receiver(chip_version, -1);
        }
        // An earlier write may not have reached the EDID memory.
        if (replug && chip_version == CHIP_LT6911UXC && uxc_apply(edid_data) != 0) {
            fprintf(stderr, UXC_NOT_APPLIED);
            return finish_receiver(chip_version, -1);
        }
        return finish_receiver(chip_version, 0);
    }

    // The current content is kept to be written back if the write fails,
    // unless it is neither blank nor a valid EDID: then it may be a bad read,
    // and the new EDID is written without a way back.
    int restorable = edid_restorable(current_edid);
    if (!restorable)
        fprintf(stderr, "Existing EDID is neither blank nor valid; it cannot be restored if the write fails\n");

    if (replug && chip_version == CHIP_LT6911D && lt6911d_mark_replug_pending() != 0) {
        perror("Cannot record the pending HDMI reconnect; refusing to program");
        return finish_receiver(chip_version, -1);
    }

    // edid write
    if (lt6911_edid_write(chip_version, edid_data) != 0) {
        fprintf(stderr, "Failed to write EDID data\n");
        lt6911_edid_restore(chip_version, current_edid, restorable);
        return finish_receiver(chip_version, -1);
    }
    // sleep 1s
    sleep(1);

    // read edid data back
    uint8_t edid_read_data[EDID_BUFFER_SIZE] = {0};
    if (lt6911_edid_read(chip_version, edid_read_data) != 0) {
        fprintf(stderr, "Failed to read EDID data back\n");
        lt6911_edid_restore(chip_version, current_edid, restorable);
        return finish_receiver(chip_version, -1);
    }

    // check if the read data matches the written data
    if (memcmp(edid_data, edid_read_data, EDID_BUFFER_SIZE) != 0) {
        fprintf(stderr, "EDID data mismatch after write/read cycle\n");
        // print edid with 16*16 hex format
        fprintf(stderr, "Written EDID data:\n");
        for (int i = 0; i < EDID_BUFFER_SIZE; i++) {
            fprintf(stderr, "%02X ", edid_data[i]);
            if ((i + 1) % 16 == 0) {
                fprintf(stderr, "\n");
            }
        }
        fprintf(stderr, "\nRead EDID data:\n");
        for (int i = 0; i < EDID_BUFFER_SIZE; i++) {
            fprintf(stderr, "%02X ", edid_read_data[i]);
            if ((i + 1) % 16 == 0) {
                fprintf(stderr, "\n");
            }
        }
        lt6911_edid_restore(chip_version, current_edid, restorable);
        return finish_receiver(chip_version, -1);
    } else {
        fprintf(stdout, "EDID data verified successfully\n");
        if (replug && chip_version == CHIP_LT6911D) {
            if (lt6911d_replug() != 0) {
                fprintf(stderr, "Failed to reconnect HDMI; reconnect the HDMI cable\n");
                return finish_receiver(chip_version, -1);
            }
            lt6911d_clear_replug_pending();
        }
        if (replug && chip_version == CHIP_LT6911UXC && uxc_apply(edid_data) != 0) {
            fprintf(stderr, UXC_NOT_APPLIED);
            return finish_receiver(chip_version, -1);
        }
    }

    // close client
    return finish_receiver(chip_version, 0);
}

// Copies the receiver's EDID without writing it, with the same register
// sequence that programming uses to compare the installed EDID first.
static int lt6911_edid_dump(chip_version_t chip_version, uint8_t *edid_data)
{
    if ((client = open(I2C_DEVICE, O_RDWR)) < 0) {
        perror("Failed to open the i2c bus");
        return -1;
    }
    if (select_receiver(chip_version) < 0) {
        perror("Failed to acquire bus access and/or talk to slave");
        close(client);
        return -1;
    }
    int ret = -1;
    if (chip_version == CHIP_LT6911UXC)
        ret = lt6911uxc_edid_read(edid_data, EDID_BUFFER_SIZE);
    else if (chip_version == CHIP_LT6911C)
        ret = lt6911c_edid_read(edid_data, EDID_BUFFER_SIZE);
    else if (chip_version == CHIP_LT6911D)
        ret = lt6911d_edid_read(edid_data, EDID_BUFFER_SIZE);
    return finish_receiver(chip_version, ret);
}

// =======================================================================================================

// A Cube or Lite with an LT6911C applies a new EDID only after a power cycle;
// an LT6911D or LT6911UXC there is replugged in software (lt6911d_replug,
// uxc_apply).
static int needs_power_cycle(product_version_t product_version, chip_version_t chip_version) {
    return (product_version == PRODUCT_CUBE_A || product_version == PRODUCT_CUBE_B) &&
           chip_version == CHIP_LT6911C;
}

// Makes the source read the EDID in an LT6911UXC's flash, without writing the
// flash: after an update from a release that asked for a power cycle instead.
static int uxc_apply_installed(void)
{
    uint8_t flash[EDID_BUFFER_SIZE] = {0};
    if ((client = open(I2C_DEVICE, O_RDWR)) < 0) {
        perror("Failed to open the i2c bus");
        return -1;
    }
    if (select_receiver(CHIP_LT6911UXC) < 0) {
        perror("Failed to acquire bus access and/or talk to slave");
        close(client);
        return -1;
    }
    int ret = lt6911uxc_edid_read(flash, EDID_BUFFER_SIZE);
    if (ret == 0 && check_edid(flash, EDID_BUFFER_SIZE) != 0) ret = -1;
    if (ret != 0) fprintf(stderr, "Cannot read a valid EDID from the receiver's flash\n");
    // The flash read leaves register access open; the memory steps open their own.
    if (lt6911_disable() != 0) ret = -1;
    if (ret == 0) ret = uxc_apply(flash);
    return finish_receiver(CHIP_LT6911UXC, ret);
}

void print_warning(int power_cycle) {
    printf("\n=========================================================\n");
    printf("Incorrect EDID may cause issues such as \n");
    printf("inability to display images, please modify with caution\n");
    printf("=========================================================\n\n");

    if (power_cycle) {
        printf("\n==========================================================\n");
        printf("⚠️  WARNING: Hardware version detected as Cube/Lite!\n");
        printf("==========================================================\n");
        printf("After flashing, you MUST manually power cycle the device!\n");
        printf("Please ensure you can physically disconnect its power,\n");
        printf("NOT just remotely reboot it!!\n");
        printf("==========================================================\n\n");
    }
}

void print_success(int power_cycle) {
    printf("\n=========================================================\n");
    printf("✅  EDID update successful!\n");
    if (power_cycle) {
        printf("Please manually power cycle the device to apply changes.\n");
    }
    printf("=========================================================\n\n");
}

int get_user_confirmation() {
    char input[256];
    printf("Do you want to continue? (Y/N): \n");

    while (1) {

        if (fgets(input, sizeof(input), stdin) == NULL) {
            printf("\nInput error. Exiting.\n");
            return 0;
        }

        // 去除换行符
        input[strcspn(input, "\n")] = '\0';

        if (strlen(input) == 0) {
            continue; // 空输入，重新提示
        }

        // 转换为小写方便比较
        char choice = tolower(input[0]);

        if (choice == 'y') {
            return 1;
        } else if (choice == 'n') {
            return 0;
        } else {
            printf("Invalid input. Please enter Y or N.\n");
        }
    }
}

// =======================================================================================================

/* Same receive-byte transaction as i2cdetect -r, but keep the errno.
 * An adapter timeout at 0x44 is not a negative answer from a D board. */
static int receiver_ack(int fd, int addr)
{
    if (ioctl(fd, I2C_SLAVE, addr) < 0) return -1;
    union i2c_smbus_data data;
    struct i2c_smbus_ioctl_data request = {
        .read_write = I2C_SMBUS_READ, .size = I2C_SMBUS_BYTE, .data = &data
    };
    if (!ioctl(fd, I2C_SMBUS, &request)) return 1;
    return errno == ENXIO || errno == EREMOTEIO ? 0 : -1;
}

static const char *probe_receiver(int fd)
{
    int c = receiver_ack(fd, 0x2c);
    if (c < 0) return NULL;
    if (c) return "c";
    for (int i = 0; i < 3; ++i) {
        if (i && nanokvm_receiver_wait_ms(250)) return NULL;
        if (receiver_ack(fd, 0x2b) != 1) return NULL;
        int ux = receiver_ack(fd, 0x44);
        if (ux < 0) return NULL;
        if (ux) return "ux";
    }
    return "d";
}

static int detect_receiver(int pcie_start)
{
    int lock = maintenance_lock();
    if (lock < 0) { perror("receiver lock"); return 1; }
    int fd = open(I2C_DEVICE, O_RDWR | O_CLOEXEC);
    if (fd < 0) { perror(I2C_DEVICE); nanokvm_receiver_unlock(lock); return 1; }
    const char *model = probe_receiver(fd);
    // Only uncached PCIe boot may reset here, before the detector starts.
    // Runtime re-detection and EDID operations must never pulse a live input.
    if (!model && pcie_start && nanokvm_stuck_bus(errno)) {
        for (int i = 1; i < 3 && !model && nanokvm_stuck_bus(errno); ++i)
            model = probe_receiver(fd);
        if (!model && nanokvm_stuck_bus(errno)) {
            for (int deep = 0; deep <= 1; ++deep) {
                if (nanokvm_recover_pcie(NANOKVM_RECEIVER_C_SETTLE_MS, deep, NULL)) break;
                model = probe_receiver(fd);
                if (model || !nanokvm_stuck_bus(errno)) break;
            }
        }
    }
    // Preserve the transfer error through the hardware helper. Other failures
    // (including a busy EDID lock) must not authorize a receiver reset.
    const int result = model ? 0 : nanokvm_stuck_bus(errno) ? errno : 1;
    if (model) puts(model);
    else perror("HDMI receiver probe");
    close(fd);
    nanokvm_receiver_unlock(lock);
    return result;
}

int main(int argc, char *argv[]) {
    if (argc == 2 && !strcmp(argv[1], "--probe-receiver")) return detect_receiver(0);
    if (argc == 2 && !strcmp(argv[1], "--probe-pcie-start")) return detect_receiver(1);

    if (argc == 3 && strcmp(argv[1], "--check") == 0) {
        uint8_t data[EDID_BUFFER_SIZE];
        uint16_t size = 0;
        if (get_edid_from_file(argv[2], data, &size) || check_edid(data, size)) return 1;
        puts("EDID size, header and block checksums passed; no hardware access");
        return 0;
    }

    int accept_power_cycle = argc == 3 && strcmp(argv[1], "--accept-power-cycle") == 0;
    if (accept_power_cycle) { argv[1] = argv[2]; argc = 2; }

    // Check version
    chip_version_t chip_version = CHIP_UNKNOWN;
    product_version_t product_version = PRODUCT_UNKNOWN;
    char chip_version_str[32] = {0};
    char product_version_str[32] = {0};

    FILE *file = fopen(VERSION_PATH, "r");
    if (file == NULL) {
        fprintf(stderr, "Please upgrade to the latest system\n");
        return 1;
    }

    if (fgets(chip_version_str, sizeof(chip_version_str), file) == NULL) {
        fprintf(stderr, "Failed to read chip version\n");
        fclose(file);
        return 1;
    }
    fclose(file);

    file = fopen(PRODUCT_PATH, "r");
    if (file == NULL) {
        fprintf(stderr, "Please upgrade to the latest system\n");
        return 1;
    }

    if (fgets(product_version_str, sizeof(product_version_str), file) == NULL) {
        fprintf(stderr, "Failed to read product version\n");
        fclose(file);
        return 1;
    }
    fclose(file);

    chip_version_str[strcspn(chip_version_str, "\n")] = '\0';
    product_version_str[strcspn(product_version_str, "\n")] = '\0';

    if (strcmp(chip_version_str, "c") == 0) {
        fprintf(stdout, "Chip Version: LT6911C\n");
        chip_version = CHIP_LT6911C;
    } else if (strcmp(chip_version_str, "ux") == 0) {
        fprintf(stdout, "Chip Version: LT6911UXC\n");
        chip_version = CHIP_LT6911UXC;
    } else if (strcmp(chip_version_str, "d") == 0) {
        fprintf(stdout, "Chip Version: LT6911D\n");
        chip_version = CHIP_LT6911D;
    } else if (strcmp(chip_version_str, "ue") == 0) {
        fprintf(stderr, "Chip Version Error: UE version's edid can't be updated\n");
        return 1;
    } else {
        fprintf(stderr, "Chip Version Error: Unknown version\n");
        return 1;
    }

    if (strcmp(product_version_str, "alpha") == 0) {
        fprintf(stdout, "Product Version: CUBE_A\n");
        product_version = PRODUCT_CUBE_A;
    } else if (strcmp(product_version_str, "beta") == 0) {
        fprintf(stdout, "Product Version: CUBE_B\n");
        product_version = PRODUCT_CUBE_B;
    } else if (strcmp(product_version_str, "pcie") == 0) {
        fprintf(stdout, "Product Version : PCIE_A\n");
        product_version = PRODUCT_PCIE_A;
    } else {
        fprintf(stderr, "Product Version Error: Unknown version\n");
        return 1;
    }

    if (argc == 3 && strcmp(argv[1], "--dump") == 0) {
        // Read-only. PCIe receivers are reset around the read as around
        // programming; Cube receivers are read in place, as programming does.
        int lock_fd = maintenance_lock();
        if (lock_fd < 0) { perror("EDID maintenance lock"); return 1; }
        uint8_t edid[EDID_BUFFER_SIZE] = {0};
        if (product_version == PRODUCT_PCIE_A && NanoKVM_PCIe_HDMI_Reset(chip_version) < 0) { perror("HDMI reset failed"); return 1; }
        int ret = lt6911_edid_dump(chip_version, edid);
        if (product_version == PRODUCT_PCIE_A && NanoKVM_PCIe_HDMI_Reset(chip_version) < 0) { perror("HDMI reset failed"); return 1; }
        if (ret != 0) { fprintf(stderr, "Cannot read the receiver EDID\n"); return 1; }
        FILE *out = fopen(argv[2], "wb");
        if (out == NULL || fwrite(edid, 1, sizeof(edid), out) != sizeof(edid)) {
            perror("Failed to save the EDID copy");
            if (out != NULL) fclose(out);
            return 1;
        }
        if (fclose(out) != 0) { perror("Failed to save the EDID copy"); return 1; }
        puts("Receiver EDID copied; EDID was not written");
        return 0;
    }

    if (argc != 2) {
        fprintf(stderr, "Usage: %s EDID.bin | --reset-only | --apply-installed | --check EDID.bin | --dump COPY.bin\n", argv[0]);
        return 1;
    }
    int lock_fd = maintenance_lock();
    if (lock_fd < 0) { perror("EDID maintenance lock"); return 1; }

    if (strcmp(argv[1], "--apply-installed") == 0) {
        if (product_version == PRODUCT_PCIE_A || chip_version != CHIP_LT6911UXC) {
            fprintf(stderr, "Applying the installed EDID is for a Cube or Lite with an LT6911UXC\n");
            return 1;
        }
        if (uxc_apply_installed() != 0) { fprintf(stderr, UXC_NOT_APPLIED); return 1; }
        puts("Installed EDID applied; EDID was not written");
        return 0;
    }

    if (argc == 2 && strcmp(argv[1], "--reset-only") == 0) {
        if (product_version != PRODUCT_PCIE_A) {
            fprintf(stderr, "HDMI reset is available only for PCIe hardware\n");
            return 1;
        }
        if (NanoKVM_PCIe_HDMI_Reset(chip_version) < 0) { perror("HDMI reset failed"); return 1; }
        puts("HDMI reset completed; EDID was not written");
        return 0;
    }

    int power_cycle = needs_power_cycle(product_version, chip_version);
    print_warning(power_cycle);
    if (power_cycle) {
        if (!accept_power_cycle && get_user_confirmation() == 0) {
            return EXIT_FAILURE;
        }
    }

    // check command line arguments
    if (argc != 2) {
        fprintf(stderr, "Please enter the location of the EDID file using \"%s /path/to/edid.bin\"\n", argv[0]);
        return EXIT_FAILURE;
    }

    uint16_t edid_size = 0;
    uint8_t edid_data[EDID_BUFFER_SIZE] = {0};
    if (get_edid_from_file(argv[1], edid_data, &edid_size) != 0) {
        fprintf(stderr, "Failed to read EDID data from file %s\n", argv[1]);
        return EXIT_FAILURE;
    }
    if (check_edid(edid_data, edid_size) != 0) {
        fprintf(stderr, "EDID data is invalid\n");
        return EXIT_FAILURE;
    }
    fprintf(stdout, "EDID data loaded successfully from %s\n", argv[1]);

    if (product_version == PRODUCT_PCIE_A && NanoKVM_PCIe_HDMI_Reset(chip_version) < 0) {
        perror("HDMI reset failed");
        return EXIT_FAILURE;
    }

    // configure lt6911 edid
    // A Cube or Lite has no receiver reset line: a software replug follows
    // an LT6911D or LT6911UXC write.
    int replug = product_version != PRODUCT_PCIE_A && chip_version != CHIP_LT6911C;
    if (lt6911_edid_config(chip_version, edid_data, edid_size, replug) != 0) {
        fprintf(stderr, "Failed to configure LT6911 EDID\n");
        return EXIT_FAILURE;
    }

    if (product_version == PRODUCT_PCIE_A && NanoKVM_PCIe_HDMI_Reset(chip_version) < 0) {
        perror("HDMI reset failed");
        return EXIT_FAILURE;
    }

    print_success(power_cycle);

    return EXIT_SUCCESS;
}
