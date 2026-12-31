#!/bin/bash
# The modules for the root file system in OUT/modules/lib: the kernel's, from OUT/kernel (build-kernel.sh), and the
# SDIO Wi-Fi of the board, an AIC8801 or AIC8800D80: the SG2002 system's driver with its patches, the firmware of the
# AIC8800 chips and the regulatory database, from the sources the SG2002 build pins (platform/build.sh fetches and
# checks them).
# Usage: build-modules.sh OUT
set -eo pipefail
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
out=$(realpath -e "${1:?output directory}")
chip=ax630c
source "$here/../../platform/chip/functions.sh"
fetch aic8800 regdb
ksrc=$out/kernel/linux kout=$out/kernel/build
. "$here/kernel-make.sh"

modules=$out/modules wifi=$out/wifi
rm -rf "$modules" "$wifi" "$wifi.git" "$wifi.fw"
cp -r "$out/kernel/modules" "$modules"
unpack_git aic8800 src/SDIO/driver_fw/driver/aic8800 "$wifi"
apply_patches "$wifi" "$repo/parts/aic8800"
wmake=("${kmake[@]}" M="$wifi" CONFIG_PLATFORM_UBUNTU=n CONFIG_SDIO_BT=y CONFIG_AIC8800_BTLPM_SUPPORT=n
    CONFIG_USE_FW_REQUEST=y)
(cd "$wifi" && PWD=$wifi "${wmake[@]}" modules >/dev/null)
(cd "$wifi" && PWD=$wifi "${wmake[@]}" INSTALL_MOD_PATH="$modules" INSTALL_MOD_STRIP=1 modules_install >/dev/null)
fw=$modules/lib/firmware
# The driver looks in aic8800_sdio/<chip>; AIC8801 and D80 share one directory (soc/sg2002/build-steps.sh, firmware).
for dir in aic8800 aic8800D80 aic8800D80N aic8800D80X2 aic8800DC; do
    unpack_git aic8800 "src/SDIO/driver_fw/fw/$dir" "$wifi.fw/$dir"
done
mkdir -p "$fw/aic8800_sdio"
twice=$(cd "$wifi.fw" && ls aic8800 aic8800D80 | grep . | sort | uniq -d)
[ -z "$twice" ] || { echo "AIC firmware name in both aic8800 and aic8800D80: $twice" >&2; exit 1; }
cp -r "$wifi.fw/aic8800" "$fw/aic8800_sdio/aic8800_and_aic8800D80"
cp "$wifi.fw/aic8800D80"/* "$fw/aic8800_sdio/aic8800_and_aic8800D80/"
cp -r "$wifi.fw"/{aic8800D80N,aic8800D80X2,aic8800DC} "$fw/aic8800_sdio/"
tar -xJf "$(archive regdb)" -C "$fw" --strip-components=1 --wildcards '*/regulatory.db' '*/regulatory.db.p7s'
# The name of this set of modules on a device (rootfs/nkos-slots).
(cd "$modules" && find lib/modules -type f -print0 | LC_ALL=C sort -z | xargs -0 sha256sum) | sha256sum | cut -c1-16 > "$out/modules.id"
mv "$out/modules.id" "$modules/id"
