// SPDX-License-Identifier: BSD-2-Clause
#include <console.h>
#include <drivers/serial8250_uart.h>
#include <initcall.h>
#include <io.h>
#include <kernel/delay.h>
#include <mm/core_memprot.h>
#include <platform_config.h>

#define PERIPH 0x04870000
#define UART0 0x04880000
#define ENGINE 0x04900000
#define RESET_STATE 0x18
#define RESET_SET 0xd8
#define RESET_CLEAR 0xdc
#define CE_RESETS GENMASK_32(8, 4)
#define CONTROL 0x3f00
#define STATUS 0x3fe0
#define CRC_BUSY BIT(8)
#define CRC_OK BIT(9)
#define WRITTEN BIT(20)
#define CHECKED BIT(22)
#define ACCEPTED BIT(23)
#define FATAL BIT(31)
#define HEADER 256
#define FW_SIZE 78528
#define RAM_START 0x4000
#define RAM_END 0x17800

extern const uint32_t eip130_fw[];
register_phys_mem_pgdir(MEM_AREA_IO_SEC, PERIPH, 0x1000);
register_phys_mem_pgdir(MEM_AREA_IO_SEC, ENGINE, RAM_END);

/* On a warm boot the public engine can already report 0x80000400
 * before the first firmware write. Pulse only its five reset lines
 * once in this state. Never retry an image rejected by this boot. */
static TEE_Result prepare_engine(vaddr_t p, vaddr_t e, uint32_t *status)
{
	uint32_t val = 0;

	if (IO_READ32_POLL_TIMEOUT(e + STATUS, val, !(val & CRC_BUSY),
				   0, 100000))
		return TEE_ERROR_BUSY;
	if (val == (FATAL | BIT(10))) {
		EMSG("EIP-130: initial status %#" PRIx32 ", resetting", val);
		io_write32(p + RESET_SET, CE_RESETS);
		if ((io_read32(p + RESET_STATE) & CE_RESETS) != CE_RESETS) {
			io_write32(p + RESET_CLEAR, CE_RESETS);
			return TEE_ERROR_BAD_STATE;
		}
		udelay(10);
		io_write32(p + RESET_CLEAR, CE_RESETS);
		if (io_read32(p + RESET_STATE) & CE_RESETS)
			return TEE_ERROR_BAD_STATE;
		udelay(10);
		if (IO_READ32_POLL_TIMEOUT(e + STATUS, val,
					   !(val & CRC_BUSY) && (val & (CRC_OK | FATAL)),
					   0, 100000))
			return TEE_ERROR_BUSY;
	}
	if ((val & (FATAL | CRC_OK)) != CRC_OK) {
		EMSG("EIP-130: startup status %#" PRIx32, val);
		return TEE_ERROR_BAD_STATE;
	}
	*status = val;
	return TEE_SUCCESS;
}

/* Boot the public engine before BL33. Mailbox 1 carries the validation
 * token. U-Boot and Linux use mailbox 2 after the firmware is running. */
static TEE_Result start_engine(void)
{
	vaddr_t p = (vaddr_t)phys_to_virt(PERIPH, MEM_AREA_IO_SEC, 0x1000);
	vaddr_t e = (vaddr_t)phys_to_virt(ENGINE, MEM_AREA_IO_SEC, RAM_END);
	uint32_t status = 0;
	unsigned int off = 0;
	TEE_Result res = TEE_SUCCESS;

	if (!p || !e)
		return TEE_ERROR_BAD_STATE;
	io_write32(p + 0xb0, BIT(0));
	io_write32(p + 0xb8, BIT(1));
	io_write32(p + 0xc0, BIT(12));
	io_write32(p + RESET_CLEAR, CE_RESETS);
	udelay(10);
	if (!(io_read32(p + 4) & BIT(0)) || !(io_read32(p + 8) & BIT(1)) ||
	    !(io_read32(p + 12) & BIT(12)) || (io_read32(p + RESET_STATE) & CE_RESETS))
		return TEE_ERROR_BAD_STATE;
	res = prepare_engine(p, e, &status);
	if (res)
		return res;
	if (!(status & (WRITTEN | CHECKED | ACCEPTED))) {
		io_write32(e + CONTROL, BIT(2));
		if (!(io_read32(e + CONTROL) & BIT(2)))
			return TEE_ERROR_BUSY;
		if (io_read32(e + CONTROL) & 3) {
			io_write32(e + CONTROL, BIT(3));
			return TEE_ERROR_BUSY;
		}
		for (off = 0; off < HEADER; off += 4)
			io_write32(e + off, eip130_fw[off / 4]);
		io_write32(e + CONTROL, BIT(0));
		io_write32(e + CONTROL, BIT(3));
		for (off = RAM_START; off < RAM_END; off += 4) {
			unsigned int pos = HEADER + off - RAM_START;

			io_write32(e + off, pos < FW_SIZE ? eip130_fw[pos / 4] : 0);
		}
		dsb();
		io_write32(e + STATUS, WRITTEN);
	}
	if (IO_READ32_POLL_TIMEOUT(e + STATUS, status, status & (CHECKED | FATAL),
				    0, 500000) ||
	    (status & (FATAL | CRC_OK | CHECKED | ACCEPTED)) !=
			(CRC_OK | CHECKED | ACCEPTED)) {
		EMSG("EIP-130 rejected firmware (%#" PRIx32 ")", status);
		return TEE_ERROR_BAD_STATE;
	}
	IMSG("EIP-130: firmware accepted");
	return TEE_SUCCESS;
}
driver_init(start_engine);

static struct serial8250_uart_data uart;
register_phys_mem_pgdir(MEM_AREA_IO_SEC, UART0, SERIAL8250_UART_REG_SIZE);

void plat_console_init(void)
{
	serial8250_uart_init(&uart, UART0, 208000000, 115200);
	register_serial_console(&uart.chip);
}
