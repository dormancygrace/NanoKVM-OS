# shellcheck shell=bash
# pgo/kmod/pgo-flags.sh, sourced by platform/build.sh (modules) and pgo/build-kmods.sh: the execution profile flags
# of the profiled kernel modules, appended to their Makefiles below SRC (SRC/wifi: aic8800_bsp, aic8800_fdrv;
# SRC/ovpn; SRC/uvc: usb_f_uvc, the USB webcam function; SRC/uvcvideo: uvcvideo, the USB camera driver). Both builds lay the sources out the same way: a profile
# names each object by its path below SRC.
#   kmod_pgo MODE SRC PROFILE_DIR REPO
#   MODE  use: with the recorded profiles (soc/sg2002/modules/aic8800/profile/aic8800.gcda.tar.xz,
#         soc/sg2002/modules/ovpn/profile/ovpn.gcda.tar.xz, soc/sg2002/modules/uvc/profile/uvc.gcda.tar.xz,
#         soc/sg2002/modules/uvcvideo/profile/uvcvideo.gcda.tar.xz; or AIC8800_PROFILE, OVPN_PROFILE, UVC_PROFILE,
#         UVCVIDEO_PROFILE), unpacked into PROFILE_DIR; a
#         part without a profile builds as without one, byte for byte. generate: instrumented, each module publishing
#         its counters under /proc/nkgcov-MODULE (pgo/kmod/nkgcov.c). none: nothing.
# Sets KMOD_PGO_PARTS to the parts that got flags (of aic8800 ovpn uvc uvcvideo).

# kmod_stable_names KSRC KBUILD SRC: the links pgo/kmod/stable-cc.sh writes the kernel's paths through, in the
# directory each profiled part is built in. Sets KMOD_CC_WRAPPER, to put before the compiler (CC) of those builds.
# Without them a profile fits only where the trees lay when it was recorded.
kmod_stable_names() {
    local ksrc=$1 kbuild=$2 src=$3 dir
    for dir in wifi ovpn uvc uvcvideo; do
        [ -d "$src/$dir" ] || continue
        # Kbuild names the trees by their real paths.
        ln -sfn "$(realpath "$ksrc")" "$src/$dir/.nk-ksrc"
        ln -sfn "$(realpath "$kbuild")" "$src/$dir/.nk-kbuild"
    done
    # shellcheck disable=SC2034 # used by the builds that source this file
    KMOD_CC_WRAPPER=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/stable-cc.sh
}

_kmod_pgo_module() {  # MODE REPO DIR MODULE INIT_OBJECT FLAGS [OBJECT NOT TO PROFILE]
    # Only the module's own objects (not aic8800_btsdio, built in aic8800_fdrv's directory).
    printf '\nccflags-y += %s\n' "$6" >> "$3/Makefile"
    [ -z "${7:-}" ] || printf 'CFLAGS_REMOVE_%s += %s\n' "$7" "$6" >> "$3/Makefile"
    [ "$1" = generate ] || return 0
    # Instrumented: three objects around the module's own, its module_init wrapped to publish their counters.
    cp "$2"/pgo/kmod/nkgcov*.[ch] "$3/"
    # shellcheck disable=SC2016 # Make variables, written as they are
    printf '%s-y := nkgcov_begin.o $(%s-y) nkgcov.o nkgcov_end.o\nCFLAGS_%s += -include $(src)/nkgcov.h\n' \
        "$4" "$4" "$5" >> "$3/Makefile"
}

kmod_pgo() {
    local mode=$1 src=$2 prof=$3 repo=$4 flags part archive
    KMOD_PGO_PARTS=
    case $mode in
    none) return 0 ;;
    generate)
        # Counters only on the arcs; each object names its .gcda by its path below SRC, under /nkgcov.
        flags="-fprofile-arcs -fprofile-info-section -fprofile-update=prefer-atomic -fno-tree-loop-im -fprofile-dir=/nkgcov -fprofile-prefix-path=$src" ;;
    use)
        flags="-fprofile-use -fprofile-dir=$prof -fprofile-prefix-path=$src -fprofile-correction -Wmissing-profile -Wno-error=missing-profile -Wno-error=coverage-mismatch" ;;
    *) echo "kmod_pgo: MODE generate, use or none" >&2; return 2 ;;
    esac
    for part in aic8800 ovpn uvc uvcvideo; do
        if [ "$mode" = use ]; then
            case $part in
            aic8800) archive=${AIC8800_PROFILE:-$repo/soc/sg2002/modules/aic8800/profile/aic8800.gcda.tar.xz} ;;
            ovpn) archive=${OVPN_PROFILE:-$repo/soc/sg2002/modules/ovpn/profile/ovpn.gcda.tar.xz} ;;
            uvc) archive=${UVC_PROFILE:-$repo/soc/sg2002/modules/uvc/profile/uvc.gcda.tar.xz} ;;
            uvcvideo) archive=${UVCVIDEO_PROFILE:-$repo/soc/sg2002/modules/uvcvideo/profile/uvcvideo.gcda.tar.xz} ;;
            esac
            [ -f "$archive" ] || continue
            mkdir -p "$prof"
            tar -xJf "$archive" -C "$prof" || return 1
        fi
        case $part in
        aic8800)
            _kmod_pgo_module "$mode" "$repo" "$src/wifi/aic8800_bsp" aic8800_bsp aic_bsp_main.o "$flags" || return 1
            _kmod_pgo_module "$mode" "$repo" "$src/wifi/aic8800_fdrv" aic8800_fdrv rwnx_main.o "$flags" btsdio.o || return 1 ;;
        ovpn)
            _kmod_pgo_module "$mode" "$repo" "$src/ovpn" ovpn main.o "$flags" || return 1 ;;
        uvc)
            _kmod_pgo_module "$mode" "$repo" "$src/uvc" usb_f_uvc f_uvc.o "$flags" || return 1 ;;
        uvcvideo)
            _kmod_pgo_module "$mode" "$repo" "$src/uvcvideo" uvcvideo uvc_driver.o "$flags" || return 1 ;;
        esac
        KMOD_PGO_PARTS="$KMOD_PGO_PARTS $part"
    done
}
