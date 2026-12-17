#!/bin/bash
# NanoKVM OS build: everything in the SD card image, from the inputs pinned in
# sources.lock and ../soc/sg2002/sources.lock.
#
#   platform/build.sh [-o OUTPUT] [-j JOBS] [-e ECKEY | -d | -u] [STEP...]
#
# Steps, in order (default: all of them):
#   fetch      download and verify every pinned input
#   fetch-web  download and verify only the Node and pnpm archives
#   fetch-firmware  download and verify only the board firmware inputs
#   toolchain  Buildroot 2026.11: cross toolchain, host tools, initramfs userland
#   kernel     Linux 7.3.9 with kernel/*.patch, then ../soc/sg2002/kernel/*.patch and its config
#              (NANOKVM_KERNEL_PROFILE=debug adds its config-debug.fragment)
#   modules    out-of-tree modules; stage /lib/modules like nanokvm-kmod
#   uboot      U-Boot 2026.10 with uboot/*.patch and uboot/defconfig
#   opensbi    OpenSBI 1.9: SG2002 FW_DYNAMIC with embedded M-mode DT
#   fip        fip.bin: FSBL built with fsbl/*.patch, OpenSBI and U-Boot
#   initramfs  initramfs from boot/initramfs.list and the Buildroot userland
#   boot       board device trees and boot.sd images like nanokvm-kernel
#   native     SOPHGO media libraries, libkvm_mmf and libkvm
#   tpu        TPU runtime and the programs that run models on it
#   system     kvm_system board service
#   tools      devmem, nanokvm_update_edid, EDID profiles, board probe, webcam, USB audio,
#              exfatprogs, lolcat, OpenSSL and zlib-ng (also for the server)
#   server     NanoKVM-Server (server-cpp) and its helpers
#   web        web UI
#   firmware   Wi-Fi, regulatory and video codec firmware
#   hashes     write OUTPUT/images/SHA256SUMS, the hash of every output
#   payloads   contents of the NanoKVM packages, from packages.list
#   packages   signed APK repository of the OS packages
#   rootfs     Alpine 3.25 root file system with nanokvm-release
#   image      SD card image
# Not in the default list:
#   stock-installer  experimental stock offline/SSH migration package
#   source     write the corresponding-source archive of the outputs
#   clean      delete OUTPUT/apk-builder and OUTPUT/rootfs, whose files belong
#              to subordinate IDs (see packages)
#   toolchain-id  print the identity of the toolchain inputs (a cache key)
#   toolchain-check  verify that OUTPUT contains the matching installed SDK
#   cache-stats   show compiler-cache statistics for this output
#
# Outputs are in OUTPUT/images (default: build/platform/images), the
# APK repository and the SD card image in OUTPUT/release. The packages step
# signs packages and both indexes with -e ECKEY, an ECDSA P-256/P-384 private
# key NAME.key with NAME.pub next to it. The public key must already be in
# firmware/alpine/keys; old public keys remain trusted for historical packages.
# For local tests -d creates an EC test key in OUTPUT/keys. Such an image also
# trusts that test key: never publish it. -u, for the Release workflow, signs
# with a throwaway key made in OUTPUT/keys/build; the image trusts only the
# published keys, and scripts/sign-release.sh then signs the repository with
# the release key, outside the build. NANOKVM_KERNEL_PROFILE=debug builds
# the kernel and its modules with soc/sg2002/kernel/config-debug.fragment (release 7.3.9-nanokvm-os-rN-debug)
# and, with -d only, packages and an image that add soc/sg2002/debug-packages.
# With NANOKVM_PREVIOUS (the URL or directory of the
# published repository's riscv64/ with packages.json) a package whose content
# is unchanged keeps its published version and file (scripts/package-versions.py).
# NANOKVM_WERROR=0 keeps compiler warnings visible for diagnostics.
set -euo pipefail
export PATH=/usr/local/bin:/usr/bin:/bin:/usr/sbin:/sbin LC_ALL=C TZ=UTC
umask 022
here=$(cd "$(dirname "$0")" && pwd)
repo=$(dirname "$here")
out=${NANOKVM_PLATFORM_OUT:-$repo/build/platform}
jobs=$(nproc)
eckey=
devkey=
laterkey=
usage() { sed -n '2,/^set -euo pipefail/{ /^#/s/^# \{0,1\}//p; }' "$0" >&2; exit 2; }
while getopts o:j:e:duh opt; do
    case $opt in
        o) out=$OPTARG ;; j) jobs=$OPTARG ;; e) eckey=$(realpath "$OPTARG") ;;
        d) devkey=1 ;; u) laterkey=1 ;; *) usage ;;
    esac
done
[ "$(( ${eckey:+1} + ${devkey:+1} + ${laterkey:+1} + 0 ))" -le 1 ] || { echo "-e, -d and -u exclude each other" >&2; exit 2; }
shift $((OPTIND - 1))
out=$(realpath -m "$out")
source "$here/compiler-cache.sh"
configure_compiler_cache "$out"
export NANOKVM_WERROR=${NANOKVM_WERROR:-1}
linux_warnings=${KBUILD_EXTRA_WARN:-}
case "$NANOKVM_WERROR" in
    1) linux_warnings+=e ;;
    0) ;;
    *) echo "NANOKVM_WERROR must be 0 or 1" >&2; exit 2 ;;
esac
steps=("$@")
[ "${#steps[@]}" -gt 0 ] || steps=(fetch toolchain kernel modules uboot opensbi fip initramfs boot
    native tpu system tools server web firmware hashes payloads packages rootfs image)
kernel_profile=${NANOKVM_KERNEL_PROFILE:-release}
case "$kernel_profile" in
    release) ;;
    debug)
        # Debug packages and images are for test cards: test keys only, so
        # nothing built with the debug kernel can reach a published repository.
        case " ${steps[*]} " in
            *" payloads "* | *" packages "* | *" rootfs "* | *" image "* | *" stock-installer "*)
                [ -n "$devkey" ] || {
                    echo "NANOKVM_KERNEL_PROFILE=debug packages and images need -d (test keys)" >&2
                    exit 2
                } ;;
        esac ;;
    *) echo "NANOKVM_KERNEL_PROFILE: release or debug" >&2; exit 2 ;;
esac
# Fail before a long build, not at the signing steps.
case " ${steps[*]} " in
    *" packages "* | *" rootfs "*)
        [ -n "$devkey$eckey$laterkey" ] || {
            echo "APK signing key required: -e path/to/key.key, -d for a local EC test key, or -u" >&2
            exit 2
        }
        # Devices trust the keys of nanokvm-keys; a release key must be one of them.
        [ -z "$eckey" ] || "$repo/scripts/check-release-key.sh" "$eckey" || exit 2 ;;
esac
# Keep builds inside OUTPUT from finding an enclosing Git checkout.
export GIT_CEILING_DIRECTORIES=$out

release=7.3.9-nanokvm-os-r1
[ "$kernel_profile" = release ] || release=$release-debug
# Fixed build times keep identical inputs reproducible. The kernel timestamp
# is the upstream Linux 7.3.9 release date (00:00 UTC).
kernel_timestamp='Mon Dec 14 00:00:00 UTC 2026'
uboot_epoch=1788737047
# The kernel's CPU flags, asked for where the kernel and its modules are built.
kernel_isa() { python3 "$repo/scripts/nanokvm_cpu_profile.py" kernel; }
boards=(detect alpha beta pcie lite)

dl=$out/downloads
br=$out/buildroot
bo=$out/buildroot-output
host=$bo/host/bin
cross=$host/riscv64-buildroot-linux-musl-
img=$out/images
rel=$out/release
ksrc=$out/kernel/src
kbuild=$out/kernel/build

log() { printf '\n== %s\n' "$*"; }
# The pins: the shared ones, then those of this SoC. A name is in one file only.
# A function sets the list: the LLVM builder gets this file's functions, not its
# variables (soc/sg2002/llvm/base).
lock_files() { locks=("$here/sources.lock" "$repo/soc/sg2002/sources.lock"); }
lock_files
for f in "${locks[@]}"; do [ -f "$f" ] || { echo "Missing ${f#"$repo"/}" >&2; exit 1; }; done
lock() {
    local rows locks
    lock_files
    rows=$(awk -v n="$1" '$1 == n' "${locks[@]}")
    [ "$(printf '%s' "$rows" | grep -c .)" -le 1 ] || { echo "$1: pinned more than once in ${locks[*]#"$repo"/}" >&2; return 1; }
    printf '%s\n' "$rows" | grep . || true
}

# Git object id of a file or directory, independent of transport.
object_id() (
    if [ -f "$1" ]; then git hash-object --no-filters "$1"; exit; fi
    scratch=$(mktemp -d)
    trap 'rm -rf "$scratch"' EXIT
    export GIT_DIR=$scratch GIT_WORK_TREE=$1 GIT_INDEX_FILE=$scratch/index
    git init -q
    git -c core.autocrlf=false add -A -f .
    git write-tree
)

# Check that a Git archive in downloads/ holds the pinned objects.
check_git_archive() (
    local name=$1 archive=${2:-$dl/$1.tar} spec path id extra
    local -a selected=()
    scratch=$(mktemp -d)
    trap 'rm -rf "$scratch"' EXIT
    tar -xf "$archive" -C "$scratch" || exit 1
    read -r _ _ _ specs <<< "$(lock "$name")"
    for spec in $specs; do
        path=${spec%%=*} id=${spec#*=}
        [ "$(object_id "$scratch/$path")" = "$id" ] || { echo "$name: $path does not match $id" >&2; exit 1; }
        selected+=(-path "${scratch}/${path}" -prune -o)
    done
    # A full-tree pin covers every file. For a sparse pin, a restored archive
    # may still contain files from paths dropped from the lock.
    if [[ " $specs" != *" .="* ]]; then
        extra=$(find "$scratch" "${selected[@]}" ! -type d -print -quit) || exit 1
        [ -z "$extra" ] || { echo "$name: unpinned archive member ${extra#"$scratch"/}" >&2; exit 1; }
    fi
)

# Download a pinned archive: from its upstream URL, then from two mirrors that
# keep many upstream archives under the same file name. The pin decides whether
# a download is the archive; the host does not.
fetch_archive() { # FILE URL NAME PIN
    local file=$1 url=$2 name=$3 pin=$4 source
    for source in "$url" "https://sources.buildroot.net/$name/${url##*/}" \
            "https://distfiles.alpinelinux.org/distfiles/edge/${url##*/}"; do
        if curl -fsSL --retry 3 --connect-timeout 30 -o "$file.part" "$source" &&
                echo "$pin  $file.part" | sha256sum -c --quiet; then
            mv "$file.part" "$file"
            return
        fi
        echo "$name: no matching archive from $source" >&2
    done
    rm -f "$file.part"
    return 1
}

fetch() {
    local name url pin specs file clone paths
    mkdir -p "$dl"
    while read -r name url pin specs; do
        case $name in ''|'#'*) continue ;; esac
        if [ "$#" -gt 0 ]; then
            case " $* " in *" $name "*) ;; *) continue ;; esac
        fi
        if [[ $url != *.git ]]; then
            file=$dl/${url##*/}
            if ! { [ -f "$file" ] && echo "$pin  $file" | sha256sum -c --quiet > /dev/null 2>&1; }; then
                fetch_archive "$file" "$url" "$name" "$pin"
            fi
        elif ! [ -f "$dl/$name.tar" ] || ! check_git_archive "$name" 2>/dev/null; then
            clone=$(mktemp -d)
            paths=()
            for spec in $specs; do [ "${spec%%=*}" = . ] || paths+=("${spec%%=*}"); done
            git -C "$clone" init -q
            git -C "$clone" fetch -q --depth 1 --filter=blob:none "$url" "$pin"
            if [ "${#paths[@]}" -gt 0 ]; then
                git -C "$clone" sparse-checkout set --no-cone "${paths[@]/#//}"
            fi
            git -C "$clone" checkout -q FETCH_HEAD
            git -C "$clone" archive --format=tar -o "$dl/$name.tar.part" HEAD -- "${paths[@]}"
            rm -rf "$clone"
            check_git_archive "$name" "$dl/$name.tar.part"
            mv "$dl/$name.tar.part" "$dl/$name.tar"
        fi
        echo "$name: verified"
    done < <(cat "${locks[@]}")
}

# Unpack one path of a Git archive to a new directory, resolving symbolic
# links as the v2.0 module build did.
unpack_git() (
    local name=$1 path=$2 dest=$3
    scratch=$(mktemp -d)
    trap 'rm -rf "$scratch"' EXIT
    tar -xf "$dl/$name.tar" -C "$scratch"
    mkdir -p "$dest"
    cp -rL "$scratch/$path/." "$dest/"
)

# Apply <dir>/*.patch in name order, one directory after the other (the shared
# patches, then those of the SoC), then record the prepared tree in a
# separate <tree>.git, so a change can be saved as the next patch (README).
# The repository stays outside the tree to keep version strings unchanged.
# NANOKVM_PATCH_GIT=0 skips the record (CI: 0.8 GB less for the kernel and U-Boot).
apply_patches() {
    local tree=$1 dir patch
    shift
    for dir in "$@"; do
    for patch in "$dir"/*.patch; do
        # The LLVM release kernel uses the layout from its ThinLTO profile.
        if [[ -n ${llvm_build:-} && $tree == "$ksrc" ]]; then
            case ${patch##*/} in
                0088-*|0089-*|0107-*) continue ;;
            esac
        fi
        GIT_CEILING_DIRECTORIES=$(dirname "$tree") git -C "$tree" apply --whitespace=nowarn "$patch"
    done
    done
    rm -rf "$tree.git"
    [ "${NANOKVM_PATCH_GIT:-1}" != 0 ] || return 0
    git --git-dir="$tree.git" --work-tree="$tree" init -q
    git --git-dir="$tree.git" --work-tree="$tree" -c core.autocrlf=false add -A -f
    git --git-dir="$tree.git" --work-tree="$tree" -c gc.auto=0 -c user.name=platform -c user.email=platform@localhost \
        commit -q -m "${tree##*/}: upstream with ${*#"$repo"/}"
}

# Fingerprint of everything the toolchain step builds from: the pinned
# Buildroot archive, soc/sg2002/buildroot (source patches, defconfig, external
# recipes, package patches, BusyBox configuration), the userspace flags of the
# CPU profile with its name (recorded in the cpu-profile.json files of the
# compiled outputs) and this step's recipe. The defconfig's BR2_TARGET_OPTIMIZATION,
# which Buildroot builds its target packages with, must be those flags. The
# other fields of the profile (kernel, server, TPU, OpenSSL, ...) do not reach
# the toolchain, so changing them keeps it and its compiler cache namespace.
toolchain_id() {
    local flags defconfig
    flags=$(python3 "$repo/scripts/nanokvm_cpu_profile.py" userspace)
    defconfig=$(sed -n 's/^BR2_TARGET_OPTIMIZATION="\(.*\)"$/\1/p' "$repo/soc/sg2002/buildroot/configs/nanokvm_platform_defconfig")
    [ "$defconfig" = "$flags" ] || {
        echo "soc/sg2002/buildroot/configs/nanokvm_platform_defconfig: BR2_TARGET_OPTIMIZATION must be the userspace flags of soc/sg2002/cpu-profile.json: $flags" >&2
        return 1
    }
    { lock buildroot; object_id "$repo/soc/sg2002/buildroot"; echo "$flags"; python3 "$repo/scripts/nanokvm_cpu_profile.py" --name
      declare -f toolchain; } | sha256sum | cut -d' ' -f1
}

toolchain_stale() {
    echo "$1 was built from different toolchain inputs" >&2
    echo "  recorded: $(cat "$1")" >&2
    echo "  current:  $2" >&2
    echo "Delete $br and $bo, or use a new output directory (-o)." >&2
    exit 1
}

check_toolchain() {
    local stamp=$bo/.platform-toolchain
    if [ ! -f "$stamp" ]; then
        printf "SDK is missing or incomplete in %s. Run platform/build.sh -o %q toolchain.\n" "$bo" "$out" >&2
        return 1
    fi
    [ "$(cat "$stamp")" = "$1" ] || toolchain_stale "$stamp" "$1"
    if [ ! -x "${cross}gcc" ]; then
        echo "SDK compiler is missing: ${cross}gcc" >&2
        return 1
    fi
}

toolchain() {
    local id
    id=$(toolchain_id)
    if [ -e "$bo/.platform-toolchain" ]; then
        check_toolchain "$id"
        echo "already built in $bo"
        return
    fi
    # An interrupted run of the same inputs continues incrementally.
    if [ -e "$br/.platform-patched" ]; then
        [ "$(cat "$br/.platform-patched")" = "$id" ] || toolchain_stale "$br/.platform-patched" "$id"
    else
        rm -rf "$br" "$bo"
        mkdir -p "$br"
        tar -xf "$dl/buildroot-2026.11.tar.xz" -C "$br" --strip-components=1
        for patch in "$repo"/soc/sg2002/buildroot/source-patches/*.patch; do
            patch -s --batch --forward --fuzz=0 -d "$br" -p1 < "$patch"
        done
        echo "$id" > "$br/.platform-patched"
    fi
    local make=(make -C "$br" O="$bo" BR2_EXTERNAL="$repo/soc/sg2002/buildroot" BR2_JLEVEL="$jobs" BR2_CCACHE_DIR="$BR_CACHE_DIR")
    if [ ! -e "$bo/.config" ]; then
        "${make[@]}" nanokvm_platform_defconfig
        "${make[@]}" olddefconfig
    fi
    mkdir -p "$dl/buildroot"
    # host-cmake builds json-c and miniz; host f2fs-tools, mtools and
    # dosfstools write the SD image.
    BR2_DL_DIR=$dl/buildroot "${make[@]}" toolchain host-dtc host-kmod host-patchelf \
        host-python3 host-uboot-tools host-lz4 host-zstd host-cmake host-f2fs-tools host-mtools \
        host-dosfstools busybox f2fs-tools
    [ "$("${cross}gcc" -dumpfullversion)" = 16.2.0 ]
    # The BusyBox configuration is complete: oldconfig and Buildroot's fixups
    # must leave it as committed, or an applet came or went unnoticed.
    diff <(grep '^CONFIG_' "$repo/soc/sg2002/buildroot/board/busybox-initramfs.config") \
        <(grep '^CONFIG_' "$bo"/build/busybox-*/.config) ||
        { echo "BusyBox configuration differs from board/busybox-initramfs.config" >&2; return 1; }
    # CI drops Buildroot's build directory before initramfs packaging.
    sed 's|.*/||' "$bo"/build/busybox-*/busybox.links > "$bo/busybox.applets"
    python3 "$repo/scripts/nanokvm_cpu_profile.py" userspace --record "$bo/cpu-profile.json" --compiler "${cross}gcc"
    # License texts and manifest of the target packages (the initramfs
    # userland and C library), collected while the build directories exist.
    rm -rf "$bo/legal-info" "$bo/nanokvm-licenses"
    BR2_DL_DIR=$dl/buildroot "${make[@]}" legal-info
    mkdir -p "$bo/nanokvm-licenses"
    cp "$bo/legal-info/manifest.csv" "$bo/nanokvm-licenses/"
    cp -r "$bo/legal-info/licenses/." "$bo/nanokvm-licenses/"
    rm -rf "$bo/legal-info"
    echo "$id" > "$bo/.platform-toolchain"
}

kernel_make() {
    KBUILD_BUILD_USER=nanokvm KBUILD_BUILD_HOST=builder KBUILD_BUILD_VERSION=1 \
        KBUILD_BUILD_TIMESTAMP=$kernel_timestamp make -C "$ksrc" O="$kbuild" ARCH=riscv \
        CROSS_COMPILE="$cross" CC="${cross}gcc" LOCALVERSION= "KCFLAGS=$(kernel_isa)" \
        PAHOLE=nkos-no-pahole RUSTC=nkos-no-rustc BINDGEN=nkos-no-bindgen "$@"
}

prepare_kernel_tree() {
    rm -rf "$out/kernel"
    mkdir -p "$out/kernel" "$kbuild"
    tar -xf "$dl/linux-7.3.9.tar.xz" -C "$out/kernel"
    mv "$out/kernel/linux-7.3.9" "$ksrc"
    # The order of the hot kernel functions, included by vmlinux.lds.S (patch
    # 0088, docs/KERNEL-HOT-TEXT.md).
    cp "$repo/soc/sg2002/kernel/hot-text.lds" "$ksrc/arch/riscv/kernel/vmlinux-hot.lds.h"
    # CONFIG_UNUSED_KSYMS_WHITELIST: exports the out-of-tree modules import.
    cp "$repo/soc/sg2002/kernel/ksyms-keep.txt" "$ksrc/nanokvm-ksyms-keep.txt"
    apply_patches "$ksrc" "$here/kernel" "$repo/soc/sg2002/kernel"
}

kernel_source() {
    prepare_kernel_tree
    python3 "$repo/scripts/nanokvm_cpu_profile.py" kernel --record "$out/kernel/cpu-profile.json" --compiler "${cross}gcc"
    cp "$repo/soc/sg2002/kernel/config" "$kbuild/.config"
    # This descriptive banner changes with Buildroot's patch releases even
    # when GCC and its capabilities do not. Resolve it before olddefconfig;
    # all numeric compiler versions, capability probes and kernel options
    # remain pinned and must survive the strict comparison below.
    local cc_version
    cc_version=$("${cross}gcc" --version | sed -n '1p')
    [ -n "$cc_version" ] || { echo "empty kernel compiler identity" >&2; return 1; }
    "$ksrc/scripts/config" --file "$kbuild/.config" --set-str CC_VERSION_TEXT "$cc_version"
    cp "$kbuild/.config" "$out/kernel/expected.config"
    # Resolve overrides before olddefconfig. Kconfig treats duplicate
    # assignments as errors when KBUILD_EXTRA_WARN includes e.
    if [ "$kernel_profile" = debug ]; then
        "$ksrc/scripts/kconfig/merge_config.sh" -m -O "$kbuild" \
            "$out/kernel/expected.config" "$repo/soc/sg2002/kernel/config-debug.fragment"
    fi
    # Host pahole, rustc and bindgen would be recorded in .config; ignore them.
    NANOKVM_WERROR=0 kernel_make olddefconfig
    if [ "$kernel_profile" = release ]; then
        diff -u "$out/kernel/expected.config" "$kbuild/.config"
    else
        # Each debug option survives olddefconfig, or the fragment is stale.
        grep '^CONFIG_' "$repo/soc/sg2002/kernel/config-debug.fragment" | while read -r option; do
            grep -qxF "$option" "$kbuild/.config" || { echo "debug kernel lacks $option" >&2; exit 1; }
        done
    fi
    grep -qx "CONFIG_LTO_NONE=y" "$kbuild/.config"
}

kernel() {
    kernel_source
    kernel_make -j"$jobs" Image modules
    [ "$(cat "$kbuild/include/config/kernel.release")" = "$release" ]
    # Every pinned hot function at its offset (docs/KERNEL-HOT-TEXT.md). The debug
    # configuration makes the functions longer, so only the release one is checked.
    if [ "$kernel_profile" = release ]; then
        python3 "$repo/scripts/kernel-hot-text/check.py" --kbuild "$kbuild" --cross "$cross" \
            --list "$repo/soc/sg2002/kernel/hot-text.lds"
    fi
    mkdir -p "$img"
    cp "$kbuild/arch/riscv/boot/Image" "$img/Image"
    kernel_exports
}

kernel_exports() {
    local state=$out/component-support/kernel strip=()
    rm -rf "$state"
    mkdir -p "$state"
    cp "$kbuild/.config" "$kbuild/Module.symvers" "$kbuild/System.map" "$state/"
    cp "$kbuild/usr/gen_init_cpio" "$kbuild/include/generated/utsversion.h" "$state/"
    [ "$kernel_profile" = release ] || strip=(INSTALL_MOD_STRIP=1)
    kernel_make INSTALL_MOD_PATH="$state/modules" DEPMOD=true "${strip[@]}" modules_install
    rm -f "$state/modules/lib/modules/$release/build" "$state/modules/lib/modules/$release/source"
}

# Recreate working headers/tools from pinned sources, without rebuilding Linux.
# Only immutable ABI exports are restored from the component cache.
kernel_state() {
    local state=$out/component-support/kernel name
    for name in .config Module.symvers System.map gen_init_cpio utsversion.h; do
        [ -s "$state/$name" ] || { echo "Missing cached kernel export: $name" >&2; return 1; }
    done
    kernel_source
    kernel_make -j"$jobs" modules_prepare
    cmp "$state/.config" "$kbuild/.config"
    cp "$state/Module.symvers" "$state/System.map" "$kbuild/"
    mkdir -p "$kbuild/usr"
    cp "$state/gen_init_cpio" "$kbuild/usr/"
    cp "$state/utsversion.h" "$kbuild/include/generated/"
}

osdrv_source() {
    local dest=$out/modules/sources/osdrv
    rm -rf "$dest"
    unpack_git osdrv . "$dest"
    apply_patches "$dest" "$repo/soc/sg2002/modules/osdrv"
}

# profile-fit.json of each profiled module part, from its build log (pgo.py fit reads them).
kmod_profile_fit() {
    local part profile log
    for part in $KMOD_PGO_PARTS; do
        # The archive kmod_pgo used: an override (AIC8800_PROFILE, OVPN_PROFILE, UVC_PROFILE, UVCVIDEO_PROFILE) or the
        # committed one.
        # Literal paths: scripts/build-components.py checks each repository input of this file.
        case $part in
        aic8800) profile=${AIC8800_PROFILE:-$repo/soc/sg2002/modules/aic8800/profile/aic8800.gcda.tar.xz} log=$m/wifi.log ;;
        ovpn) profile=${OVPN_PROFILE:-$repo/soc/sg2002/modules/ovpn/profile/ovpn.gcda.tar.xz} log=$m/ovpn.log ;;
        uvc) profile=${UVC_PROFILE:-$repo/soc/sg2002/modules/uvc/profile/uvc.gcda.tar.xz} log=$m/uvc.log ;;
        uvcvideo) profile=${UVCVIDEO_PROFILE:-$repo/soc/sg2002/modules/uvcvideo/profile/uvcvideo.gcda.tar.xz}
            log=$m/uvcvideo.log ;;
        esac
        mkdir -p "$m/profile-fit/$part"
        python3 "$repo/pgo/profile_fit.py" "$part" "$profile" "${profile#"$repo"/}" "$log" \
            > "$m/profile-fit/$part/profile-fit.json"
    done
}

modules() {
    local m=$out/modules src name module symbols=() maps target
    local kbuild_tools=(CROSS_COMPILE="$cross") module_cc=${cross}gcc depmod=$bo/host/sbin/depmod
    if [[ -n ${llvm_build:-} ]]; then
        kbuild_tools=(LLVM=1 LLVM_IAS=1 HOSTCC="$HOSTCC" HOSTCXX="$HOSTCXX")
        module_cc=clang
        depmod=depmod
    fi
    rm -rf "$m" "${img:?}/lib"
    src=$m/sources
    osdrv_source
    unpack_git aic8800 src/SDIO/driver_fw/driver/aic8800 "$src/wifi"
    cp -r "$repo/soc/sg2002/modules/hwcrypto" "$src/aes"
    cp -r "$repo/soc/sg2002/modules/c906l" "$src/c906l"
    # The small core's program (the Opus encoder), embedded in nanokvm_c906l.
    if [[ -n ${llvm_build:-} ]]; then
        cp "$B/c906l.bin" "$src/c906l/c906l.bin"
    else
        python3 "$repo/scripts/build-c906l-firmware.py" --cross "$cross" --opus-archive "$dl/opus-1.6.1.tar.gz" \
        --jobs "$jobs" --output "$src/c906l/c906l.bin"
    fi
    cp -r "$repo/soc/sg2002/modules/cv181x-aximon" "$src/aximon"
    apply_patches "$src/wifi" "$repo/soc/sg2002/modules/aic8800"
    # OpenVPN's data channel offload, built here (not in the kernel tree) to take its execution profile; the kernel
    # keeps CONFIG_OVPN=m, which exports the symbols it uses, and its own ovpn.ko is left out of the image.
    cp -r "$ksrc/drivers/net/ovpn" "$src/ovpn"
    # The USB webcam function and the USB camera driver too (pgo/kmod/uvc-source.sh); the kernel's usb_f_uvc.ko and
    # uvcvideo.ko are left out likewise.
    . "$repo/pgo/kmod/uvc-source.sh"
    uvc_source "$ksrc" "$src/uvc"
    uvcvideo_source "$ksrc" "$src/uvcvideo"
    # The Wi-Fi driver, ovpn, usb_f_uvc and uvcvideo with their recorded execution profiles (pgo/README.md, component kmods).
    . "$repo/pgo/kmod/pgo-flags.sh"
    if [[ -n ${llvm_build:-} ]]; then
        patch -d "$m" -p1 --fuzz=0 <"$D/drivers.patch"
    else
        kmod_pgo use "$src" "$m/profile" "$repo"
        kmod_stable_names "$ksrc" "$kbuild" "$src"
    fi

    # __FILE__ is kept in stripped modules; map paths as the v2.0 build did.
    maps="-ffile-prefix-map=$ksrc=./linux -ffile-prefix-map=$kbuild=./linux-build -ffile-prefix-map=$src=./modules -ffile-prefix-map=$bo=./toolchain"
    build() {
        local dir=$1 cc=$module_cc; shift
        # The profiled parts name the kernel's headers through links (pgo/kmod/stable-cc.sh).
        [ ! -L "$dir/.nk-ksrc" ] || cc="$KMOD_CC_WRAPPER $cc"
        (cd "$dir" && PWD=$dir make -C "$ksrc" O="$kbuild" ARCH=riscv "${kbuild_tools[@]}" CC="$cc" \
            "KCFLAGS=$(kernel_isa) $maps" M="$dir" "$@" -j"$jobs" modules)
    }
    # Not snsr_i2c: the HDMI receivers are driven from user space over /dev/i2c.
    for name in sys base cif vi vpss ive vcodec jpeg cvi_vc_drv dwa rgn; do
        module=$src/osdrv/interdrv/$name
        build "$module" CVIARCH=CV181X CVIARCH_L=cv181x "KBUILD_EXTRA_SYMBOLS=${symbols[*]}"
        symbols+=("$module/Module.symvers")
    done
    build "$src/wifi" CONFIG_PLATFORM_UBUNTU=n CONFIG_SDIO_BT=y CONFIG_AIC8800_BTLPM_SUPPORT=n CONFIG_USE_FW_REQUEST=y \
        > "$m/wifi.log" 2>&1 || { cat "$m/wifi.log" >&2; exit 1; }
    build "$src/ovpn" CONFIG_OVPN=m > "$m/ovpn.log" 2>&1 || { cat "$m/ovpn.log" >&2; exit 1; }
    build "$src/uvc" CONFIG_USB_F_UVC=m > "$m/uvc.log" 2>&1 || { cat "$m/uvc.log" >&2; exit 1; }
    build "$src/uvcvideo" CONFIG_USB_VIDEO_CLASS=m > "$m/uvcvideo.log" 2>&1 || { cat "$m/uvcvideo.log" >&2; exit 1; }
    [[ -n ${llvm_build:-} ]] || kmod_profile_fit
    build "$src/c906l" "C906L_FW=$src/c906l/c906l.bin"
    build "$src/aes"
    build "$src/aximon"

    # Immutable in-tree modules accompany the cached kernel ABI exports.
    # Out-of-tree modules can be rebuilt from modules_prepare + Module.symvers.
    mkdir -p "$img/lib"
    cp -a "$out/component-support/kernel/modules/lib/." "$img/lib/"
    rm -r "$img/lib/modules/$release/kernel/drivers/net/ovpn"
    rm "$img/lib/modules/$release/kernel/drivers/usb/gadget/function/usb_f_uvc.ko"
    rm "$img/lib/modules/$release/kernel/drivers/media/usb/uvc/uvcvideo.ko"
    mkdir -p "$img/lib/modules/$release/extra"
    while IFS= read -r -d '' module; do
        target=$img/lib/modules/$release/extra/${module##*/}
        [ ! -e "$target" ] || { echo "Duplicate module name: $target" >&2; exit 1; }
        cp "$module" "$target"
        "${cross}strip" --strip-debug "$target"
    done < <(find "$src/osdrv/interdrv" "$src/wifi" "$src/ovpn" "$src/uvc" "$src/uvcvideo" "$src/c906l" "$src/aes" "$src/aximon" -name '*.ko' -print0)
    # Name every module in sorted order; a directory scan would make the
    # order of the modules.* indexes depend on the file system.
    local mods=$img/lib/modules/$release list
    mapfile -t list < <(cd "$mods" && find kernel extra -name '*.ko' | LC_ALL=C sort | sed "s|^|$mods/|")
    "$depmod" -b "$img" -e -F "$kbuild/System.map" "$release" "${list[@]}"
}

uboot() {
    local u=$out/uboot
    rm -rf "$u"
    mkdir -p "$u/build" "$img"
    tar -xzf "$dl/v2026.10.tar.gz" -C "$u"
    mv "$u/u-boot-2026.10" "$u/src"
    apply_patches "$u/src" "$repo/soc/sg2002/uboot"
    cp "$repo/soc/sg2002/uboot/defconfig" "$u/build/.config"
    local boot_flags boot_isa boot_abi flag
    local boot_tools=(CROSS_COMPILE="$cross")
    boot_flags=$(python3 "$repo/scripts/nanokvm_cpu_profile.py" bootloader)
    if [[ -n ${llvm_build:-} ]]; then
        patch -d "$u/src" -p1 --fuzz=0 <"$D/uboot.patch"
        boot_tools=(CROSS_COMPILE= CLANG_FLAGS=--target=riscv64-linux-gnu LLVM=1 HOSTCC="$HOSTCC" HOSTCXX="$HOSTCXX"
               CC="clang --target=riscv64-linux-gnu" LD=ld.lld AR=llvm-ar AS="clang --target=riscv64-linux-gnu -c"
               NM=llvm-nm STRIP=llvm-strip OBJCOPY=llvm-objcopy OBJDUMP=llvm-objdump READELF=llvm-readelf)
        boot_flags=$(llvm_flags bootloader)
    fi
    for flag in $boot_flags; do
        case "$flag" in
            -march=*) boot_isa=${flag#-march=} ;;
            -mabi=*) boot_abi=${flag#-mabi=} ;;
        esac
    done
    # Architecture Makefile flags follow KCFLAGS; set its inputs as well.
    local make=(make -C "$u/src" O="$u/build" ARCH=riscv "${boot_tools[@]}" LOCALVERSION=-nanokvm-os
                "RISCV_MARCH=$boot_isa" "ABI=$boot_abi" "KCFLAGS=$boot_flags")
    NANOKVM_WERROR=0 SOURCE_DATE_EPOCH=$uboot_epoch "${make[@]}" olddefconfig
    SOURCE_DATE_EPOCH=$uboot_epoch "${make[@]}" -j"$jobs"
    if [[ -n ${llvm_build:-} ]]; then
        python3 "$D/check_uboot.py" "$u/build" "${cross}nm"
    fi
    cp "$u/build/u-boot.bin" "$img/u-boot.bin"
    [[ -n ${llvm_build:-} ]] || python3 "$repo/scripts/nanokvm_cpu_profile.py" bootloader --record "$u/cpu-profile.json" --compiler "${cross}gcc"
}

opensbi() {
    local o=$out/opensbi boot_tools=(CROSS_COMPILE="$cross") compiler=${cross}gcc
    rm -rf "$o" "${img:?}/opensbi"
    mkdir -p "$o/build" "$img/opensbi"
    unpack_git opensbi . "$o/src"
    apply_patches "$o/src" "$repo/soc/sg2002/opensbi"
    if [[ -n ${llvm_build:-} ]]; then
        compiler=$K/bin/clang
        boot_tools=(LLVM=1 HOSTCC="$HOSTCC" CC="clang --target=riscv64-unknown-elf -fuse-ld=lld -Qunused-arguments")
        patch -d "$o/src" -p1 --fuzz=0 <"$D/opensbi.patch"
    fi
    cp "$repo/soc/sg2002/opensbi/defconfig" "$o/src/platform/generic/configs/nanokvm_defconfig"
    "$host/dtc" -I dts -O dtb -o "$o/build/nanokvm.dtb" "$repo/soc/sg2002/opensbi/nanokvm.dts"
    # Portable scalar instructions: C906's draft vector ISA is not RVV 1.0, so
    # CC_SUPPORT_VECTOR=n drops the RVV 1.0 misaligned-access emulators (they
    # read vlenb, which XTheadVector lacks). Patch 0003 builds at -Os; with
    # both, the RX region fits 128 KiB and the separate RO/RW firmware PMP
    # regions take 192 KiB instead of 320 KiB.
    # FW_OPTIONS=0x1: no boot banner. It printed about 2800 characters,
    # 0.24 s on the 115200 baud console; Linux logs the SBI version.
    SOURCE_DATE_EPOCH=1782907200 make -C "$o/src" O="$o/build" -j"$jobs" \
        "${boot_tools[@]}" \
        PLATFORM=generic PLATFORM_DEFCONFIG=nanokvm_defconfig \
        PLATFORM_RISCV_XLEN=64 PLATFORM_RISCV_ISA=rv64imac_zicsr_zifencei PLATFORM_RISCV_ABI=lp64 \
        FW_TEXT_START=0x80000000 FW_DYNAMIC=y FW_JUMP=n FW_PAYLOAD=n \
        FW_FDT_PATH="$o/build/nanokvm.dtb" FW_FDT_PADDING=0 FW_DYNAMIC_FDT_ADDR=0x80100000 \
        FW_OPTIONS=0x1 REPRODUCIBLE=y OPENSBI_VERSION_GIT= CC_SUPPORT_VECTOR=n
    "$host/python3" "$repo/soc/sg2002/scripts/nanokvm-opensbi-manifest.py" \
        --elf "$o/build/platform/generic/firmware/fw_dynamic.elf" \
        --binary "$o/build/platform/generic/firmware/fw_dynamic.bin" \
        --dtb "$o/build/nanokvm.dtb" --nm "${cross}nm" --compiler "$compiler" \
        --config "$o/build/platform/generic/kconfig/.config" --fdtget "$host/fdtget" \
        --output "$img/opensbi/build-manifest.json"
    cp "$o/build/platform/generic/firmware/fw_dynamic.bin" "$img/opensbi/"
    cp "$o/build/nanokvm.dtb" "$img/opensbi/"
}

fip() {
    local f=$out/fip boot_tools=()
    rm -rf "$f"
    mkdir -p "$f/build"
    unpack_git sipeed-sdk fsbl "$f/fsbl"
    mkdir -p "$f/fsbl/build"
    cp "$repo/soc/sg2002/fsbl/cvi_board_memmap.h" "$f/fsbl/build/"
    apply_patches "$f/fsbl" "$repo/soc/sg2002/fsbl"
    if [[ -n ${llvm_build:-} ]]; then
        patch -d "$f/fsbl" -p1 --fuzz=0 <"$D/fsbl.patch"
        boot_tools=(CC="clang --target=riscv64-unknown-elf -fuse-ld=lld -Qunused-arguments" LD=ld.lld
               AS="clang --target=riscv64-unknown-elf -c" PP="clang --target=riscv64-unknown-elf -E"
               CPP="clang --target=riscv64-unknown-elf -E" HOSTCC="$HOSTCC")
    fi
    # The SDK's settings for sg2002_licheervnano_sd (build/scripts/fip_v2.mk).
    # The banner names this build instead of a Git hash and the build time:
    # "FSBL Jb2829:nanokvm-os:sipeed-sdk <commit>" (Jb2829 is cv181x, scrambled).
    CHIP_ARCH=CV181X ARCH=riscv BOOT_CPU=riscv DDR_CFG=ddr3_1866_x16 \
        FSBL_SECURE_BOOT_SUPPORT=n TPU_PERF_MODE=y \
        make -C "$f/fsbl" -j"$jobs" V=0 O="$f/build" CROSS_COMPILE="$cross" "${boot_tools[@]}" \
        BUILD_STRING=nanokvm-os \
        BUILD_MESSAGE_TIMESTAMP="\"sipeed-sdk $(lock sipeed-sdk | awk '{ print substr($3, 1, 8) }')\"" \
        "$f/build/bl2.bin"
    # The register writes the ROM performs before BL2 (fip.mk gen-chip-conf).
    "$host/python3" "$f/fsbl/plat/cv181x/chip_conf.py" "$f/build/chip_conf.bin"
    # The DDR parameter block is the SDK's (fip.mk DDR_PARAM_TEST_PATH); this
    # BL2 loads and CRC-checks it but only logs its first word.
    "$host/python3" "$repo/soc/sg2002/scripts/nanokvm-fip.py" build \
        --tool "$f/fsbl/plat/cv181x/fiptool.py" --lz4 "$host/lz4" --chip-conf "$f/build/chip_conf.bin" \
        --bl2 "$f/build/bl2.bin" --ddr-param "$f/fsbl/test/cv181x/ddr_param.bin" \
        --monitor "$img/opensbi/fw_dynamic.bin" --uboot "$img/u-boot.bin" \
        --opensbi-manifest "$img/opensbi/build-manifest.json" \
        --output "$f/fip.bin" --report "$f/manifest.json"
    cp "$f/fip.bin" "$img/fip.bin"
    cp "$f/manifest.json" "$img/fip-manifest.json"
    rm -rf "$img/fsbl"
    mkdir -p "$img/fsbl"
    cp "$f/build/bl2.bin" "$f/build/chip_conf.bin" "$f/fsbl/test/cv181x/ddr_param.bin" "$img/fsbl/"
    # The boot logos U-Boot draws on the OLED (nkoled), one per board.
    rm -rf "$img/oled-logo"
    "$host/python3" "$repo/soc/sg2002/scripts/gen-oled-boot-logo.py" "$img/oled-logo"
    # Licenses of what fip.bin contains, for nanokvm-bootloader.
    local l=$img/fip-licenses
    rm -rf "$l"
    mkdir -p "$l"
    cp "$out/opensbi/src/COPYING.BSD" "$l/opensbi-COPYING.BSD"
    cp "$out/uboot/src/Licenses/README" "$l/u-boot-Licenses-README"
    cp "$out/uboot/src/Licenses/gpl-2.0.txt" "$l/u-boot-gpl-2.0.txt"
    printf '%s\n' 'The FSBL (BL2) in fip.bin is built from fsbl/ in the Sipeed SDK pinned in' \
        'soc/sg2002/sources.lock (sipeed-sdk) with soc/sg2002/fsbl/*.patch. Its upstream,' \
        'https://github.com/sophgo/fsbl, is licensed under GPL-2.0 (u-boot-gpl-2.0.txt' \
        'has the text). The chip configuration and DDR parameters come from the same tree.' \
        > "$l/fsbl-NOTICE"
}

initramfs() {
    local i=$out/initramfs
    rm -rf "$i"
    mkdir -p "$i" "$img"
    # Buildroot strips only in a full build; strip the copies that go into
    # the initramfs.
    local type name src rest file applet
    sed -e "s|@TARGET@|$bo/target|g" -e "s|@BOOT@|$repo/soc/sg2002/boot|g" "$repo/soc/sg2002/boot/initramfs.list" |
    while read -r type name src rest; do
        case $type in ''|'#'*) continue ;; esac
        if [ "$type" = file ]; then
            mkdir -p "$i/root${name%/*}"
            cp "$src" "$i/root$name"
            if "${cross}readelf" -h "$i/root$name" > /dev/null 2>&1; then
                "${cross}strip" --remove-section=.comment --remove-section=.note "$i/root$name"
            fi
            src=$i/root$name
        fi
        echo "$type $name $src $rest"
    done > "$i/initramfs.list"
    # The initramfs has no /lib: every program must be static.
    for file in $(awk '$1 == "file" { print $3 }' "$i/initramfs.list"); do
        "${cross}readelf" -h "$file" > /dev/null 2>&1 || continue
        if "${cross}readelf" -l "$file" | grep -q 'INTERP' || "${cross}readelf" -d "$file" | grep -q '(NEEDED)'; then
            echo "initramfs program $file is not static" >&2
            return 1
        fi
    done
    # Every BusyBox link, and every applet /init calls as "busybox NAME", is an
    # applet of this BusyBox.
    for applet in $(awk '$1 == "slink" && $3 == "busybox" { print substr($2, 2) }' "$i/initramfs.list") \
        $(grep -oE 'busybox [[:alnum:]_.-]+' "$repo/soc/sg2002/boot/init" | cut -d' ' -f2 | sort -u); do
        grep -Fxq -- "$applet" "$bo/busybox.applets" ||
            { echo "initramfs BusyBox has no applet $applet" >&2; return 1; }
    done
    "$kbuild/usr/gen_init_cpio" -t 0 "$i/initramfs.list" > "$i/initramfs.cpio"
    # lz4 legacy format, the one Linux unpacks: it unpacks in half the time of
    # zstd -19, which outweighs the larger file U-Boot has to load.
    "$host/lz4" -q -f -l -12 "$i/initramfs.cpio" "$img/initramfs.cpio.lz4"
    # Their licenses, from the toolchain step; nanokvm-kernel installs them.
    rm -rf "${img:?}/licenses/initramfs"
    mkdir -p "$img/licenses"
    cp -r "$bo/nanokvm-licenses" "$img/licenses/initramfs"
}

boot() {
    local b=$out/boot profile dtb
    rm -rf "$b" "${img:?}/boot" "${img:?}/dtb" "${img:?}/boot-fit"
    mkdir -p "$b" "$img/boot" "$img/dtb" "$img/boot-fit"
    # lz4: U-Boot unpacks it in 0.41 s against 0.79 s for zstd -19; the larger
    # image costs 0.09 s to read with the SD clock of #252.
    "$host/lz4" -q -f -12 "$img/Image" "$b/Image.lz4"
    local cpp=("${cross}cpp") mkimage=$host/mkimage
    if [[ -n ${llvm_build:-} ]]; then
        cpp=(clang --target=riscv64-linux-gnu -E)
        mkimage=$out/uboot/build/tools/mkimage
    fi
    for profile in "${boards[@]}"; do
        "${cpp[@]}" -P -nostdinc -undef -D__DTS__ -x assembler-with-cpp \
            -I"$ksrc/arch/riscv/boot/dts/sophgo" -I"$ksrc/include" -I"$ksrc/scripts/dtc/include-prefixes" \
            "$repo/soc/sg2002/boards/nanokvm-$profile.dts" > "$b/$profile.dts"
        "$host/dtc" -q -I dts -O dtb -o "$b/$profile.dtb" "$b/$profile.dts"
        # One boot image per board, NAME.dtb: one reusable 144 MiB CMA region
        # holds the video buffers of every resolution, and Linux uses what
        # video does not. The mode property tells it from the per-resolution
        # images of earlier releases (activate-kernel, S38memory).
        dtb=$img/dtb/$profile.dtb
        cp "$b/$profile.dtb" "$dtb"
        [ "$("$host/fdtget" -t s "$dtb" /reserved-memory/ion compatible)" = shared-dma-pool ]
        [ "$("$host/fdtget" -t x "$dtb" /reserved-memory/ion size)" = 9000000 ]
        "$host/fdtput" -t s "$dtb" / nanokvm,video-memory-mode shared
        # One size for every device tree, so the FIT images share a layout.
        "$host/dtc" -q -I dtb -O dtb -S 32768 -o "$dtb.pad" "$dtb"
        mv "$dtb.pad" "$dtb"
        [ "$(stat -c %s "$dtb")" = 32768 ]
        mkdir "$b/$profile"
        cp "$b/Image.lz4" "$img/initramfs.cpio.lz4" "$b/$profile/"
        cp "$dtb" "$b/$profile/board.dtb"
        cp "$repo/soc/sg2002/boot/boot.its" "$b/$profile/boot.its"
        (cd "$b/$profile" && SOURCE_DATE_EPOCH=0 "$mkimage" -f boot.its boot.sd > /dev/null)
        [ "$(stat -c %s "$b/$profile/boot.sd")" -lt $((16 * 1024 * 1024)) ]
        cp "$b/$profile/boot.sd" "$img/boot-fit/$profile.sd"
    done
    # The package carries one FIT template and the device trees; compose-fit
    # rebuilds an image on the device and checks it against the hash of the
    # image built here.
    python3 "$repo/soc/sg2002/boot/fit-layout.py" "$img/boot-fit" "$img/dtb" "$img/boot"
    install -m 0644 "$repo/soc/sg2002/boot/compose-fit" "$img/boot/compose-fit"
    echo "$release" > "$img/boot/kernel.release"
}

# SOPHGO media libraries (cvi_mpi with native/cvi_mpi/*.patch), the MMF
# wrapper and capture library: the six-file HDMI-light runtime bundle.
native() {
    local n=$out/native lib dependency
    rm -rf "$n" "${img:?}/native" "$img/native-licenses"
    mkdir -p "$n/src" "$img/native"
    unpack_git cvi-mpi . "$n/src/cvi_mpi"
    for dependency in sensors json-c miniz inih; do unpack_git "$dependency" . "$n/src/$dependency"; done
    apply_patches "$n/src/json-c" "$repo/soc/sg2002/native/json-c"
    apply_patches "$n/src/miniz" "$repo/soc/sg2002/native/miniz"
    apply_patches "$n/src/cvi_mpi" "$repo/soc/sg2002/native/cvi_mpi"
    apply_patches "$n/src/sensors" "$repo/soc/sg2002/sensor/patches"
    local env=(NANOKVM_MPI_SOURCE="$n/src/cvi_mpi" NANOKVM_OSDRV_SOURCE="$out/modules/sources/osdrv"
               NANOKVM_KERNEL_SOURCE="$ksrc" NANOKVM_BUILDROOT_OUTPUT="$bo" NANOKVM_CMAKE="$host/cmake"
               JOBS="$jobs")
    env "${env[@]}" bash "$repo/scripts/build-mpi.sh"
    env "${env[@]}" "$host/python3" "$repo/scripts/build-isp.py"
    env "${env[@]}" NANOKVM_JSON_C_SOURCE="$n/src/json-c" NANOKVM_MINIZ_SOURCE="$n/src/miniz" \
        NANOKVM_MPI_THIRDPARTY_OUTPUT="$n/bin" "$host/python3" "$repo/scripts/build-mpi-bin.py"
    # Always ship one coherent HDMI-light bundle, regardless of inherited profile.
    env "${env[@]}" NANOKVM_SENSOR_SOURCE="$n/src/sensors" NANOKVM_INIH_SOURCE="$n/src/inih" \
        NANOKVM_MPI_THIRDPARTY_OUTPUT="$n/bin" NANOKVM_HDMI_LIGHT_OUTPUT="$n/hdmi-light" \
        "$host/python3" "$repo/scripts/build-hdmi-light.py"
    cp "$n/hdmi-light/dl_lib/"*.so "$img/native/"
    cp -r "$n/hdmi-light/licenses" "$img/native-licenses"
    for lib in "$n/hdmi-light"/cvi-mpi-*; do
        [ ! -f "$lib" ] || cp "$lib" "$img/native-licenses/"
    done
    [ "$(find "$img/native" -name '*.so' | wc -l)" = 2 ]
}

# The TPU runtime (Sophgo cviruntime and cvikernel, ported to dma-buf heaps)
# and the programs that run models on it: nanokvm-ocr and nanokvm-screen,
# each linked statically with the runtime and the C++ library. The models
# are add-ons (soc/sg2002/tpu/README.md).
tpu() {
    local t=$out/tpu p helper
    local src=$t/src build=$t/build inst=$t/install
    rm -rf "$t" "${img:?}/tpu"
    mkdir -p "$src" "$build" "$inst" "$img/tpu"
    for p in cviruntime cvikernel cvibuilder flatbuffers; do unpack_git tpu-runtime "$p" "$src/$p"; done
    apply_patches "$src" "$repo/soc/sg2002/tpu/patches"
    # The tpu profile: -O3 (the CPU part of a recognition: about 12 % less CPU than -O2, docs/COMPONENT-BUILD-PROFILES.md).
    local cpu_flags cc cxx ar ranlib sysroot runtime libc
    if [[ -n ${llvm_build:-} ]]; then
        patch -d "$src" -p1 --fuzz=0 <"$D/tpu.patch"
        cc=$B/bb-clang cxx=$B/cxx ar=$T/bin/llvm-ar ranlib=$T/bin/llvm-ranlib sysroot=$R
        cpu_flags=(-O3)
        runtime=(-Wl,--exclude-libs,ALL)
        libc='[libc.musl-riscv64.so.1]'
    else
        cc=${cross}gcc cxx=${cross}g++ ar=${cross}gcc-ar ranlib=${cross}gcc-ranlib
        sysroot=$("$cc" -print-sysroot)
        runtime=(-static-libstdc++ -static-libgcc)
        libc='[libc.so]'
        read -r -a cpu_flags <<< "$(python3 "$repo/scripts/nanokvm_cpu_profile.py" tpu)"
        # Link-time optimization across the runtime and each program: 8 to 9 % smaller, the same speed.
        cpu_flags+=("-flto=$jobs")
    fi
    cat > "$build/toolchain.cmake" <<EOF
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR riscv64)
set(CMAKE_C_COMPILER $cc)
set(CMAKE_CXX_COMPILER $cxx)
# The static libraries hold compiler bytecode, which only the plugin-aware archiver indexes.
set(CMAKE_AR $ar)
set(CMAKE_RANLIB $ranlib)
set(CMAKE_SYSROOT $sysroot)
set(CMAKE_FIND_ROOT_PATH $inst)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_C_FLAGS "\${CMAKE_C_FLAGS} ${cpu_flags[*]} -ffile-prefix-map=$t=tpu" CACHE STRING "")
set(CMAKE_CXX_FLAGS "\${CMAKE_CXX_FLAGS} ${cpu_flags[*]} -ffile-prefix-map=$t=tpu" CACHE STRING "")
EOF
    # The runtime's CMake files ask for CMake 2.8-3.1; CMake 4 warns below 3.10.
    local cmake=("$host/cmake" -DCMAKE_POLICY_VERSION_MINIMUM=3.10)
    local target=("${cmake[@]}" -DCMAKE_BUILD_TYPE=RELEASE -DCMAKE_C_FLAGS_RELEASE= -DCMAKE_CXX_FLAGS_RELEASE=
                  -DCMAKE_TOOLCHAIN_FILE="$build/toolchain.cmake" -DCMAKE_INSTALL_PREFIX="$inst")
    # The model schema: a host flatc, then the generated headers.
    "${cmake[@]}" -S "$src/flatbuffers" -B "$build/flatc" -DCMAKE_INSTALL_PREFIX="$build/flatc-install" \
        -DFLATBUFFERS_BUILD_TESTS=OFF > "$build/flatc.log"
    "$host/cmake" --build "$build/flatc" --target install -j "$jobs" >> "$build/flatc.log"
    "${cmake[@]}" -S "$src/cvibuilder" -B "$build/cvibuilder" -DFLATBUFFERS_PATH="$build/flatc-install" \
        -DCMAKE_INSTALL_PREFIX="$build/cvibuilder-install" > "$build/cvibuilder.log"
    "$host/cmake" --build "$build/cvibuilder" --target install -j "$jobs" >> "$build/cvibuilder.log"
    mkdir -p "$inst/flatbuffers/include"
    cp -r "$src/flatbuffers/include/flatbuffers" "$inst/flatbuffers/include/"
    NANOKVM_WERROR=0 "${target[@]}" -S "$src/cvikernel" -B "$build/cvikernel" -DCHIP=cv181x > "$build/cvikernel.log"
    "$host/cmake" --build "$build/cvikernel" --target install -j "$jobs" >> "$build/cvikernel.log"
    # Without the tools (model_runner and cnpy) and the PMU profiling.
    NANOKVM_WERROR=0 "${target[@]}" -S "$src/cviruntime" -B "$build/cviruntime" -DCHIP=cv181x -DRUNTIME=SOC \
        -DENABLE_TEST=OFF -DENABLE_TOOLS=OFF -DENABLE_PMU=OFF -DCVIKERNEL_PATH="$inst" \
        -DRUNTIME_VERSION="$(lock tpu-runtime | awk '{ print substr($3, 1, 9) }')" \
        -DFLATBUFFERS_PATH="$inst/flatbuffers" -DCVIBUILDER_PATH="$build/cvibuilder-install" > "$build/cviruntime.log"
    "$host/cmake" --build "$build/cviruntime" --target install -j "$jobs" >> "$build/cviruntime.log"
    # Static: the programs need no library of their own on the device. The
    # runtime finds its CPU functions in a table (model.cpp), so linking only
    # what is referenced keeps them.
    for helper in nanokvm-ocr nanokvm-screen; do
        "$cxx" -std=gnu++17 -Wall -Wextra -pthread "${cpu_flags[@]}" -I"$inst/include" \
            -ffile-prefix-map="$repo"=. -ffile-prefix-map="$t"=tpu "$repo/soc/sg2002/tpu/helpers/$helper.cpp" \
            "$inst/lib/libcviruntime-static.a" "$inst/lib/libcvikernel-static.a" \
            "${runtime[@]}" -o "$t/$helper"
        "${cross}strip" --remove-section=.comment --remove-section=.note -o "$img/tpu/$helper" "$t/$helper"
        # Only the C library is loaded at run time.
        [ "$("${cross}readelf" -d "$img/tpu/$helper" | awk '/NEEDED/ { print $NF }')" = "$libc" ] || {
            echo "tpu: $helper needs more than the C library" >&2; exit 1; }
    done
    cp "$repo/soc/sg2002/tpu/NOTICE" "$img/tpu/"
}

# kvm_system board service, from soc/sg2002/support/kvm_system alone.
system() {
    local s=$out/system
    rm -rf "$s" "${img:?}/system"
    mkdir -p "$s" "$img/system"
    NANOKVM_BUILDROOT_OUTPUT=$bo NANOKVM_SYSTEM_OUTPUT=$s/out \
        "$host/python3" "$repo/scripts/build-system.py"
    cp "$s/out/kvm_system" "$img/system/"
}

# NanoKVM-Server (server-cpp) and its helpers, from the inputs pinned in
# sources.lock: libwebsockets, glaze, rapidyaml, libdatachannel with its
# libjuice, libsrtp, usrsctp and plog, libjpeg-turbo, libspng, live555, Transmission and curl's
# headers; OpenSSL and zlib-ng of the tools step, libkvm of the native step.
prepare_server() {
    local s=$out/server src=$out/server/src name file dep
    rm -rf "$s" "${img:?}/server"
    mkdir -p "$src" "$img/server"
    for name in cups libwebsockets glaze rapidyaml libjpeg-turbo libspng live555 curl transmission; do
        file=$(lock "$name" | awk '{ print $2 }')
        file=$dl/${file##*/}
        case $name in
            rapidyaml) cp "$file" "$src/rapidyaml.hpp" ;;
            live555) tar -xf "$file" -C "$src" && mv "$src/live" "$src/live555" ;;
            *) tar -xf "$file" -C "$src" && mv "$src/$name"-* "$src/$name" ;;
        esac
    done
    unpack_git libdatachannel . "$src/libdatachannel"
    for dep in libjuice libsrtp usrsctp plog; do
        rm -rf "${src:?}/libdatachannel/deps/$dep"
        unpack_git "$dep" . "$src/libdatachannel/deps/$dep"
    done
}

server() {
    local s=$out/server src=$out/server/src
    prepare_server
    PATH="$host:$PATH" CROSS="$cross" CFLAGS="$(python3 "$repo/scripts/nanokvm_cpu_profile.py" server)" \
        TORRENT_CFLAGS="$(python3 "$repo/scripts/nanokvm_cpu_profile.py" torrent)" \
        WEBRTC_CFLAGS="$(python3 "$repo/scripts/nanokvm_cpu_profile.py" webrtc)" \
        JPEG_CFLAGS="$(python3 "$repo/scripts/nanokvm_cpu_profile.py" jpeg)" \
        OPENSSL="$out/component-support/tools/openssl" ZLIB="$out/component-support/tools/zlib-ng" \
        NATIVE="$img/native" CMAKE="$host/cmake" JOBS="$jobs" \
        bash "$repo/server-cpp/build.sh" "$src" "$s/out"
    CROSS="$cross" CFLAGS="$(python3 "$repo/scripts/nanokvm_cpu_profile.py" server)" \
        ZLIB="$out/component-support/tools/zlib-ng" JOBS="$jobs" \
        bash "$repo/server-cpp/build-ipp.sh" "$src/cups" "$img/server"
    cp "$s/out/NanoKVM-Server" "$s/out/nkos-update" "$s/out/nkos-apply-updates" "$s/out/nkos-usb-internet" \
        "$s/out/nkos-standby" "$s/out/nkos-torrent" "$img/server/"
}

# Web UI. npm packages are checked against pnpm-lock.yaml.
web() {
    local w=$out/web node pnpm store=${NANOKVM_PNPM_STORE:-$dl/pnpm-store}
    node=$(lock node | awk '{ print $2 }')
    node=${node##*/}
    pnpm=$(lock pnpm | awk '{ print $2 }')
    rm -rf "$w" "${img:?}/web"
    mkdir -p "$w/src" "$store" "$img"
    tar -xJf "$dl/$node" -C "$w"
    tar -xzf "$dl/${pnpm##*/}" -C "$w"
    (cd "$repo/web" && tar --exclude=./node_modules --exclude=./dist -cf - .) | tar -xf - -C "$w/src"
    (
        export PATH=$w/${node%.tar.xz}/bin:$PATH
        cd "$w/src"
        "$w/package/pnpm" install --frozen-lockfile --store-dir "$store"
        "$w/package/pnpm" build
    )
    cp -r "$w/src/dist" "$img/web"
}

# Board tools: BusyBox devmem, nanokvm_update_edid and the EDID profiles,
# nkos-board-probe, nkos-uvc, usb-audio-capture, lolcat and zlib-ng.
common_tools() {
    local t=$out/tools e py=$host/python3 cpu_flags cc configure_host tool_path
    if [[ -n ${llvm_build:-} ]]; then
        cc=$B/bb-clang
        cpu_flags=(-O2)
        configure_host=(--host="$A" --build=x86_64-linux-gnu)
        tool_path=$PATH
    else
        cc=${cross}gcc
        read -r -a cpu_flags <<< "$(python3 "$repo/scripts/nanokvm_cpu_profile.py" userspace)"
        python3 "$repo/scripts/nanokvm_cpu_profile.py" userspace --record "$t/cpu-profile.json" --compiler "$cc"
        configure_host=(--host=riscv64-buildroot-linux-musl)
        tool_path=$host:$PATH
    fi
    # The headless-Linux console helper: the script, and the read-only FAT
    # disk that S03usbdev attaches next to the virtual drive with USB serial.
    mkdir -p "$img/tools/serial-console"
    cp "$repo/firmware/services/nanokvm-serial-console.sh" "$img/tools/serial-console/"
    "$py" "$repo/scripts/build-serial-console-disk.py" \
        --script "$repo/firmware/services/nanokvm-serial-console.sh" \
        --output "$img/tools/serial-console/nanokvm-serial-console.img"

    # As Buildroot builds a target package: TARGET_CFLAGS, then its strip.
    e=$t/edid
    cp -r "$repo/soc/sg2002/support/nanokvm_update_edid" "$e"
    # Resolve shared receiver headers from the original source directory.
    make -C "$e" CC="$cc" RISCV_FLAGS= LDFLAGS=-Wl,-z,text CPPFLAGS="-I$repo/soc/sg2002/support/nanokvm_update_edid" \
        CFLAGS="${cpu_flags[*]} -D_LARGEFILE_SOURCE -D_LARGEFILE64_SOURCE -D_FILE_OFFSET_BITS=64 -g0 -Wall -Wextra -Werror"
    "${cross}strip" --remove-section=.comment --remove-section=.note \
        -o "$img/tools/nanokvm_update_edid" "$e/nanokvm_update_edid"
    "$py" "$repo/soc/sg2002/scripts/build-qhd-edid.py" --input "$e/E21_NanoKVM.bin" --output "$e/NanoKVM-QHD30.bin"
    "$py" "$repo/soc/sg2002/scripts/build-monitor-edids.py" --input "$e/E21_NanoKVM.bin" --output "$e/monitor-profiles"
    "$py" "$repo/firmware/probes/edid120/build_experimental_edid.py" \
        --input "$e/NanoKVM-QHD30.bin" --output "$e/NanoKVM-720p120.bin" --force
    "$py" "$repo/firmware/probes/edid120/build_experimental_qhd40.py" \
        --input "$e/NanoKVM-720p120.bin" --output "$e/NanoKVM-QHD40.bin" --force
    "$py" "$repo/firmware/probes/edid120/build_experimental_fhd_high.py" --rate 75 \
        --input "$e/NanoKVM-QHD40.bin" --output "$e/NanoKVM-final-video-profiles.bin" --force
    "$py" "$repo/firmware/probes/edid120/build_final_monitor_profiles.py" \
        --input "$e/NanoKVM-final-video-profiles.bin" --output "$e/monitor-profiles"
    "$py" "$repo/soc/sg2002/scripts/build-portrait-edid.py" --input "$e/E21_NanoKVM.bin" --output "$e/NanoKVM-portrait-1080x1920.bin"
    "$py" "$repo/soc/sg2002/scripts/build-portrait-edid.py" --profile hd --input "$e/E21_NanoKVM.bin" --output "$e/NanoKVM-portrait-720x1280.bin"
    "$py" "$repo/soc/sg2002/scripts/build-portrait-edid.py" --profile max --input "$e/E21_NanoKVM.bin" --output "$e/NanoKVM-portrait-1440x2560.bin"
    "$py" "$repo/soc/sg2002/scripts/build-portrait-edid.py" --rates --input "$e/E21_NanoKVM.bin" --output "$e/portrait-rates"
    "$py" "$repo/soc/sg2002/scripts/build-wide-monitor-edids.py" --input "$e/E21_NanoKVM.bin" --output "$e/wide-rates"
    cp "$e/NanoKVM-QHD30.bin" "$e"/NanoKVM-portrait-*.bin "$e"/portrait-rates/NanoKVM-portrait-*.bin "$e"/monitor-profiles/NanoKVM-monitor-*.bin \
        "$e"/monitor-profiles/NanoKVM-cube-monitor-*.bin "$e"/wide-rates/NanoKVM-monitor-*.bin "$img/tools/edid/"
    cp "$e/monitor-profiles/NanoKVM-monitor-auto.bin" "$img/tools/edid/NanoKVM-final-video-profiles.bin"
    cp "$e/E21_NanoKVM.bin" "$img/tools/edid/NanoKVM-stock.bin"
    # Last, so the generator chain keeps its pinned inputs: every profile but
    # the stock one lets the source send full-range RGB.
    find "$img/tools/edid" -name 'NanoKVM-*.bin' ! -name NanoKVM-stock.bin -print0 |
        xargs -0 "$py" "$repo/soc/sg2002/scripts/edid-rgb-range.py"

    "$cc" "${cpu_flags[@]}" -static -Wall -Wextra -Werror "$repo/soc/sg2002/boards/nkos-board-probe.c" -o "$t/nkos-board-probe"
    "${cross}strip" -o "$img/tools/nkos-board-probe" "$t/nkos-board-probe"
    "$cc" "${cpu_flags[@]}" -static -Wall -Wextra -Werror "$repo/firmware/services/nkos-uvc.c" -o "$t/nkos-uvc"
    "${cross}strip" -o "$img/tools/nkos-uvc" "$t/nkos-uvc"

    # mkfs.exfat links the device's libblkid, available as a shared library.
    local b exf
    exf=$(lock exfatprogs | awk '{ print $2 }'); exf=${exf##*/}
    tar -xJf "$dl/$exf" -C "$t"
    exf=$t/${exf%.tar.xz}
    # Link the SONAME directly: libtool's libblkid.la injects an absolute
    # sysroot RPATH. Removing its tag later leaves the path in .dynstr and
    # makes mkfs.exfat differ between hosts even after stripping.
    # The toolchain directory in PATH: libtool then finds the prefixed nm and
    # objdump instead of the build host's; file and mt have no cross version.
    (cd "$exf" && export PATH="$tool_path" &&
        NANOKVM_WERROR=0 ./configure "${configure_host[@]}" FILECMD=file MANIFEST_TOOL=: --prefix=/usr CC="$cc" AR="${cross}ar" \
            RANLIB="${cross}ranlib" STRIP="${cross}strip" PKG_CONFIG="$host/pkg-config" \
            BLKID_LIBS="-l:libblkid.so.1" CFLAGS="${cpu_flags[*]} -g0" > "$t/exfatprogs-configure.log" &&
        make -j"$jobs" > "$t/exfatprogs-make.log")
    mkdir -p "$img/tools/exfatprogs"
    for b in mkfs/mkfs.exfat fsck/fsck.exfat tune/tune.exfat label/exfatlabel dump/dump.exfat exfat2img/exfat2img; do
        "${cross}strip" --remove-section=.comment --remove-section=.note \
            -o "$img/tools/exfatprogs/${b##*/}" "$exf/$b"
        # libtool records the toolchain's library directory, a build-host path.
        "$host/patchelf" --remove-rpath "$img/tools/exfatprogs/${b##*/}"
    done
    cp "$exf/COPYING" "$img/tools/exfatprogs/"

    # lolcat for the rainbow SSH style (nanokvm-base's nanokvm-rainbow.sh),
    # static; Alpine has it only in edge/testing.
    local lol
    lol=$(lock lolcat | awk '{ print $2 }')
    mkdir -p "$t/lolcat" "$img/tools/lolcat"
    tar -xzf "$dl/${lol##*/}" -C "$t/lolcat" --strip-components=1
    apply_patches "$t/lolcat" "$here/lolcat"
    "$cc" "${cpu_flags[@]}" -std=c11 -g0 -Wall -static "$t/lolcat/lolcat.c" -lm -o "$t/lolcat/lolcat"
    "${cross}strip" --remove-section=.comment --remove-section=.note \
        -o "$img/tools/lolcat/lolcat" "$t/lolcat/lolcat"
    cp "$t/lolcat/LICENSE" "$img/tools/lolcat/"
}

tools() {
    local t=$out/tools e py=$host/python3
    rm -rf "$t" "${img:?}/tools"
    mkdir -p "$t" "$img/tools/edid" "$img/tools/usb-audio"
    NANOKVM_BUILDROOT_OUTPUT=$bo BUSYBOX_SOURCE_ARCHIVE=$dl/busybox-1.38.0.tar.bz2 JOBS=$jobs \
        sh "$repo/scripts/build-busybox-devmem.sh" "$t/devmem"
    cp "$t/devmem/devmem" "$t/devmem/busybox-LICENSE" "$img/tools/"

    common_tools
    local cpu_flags
    read -r -a cpu_flags <<< "$(python3 "$repo/scripts/nanokvm_cpu_profile.py" userspace)"

    unpack_git tinyalsa . "$t/tinyalsa"
    "$py" "$repo/scripts/build-usb-audio.py" --output "$t/usb-audio" --buildroot-output "$bo" \
        --kernel-source "$ksrc" --kernel-output "$kbuild" --tinyalsa "$t/tinyalsa" --jobs "$jobs"
    cp "$t/usb-audio/usb-audio-capture" "$img/tools/"
    cp "$t/usb-audio/share/usb-audio/"* "$img/tools/usb-audio/"

    # ABI-compatible OpenSSL 3 runtime, upstream source with the C906/O3 profile.
    local openssl_archive
    openssl_archive=$(lock openssl | awk '{ print $2 }')
    "$py" "$repo/scripts/build-openssl.py" --archive "$dl/${openssl_archive##*/}" \
        --output "$t/openssl" --cross-prefix "$cross" --jobs "$jobs"
    cp -a "$t/openssl/runtime" "$img/tools/openssl"

    # zlib-ng as libz.so.1 for apk, curl and ssh (nanokvm-zlib replaces Alpine's zlib), with its recorded execution
    # profile (scripts/build-zlib-ng.sh). soc/sg2002/zlib-ng/*.patch: the hash table slides four entries at a time.
    # CRC-32 uses slicing-by-8 for short inputs and for the tail of the small Chorba variant (platform/README.md).
    unpack_git zlib-ng . "$t/zlib-ng"
    apply_patches "$t/zlib-ng" "$repo/soc/sg2002/zlib-ng"
    CROSS="$cross" CMAKE="$host/cmake" CPU_FLAGS="${cpu_flags[*]}" JOBS="$jobs" \
        bash "$repo/scripts/build-zlib-ng.sh" "$t/zlib-ng" "$t/zlib-ng-out"
    mkdir -p "$img/tools/zlib-ng"
    cp "$t/zlib-ng-out/libz.so.1.3.2.zlib-ng" "$img/tools/zlib-ng/"
    # nanokvm-zlib provides zlib 1.3.2 and so:libz.so.1: it must export every
    # symbol, with its version node, that Alpine's libz.so.1.3.2 exports.
    "${cross}readelf" --dyn-syms -W "$img/tools/zlib-ng/libz.so.1.3.2.zlib-ng" |
        awk '$7 != "UND" && $5 != "LOCAL" && $8 ~ /@/ { print $8 }' | sed 's/@@/@/' | LC_ALL=C sort -u > "$t/zlib-ng/symbols"
    local missing
    missing=$(LC_ALL=C comm -23 "$repo/firmware/alpine/packages/nanokvm-zlib/zlib-1.3.2.symbols" "$t/zlib-ng/symbols")
    [ -z "$missing" ] || { echo "zlib-ng does not export these zlib 1.3.2 symbols:" $missing >&2; exit 1; }
    cp "$t/zlib-ng/LICENSE.md" "$img/tools/zlib-ng/"

    # musl, the C library and dynamic linker of every dynamically linked program (nanokvm-musl replaces Alpine's
    # musl): Alpine's runtime patches through 1.2.6-r7 (0001-0009) plus the C906 memory routines (0010), with its
    # recorded execution profile (scripts/build-musl.sh).
    local musl_archive musl_version
    musl_archive=$(lock musl | awk '{ print $2 }')
    musl_version=$(echo "${musl_archive##*/}" | sed -E 's/^musl-([0-9.]+)\.tar\.gz$/\1/')
    rm -rf "$t/musl" "$t/musl-out"
    mkdir -p "$t/musl"
    tar -xzf "$dl/${musl_archive##*/}" -C "$t/musl" --strip-components=1
    apply_patches "$t/musl" "$here/musl" "$repo/soc/sg2002/musl"
    echo "$musl_version" > "$t/musl/VERSION"
    CROSS="$cross" JOBS="$jobs" bash "$repo/scripts/build-musl.sh" "$t/musl" "$t/musl-out"
    mkdir -p "$img/tools/musl"
    cp "$t/musl-out/ld-musl-riscv64.so.1" "$img/tools/musl/"
    # nanokvm-musl provides so:libc.musl-riscv64.so.1: it must define every dynamic symbol of Alpine's musl
    # (refresh the list, named after the release, with the pin).
    "${cross}readelf" --dyn-syms -W "$img/tools/musl/ld-musl-riscv64.so.1" |
        awk '$1 ~ /^[0-9]+:$/ && $7 != "UND" && $5 != "LOCAL" && NF >= 8 { print $8 }' | LC_ALL=C sort -u > "$t/musl/symbols"
    missing=$(LC_ALL=C comm -23 "$repo/firmware/alpine/packages/nanokvm-musl/musl-1.2.6.symbols" "$t/musl/symbols")
    [ -z "$missing" ] || { echo "musl does not export these symbols of Alpine's musl:" $missing >&2; exit 1; }
    cp "$t/musl/COPYRIGHT" "$img/tools/musl/"

    # What the server step compiles and links against: OpenSSL's headers, its shared libraries for the server and
    # its static ones for nkos-standby, and zlib-ng. The working tree above is not kept by the component cache;
    # this export is a declared output, so a reused tools component still lets the server be rebuilt.
    local sdk=$out/component-support/tools ossl
    ossl=$t/openssl/openssl-$(lock openssl | awk '{ print $2 }' | sed -E 's/.*openssl-([0-9.]+)\.tar\.gz/\1/')
    rm -rf "$sdk"
    mkdir -p "$sdk/openssl/include" "$sdk/zlib-ng"
    cp -rL "$ossl/include/openssl" "$sdk/openssl/include/"
    cp -L "$ossl/libssl.so" "$ossl/libcrypto.so" "$ossl/libssl.a" "$ossl/libcrypto.a" "$sdk/openssl/"
    cp -L "$t/zlib-ng/build/zlib.h" "$t/zlib-ng/build/zconf.h" "$t/zlib-ng/build/zlib_name_mangling.h" \
        "$t/zlib-ng/build/libz.so" "$sdk/zlib-ng/"
}

# Firmware files: AIC8800 Wi-Fi firmware from the Radxa package that the
# driver comes from, the wireless regulatory database and the video codec.
firmware() {
    local f=$img/firmware name dir
    rm -rf "$f"
    mkdir -p "$f/lib/firmware/aic8800_sdio" "$f/fw_vcodec" "$out/firmware"
    # The driver looks in aic8800_sdio/<chip>; AIC8801 and D80 share one directory.
    for dir in aic8800 aic8800D80 aic8800D80N aic8800D80X2 aic8800DC; do
        rm -rf "$out/firmware/$dir"
        unpack_git aic8800 "src/SDIO/driver_fw/fw/$dir" "$out/firmware/$dir"
    done
    rm -f "$out/firmware/aic8800D80/aic8800D80.7z"
    cp -r "$out/firmware/aic8800" "$f/lib/firmware/aic8800_sdio/aic8800_and_aic8800D80"
    for name in "$out"/firmware/aic8800D80/*; do
        [ ! -e "$f/lib/firmware/aic8800_sdio/aic8800_and_aic8800D80/${name##*/}" ] || {
            echo "AIC firmware name in both aic8800 and aic8800D80: ${name##*/}" >&2; exit 1; }
        cp "$name" "$f/lib/firmware/aic8800_sdio/aic8800_and_aic8800D80/"
    done
    for dir in aic8800D80N aic8800D80X2 aic8800DC; do
        cp -r "$out/firmware/$dir" "$f/lib/firmware/aic8800_sdio/$dir"
    done
    # The stock driver path, kept as in earlier releases.
    cp "$out"/firmware/aic8800/* "$f/lib/firmware/"
    tar -xJf "$dl/wireless-regdb-2026.09.03.tar.xz" -C "$out/firmware"
    cp "$out"/firmware/wireless-regdb-2026.09.03/regulatory.db{,.p7s} "$f/lib/firmware/"
    unpack_git sipeed-sdk ramdisk/rootfs/common_musl_riscv64/usr/share/fw_vcodec "$f/fw_vcodec"
    mkdir -p "$f/licenses"
    tar -xf "$dl/aic8800.tar" -O debian/copyright > "$f/licenses/aic8800-copyright"
    cp "$out/firmware/wireless-regdb-2026.09.03/LICENSE" "$f/licenses/wireless-regdb-LICENSE"
}

# The hash of every output. CI publishes them for each build of main and
# lists the outputs a pull request changes (scripts/compare-outputs.py).
hashes() {
    (cd "$img" && find . -type f ! -name SHA256SUMS -print0 | LC_ALL=C sort -z | xargs -0 -r sha256sum |
        sed 's|  \./|  |' > SHA256SUMS)
    [ -s "$img/SHA256SUMS" ] || { echo "No build outputs in $img" >&2; return 1; }
    echo "$(wc -l < "$img/SHA256SUMS") outputs: $img/SHA256SUMS"
}

# Kernel artifacts and package stages may be built in separate invocations.
# An omitted environment variable must not relabel debug output as release.
check_output_kernel_profile() {
    local stamp=$out/.kernel-profile metadata actual
    if [ -f "$stamp" ]; then
        actual=$(cat "$stamp")
        [ "$actual" = "$kernel_profile" ] || {
            echo "Output kernel profile is $actual, requested $kernel_profile; use a separate -o directory" >&2
            return 1
        }
    fi
    # Also recognize output made before profile stamps were introduced.
    for metadata in "$kbuild/include/config/kernel.release" "$img/boot/kernel.release"; do
        [ -f "$metadata" ] || continue
        case "$(cat "$metadata")" in
            *-debug) actual=debug ;;
            *) actual=release ;;
        esac
        [ "$actual" = "$kernel_profile" ] || {
            echo "Output kernel profile is $actual ($metadata), requested $kernel_profile; use a separate -o directory" >&2
            return 1
        }
    done
    mkdir -p "$out"
    printf '%s\n' "$kernel_profile" > "$stamp.tmp"
    mv "$stamp.tmp" "$stamp"
}
# The component planner reads Bash's own parsed function bodies when checking
# that its declared inputs cover every repository path used by a build step.
if [ "${#steps[@]}" = 1 ] && [ "${steps[0]}" = component-functions ]; then
    # The LLVM builder consumes the same image settings as the release build.
    declare -p release kernel_timestamp uboot_epoch boards
    declare -f
    exit 0
fi

case " ${steps[*]} " in
    *" kernel "* | *" kernel-state "* | *" modules "* | *" initramfs "* | *" boot "* | *" payloads "* | *" packages "* | *" rootfs "* | *" image "* | *" stock-installer "*)
        check_output_kernel_profile ;;
esac

sdk_id=
for step in "${steps[@]}"; do
    if [ -f "$out/.llvm-build" ]; then
        case "$step" in
            hashes) hashes; continue ;;
            packages|rootfs|image|stock-installer|clean)
                case "$step" in
                    packages|rootfs|image)
                        [ -n "$devkey$laterkey" ] || { echo "LLVM images require -d or -u" >&2; exit 2; } ;;
                esac
                host=/usr/bin
                bo=$out/host-tools
                source "$here/package-steps.sh"
                package_step "$step"
                continue ;;
            *) echo "Use the LLVM builder for this output" >&2; exit 2 ;;
        esac
    fi
    case $step in
        toolchain|kernel|kernel-state|modules|uboot|opensbi|fip|initramfs|boot|native|tpu|system|server|tools|payloads|packages|image|stock-installer|source)
            sdk_id=${sdk_id:-$(toolchain_id)}
            [ "$step" = toolchain ] || check_toolchain "$sdk_id"
            # Local builds can share an object cache across SDK revisions.
            export CCACHE_NAMESPACE="nkos-$sdk_id" ;;
    esac
    case $step in
        toolchain) log toolchain; NANOKVM_WERROR=0 KBUILD_EXTRA_WARN= toolchain ;;
        kernel|modules) log "$step"; KBUILD_EXTRA_WARN=$linux_warnings "$step" ;;
        kernel-state) log kernel-state; KBUILD_EXTRA_WARN=$linux_warnings kernel_state ;;
        fetch|uboot|opensbi|fip|initramfs|boot|native|tpu|system|server|web|tools|firmware|hashes)
            log "$step"; "$step" ;;
        fetch-web) fetch node pnpm ;;
        fetch-firmware) fetch aic8800 regdb sipeed-sdk ;;
        osdrv-source) log osdrv-source; osdrv_source ;;
        toolchain-id) toolchain_id ;;
        toolchain-check) sdk_id=$(toolchain_id); check_toolchain "$sdk_id" ;;
        cache-stats) "$host/ccache" --show-stats ;;
        *)
            declare -F package_step >/dev/null || source "$here/package-steps.sh"
            package_step "$step" ;;
    esac
done
