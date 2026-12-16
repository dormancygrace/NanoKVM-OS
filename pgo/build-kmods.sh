#!/bin/bash
# pgo/build-kmods.sh MODE OUTPUT: the Wi-Fi driver (aic8800_bsp, aic8800_fdrv), OpenVPN's data channel offload (ovpn),
# the USB webcam function (usb_f_uvc) and the USB camera driver (uvcvideo) built as the platform build builds them, for
# pgo.py record and measure kmods (pgo/README.md).
#   MODE  generate: instrumented (-fprofile-arcs; each module publishes its counters under /proc/nkgcov-MODULE,
#         pgo/kmod/nkgcov.c: the kernel needs no CONFIG_GCOV_KERNEL); use: with the committed profiles (or
#         AIC8800_PROFILE, OVPN_PROFILE, UVC_PROFILE, UVCVIDEO_PROFILE); none: without.
# The environment:
#   KERNEL     the kernel directory of a platform build (src: the patched sources, build: the configured and built
#              tree); the modules load only into the kernel built there
#   TOOLCHAIN  buildroot-output/host of a platform build
#   DOWNLOADS  the download cache (aic8800.tar; default ~/build/nanokvm-os/cache/downloads)
#   JOBS       parallel jobs
# OUTPUT gets aic8800_bsp.ko, aic8800_fdrv.ko, ovpn.ko, usb_f_uvc.ko and uvcvideo.ko (stripped of debug information, as
# installed), each part's build log (aic8800.log, ovpn.log, uvc.log, uvcvideo.log) and, with profiles, profile-fit.json for each part.
set -euo pipefail
mode=$1 out=$2
repo=$(cd "$(dirname "$0")/.." && pwd)
: "${KERNEL:?the kernel directory of a platform build}" "${TOOLCHAIN:?buildroot-output/host of a platform build}"
: "${DOWNLOADS:=$HOME/build/nanokvm-os/cache/downloads}" "${JOBS:=$(nproc)}"
case $mode in generate|use|none) ;; *) echo "MODE: generate, use or none" >&2; exit 2 ;; esac
cross=$TOOLCHAIN/bin/riscv64-buildroot-linux-musl-
ksrc=$(realpath "$KERNEL/src")
rm -rf "$out"
mkdir -p "$out/src"
out=$(realpath "$out")
src=$out/src
# A copy of the built tree: building external modules must not touch the platform build's own.
cp -a "$KERNEL/build" "$out/kbuild"
kbuild=$out/kbuild

# The sources, as platform/build.sh prepares them.
scratch=$(mktemp -d)
tar -xf "$DOWNLOADS/aic8800.tar" -C "$scratch"
mkdir -p "$src/wifi"
cp -rL "$scratch/src/SDIO/driver_fw/driver/aic8800/." "$src/wifi/"
rm -rf "$scratch"
for p in "$repo"/soc/sg2002/modules/aic8800/*.patch; do patch -s -p1 --fuzz=0 -d "$src/wifi" < "$p"; done
cp -r "$ksrc/drivers/net/ovpn" "$src/ovpn"
. "$repo/pgo/kmod/uvc-source.sh"
uvc_source "$ksrc" "$src/uvc"
uvcvideo_source "$ksrc" "$src/uvcvideo"

# The profile flags, as platform/build.sh gives them (pgo/kmod/pgo-flags.sh).
. "$repo/pgo/kmod/pgo-flags.sh"
kmod_pgo "$mode" "$src" "$out/profile" "$repo"
kmod_stable_names "$ksrc" "$kbuild" "$src"
isa=$(python3 "$repo/scripts/nanokvm_cpu_profile.py" kernel)
maps="-ffile-prefix-map=$ksrc=./linux -ffile-prefix-map=$kbuild=./linux-build -ffile-prefix-map=$src=./modules"
build() {  # DIR ARGS...
    local dir=$1 cc=${cross}gcc; shift
    [ ! -L "$dir/.nk-ksrc" ] || cc="$KMOD_CC_WRAPPER $cc"
    (cd "$dir" && PWD=$dir make -C "$ksrc" O="$kbuild" ARCH=riscv CROSS_COMPILE="$cross" CC="$cc" \
        "KCFLAGS=$isa $maps" M="$dir" "$@" -j"$JOBS" modules)
}
# One log per part: each profile's fit report counts the warnings of its own modules only.
build "$src/wifi" CONFIG_PLATFORM_UBUNTU=n CONFIG_SDIO_BT=y CONFIG_AIC8800_BTLPM_SUPPORT=n CONFIG_USE_FW_REQUEST=y \
    > "$out/aic8800.log" 2>&1 || { grep -E "error|Error" "$out/aic8800.log" | head -20 >&2; exit 1; }
build "$src/ovpn" CONFIG_OVPN=m > "$out/ovpn.log" 2>&1 || { grep -E "error|Error" "$out/ovpn.log" | head -20 >&2; exit 1; }
build "$src/uvc" CONFIG_USB_F_UVC=m > "$out/uvc.log" 2>&1 || { grep -E "error|Error" "$out/uvc.log" | head -20 >&2; exit 1; }
build "$src/uvcvideo" CONFIG_USB_VIDEO_CLASS=m > "$out/uvcvideo.log" 2>&1 ||
    { grep -E "error|Error" "$out/uvcvideo.log" | head -20 >&2; exit 1; }
for ko in "$src/wifi/aic8800_bsp/aic8800_bsp.ko" "$src/wifi/aic8800_fdrv/aic8800_fdrv.ko" "$src/ovpn/ovpn.ko" \
          "$src/uvc/usb_f_uvc.ko" "$src/uvcvideo/uvcvideo.ko"; do
    "${cross}strip" --strip-debug -o "$out/${ko##*/}" "$ko"
done
if [ "$mode" = use ]; then
    for part in $KMOD_PGO_PARTS; do
        case $part in
        aic8800) rel=soc/sg2002/modules/aic8800/profile/aic8800.gcda.tar.xz profile=${AIC8800_PROFILE:-} ;;
        ovpn) rel=soc/sg2002/modules/ovpn/profile/ovpn.gcda.tar.xz profile=${OVPN_PROFILE:-} ;;
        uvc) rel=soc/sg2002/modules/uvc/profile/uvc.gcda.tar.xz profile=${UVC_PROFILE:-} ;;
        uvcvideo) rel=soc/sg2002/modules/uvcvideo/profile/uvcvideo.gcda.tar.xz profile=${UVCVIDEO_PROFILE:-} ;;
        esac
        python3 "$repo/pgo/profile_fit.py" "$part" "${profile:-$repo/$rel}" "${profile:-$rel}" "$out/$part.log" \
            > "$out/profile-fit-$part.json"
    done
fi
ls -l "$out"/*.ko
