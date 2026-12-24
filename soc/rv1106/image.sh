# shellcheck shell=bash disable=SC2034 # read by platform/package-steps.sh
# What the root file system and the SD card image of the PicoKVM Lite have of their own.
console=ttyS2
chip_programs=(etc/init.d/nanokvm-modules usr/libexec/nanokvm/usb-role)
chip_files=(usr/share/nanokvm/edid/default.bin usr/lib/nanokvm/boot/boot.once)
# The boot ROM reads the memory setup and the SPL from sector 64, and the SPL reads U-Boot from 16384. U-Boot has no
# second copy: no package writes it.
sd_image=(--board picokvm-lite --name PicoKVM-Lite --start 32768
    --raw "$img/idbloader.img@64" --raw "$img/u-boot.img@16384")
