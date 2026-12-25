# shellcheck shell=bash disable=SC2034 # read by platform/package-steps.sh
# What the root file system and the SD card image of the SG2002 have of their own.
chip_programs=(usr/sbin/nkos-board-probe usr/sbin/nkos-board-select
    usr/libexec/nanokvm/hardware usr/libexec/nanokvm/board-config usr/libexec/nanokvm/hwcrypto)
chip_files=(usr/lib/nanokvm-tpu/models/screen.cvimodel)
check_chip_root() {
    # nanokvm-musl replaces Alpine's musl; both installed would share the dynamic linker.
    local db=$1/lib/apk/db/installed
    check_present 'rootfs: nanokvm-musl is not installed' -x 'P:nanokvm-musl' "$db"
    check_absent "rootfs: Alpine's musl is installed" -x 'P:musl' "$db"
    [ "$(readlink "$1/lib/libc.musl-riscv64.so.1")" = ld-musl-riscv64.so.1 ] || {
        echo "rootfs: the C library is not nanokvm-musl's" >&2; exit 1; }
}
# The first boot finds out which board it is on. U-Boot imports two variables from uEnv.txt before the autoboot
# countdown (uboot/defconfig, CONFIG_PREBOOT).
sd_image=(--board detect --boot-file "$img/fip.bin" --boot-file "$repo/soc/sg2002/uEnv.txt")
