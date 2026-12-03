#!/bin/bash
# NanoKVM OS build: everything in the SD card image, from the inputs pinned in
# sources.lock.
#
#   platform/build.sh [-o OUTPUT] [-j JOBS] [-e ECKEY | -d | -u] [STEP...]
#
# Steps, in order (default: all of them):
#   fetch      download and verify every input in sources.lock
#   toolchain  Buildroot 2026.08.2: cross toolchain, host tools, initramfs userland
#   kernel     Linux 7.3.7 with kernel/*.patch and kernel/config
#              (NANOKVM_KERNEL_PROFILE=debug adds kernel/config-debug.fragment)
#   modules    out-of-tree modules; stage /lib/modules like nanokvm-kmod
#   uboot      U-Boot 2026.10 with uboot/*.patch and uboot/defconfig
#   opensbi    OpenSBI 1.9: SG2002 FW_DYNAMIC with embedded M-mode DT
#   fip        fip.bin: FSBL built with fsbl/*.patch, OpenSBI and U-Boot
#   initramfs  initramfs from boot/initramfs.list and the Buildroot userland
#   boot       board device trees and boot.sd images like nanokvm-kernel
#   native     SOPHGO media libraries, libkvm_mmf and libkvm
#   tpu        TPU runtime and the programs that run models on it
#   system     kvm_system board service
#   tools      devmem, nanokvm_update_edid, EDID profiles, board probe, USB audio,
#              exfatprogs, lolcat, OpenSSL and zlib-ng (also for the server)
#   server     NanoKVM-Server (server-cpp) and its helpers
#   web        web UI
#   firmware   Wi-Fi, regulatory and video codec firmware
#   hashes     write OUTPUT/images/SHA256SUMS, the hash of every output
#   payloads   contents of the NanoKVM packages, from packages.list
#   packages   signed APK repository of the OS packages
#   rootfs     Alpine 3.24 root file system with nanokvm-release
#   image      SD card image
# Not in the default list:
#   stock-installer  experimental stock offline/SSH migration package
#   source     write the corresponding-source archive of the outputs
#   clean      delete OUTPUT/apk-builder and OUTPUT/rootfs, whose files belong
#              to subordinate IDs (see packages)
#   toolchain-id  print the identity of the toolchain inputs (a cache key)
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
# the kernel and its modules with kernel/config-debug.fragment (release 7.3.7-nanokvm-os-rN-debug)
# and, with -d only, packages and an image that add platform/debug-packages.
# With NANOKVM_PREVIOUS (the URL or directory of the
# published repository's riscv64/ with packages.json) a package whose content
# is unchanged keeps its published version and file (scripts/package-versions.py).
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
# The public half of the EC key: NAME.pub next to NAME.key.
ec_public() { echo "${1%.key}.pub"; }
shift $((OPTIND - 1))
out=$(realpath -m "$out")
source "$here/compiler-cache.sh"
configure_compiler_cache "$out"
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

# The Release workflow sets the versions of a release; local builds read
# firmware/alpine/release.env.
version=
case " ${steps[*]} " in
    *" payloads "* | *" packages "* | *" rootfs "* | *" image "* | *" stock-installer "* | *" source "*)
        version=${NANOKVM_VERSION:-$(sed -n 's/^NANOKVM_VERSION=//p' "$repo/firmware/alpine/release.env")} ;;
esac
# Official Alpine packages.
profile=stock
release=7.3.7-nanokvm-os-r10
[ "$kernel_profile" = release ] || release=$release-debug
# Fixed build times keep identical inputs reproducible. The kernel timestamp
# is the upstream Linux 7.3.7 release date (00:00 UTC).
kernel_timestamp='Mon Nov 30 00:00:00 UTC 2026'
uboot_epoch=1788737047
rtl8733bs_epoch=1788607804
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
lock() { awk -v n="$1" '$1 == n' "$here/sources.lock"; }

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

fetch() {
    local name url pin specs file clone paths
    mkdir -p "$dl"
    while read -r name url pin specs; do
        case $name in ''|'#'*) continue ;; esac
        if [[ $url != *.git ]]; then
            file=$dl/${url##*/}
            if ! { [ -f "$file" ] && echo "$pin  $file" | sha256sum -c --quiet > /dev/null 2>&1; }; then
                curl -fsSL --retry 3 -o "$file.part" "$url"
                echo "$pin  $file.part" | sha256sum -c --quiet
                mv "$file.part" "$file"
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
    done < "$here/sources.lock"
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

# Apply <dir>/*.patch in name order, then record the prepared tree in a
# separate <tree>.git, so a change can be saved as the next patch (README).
# The repository stays outside the tree to keep version strings unchanged.
# NANOKVM_PATCH_GIT=0 skips the record (CI: 0.8 GB less for the kernel and U-Boot).
apply_patches() {
    local tree=$1 patch
    for patch in "$2"/*.patch; do
        GIT_CEILING_DIRECTORIES=$(dirname "$tree") git -C "$tree" apply --whitespace=nowarn "$patch"
    done
    rm -rf "$tree.git"
    [ "${NANOKVM_PATCH_GIT:-1}" != 0 ] || return 0
    git --git-dir="$tree.git" --work-tree="$tree" init -q
    git --git-dir="$tree.git" --work-tree="$tree" -c core.autocrlf=false add -A -f
    git --git-dir="$tree.git" --work-tree="$tree" -c gc.auto=0 -c user.name=platform -c user.email=platform@localhost \
        commit -q -m "${tree##*/}: upstream with ${2#"$here"/}/*.patch"
}

# Fingerprint of everything the toolchain step builds from: the pinned
# Buildroot archive, firmware/buildroot (source patches, defconfig, external
# recipes, package patches, BusyBox configuration), the userspace flags of the
# CPU profile with its name (recorded in the cpu-profile.json files of the
# compiled outputs) and this step's recipe. The defconfig's BR2_TARGET_OPTIMIZATION,
# which Buildroot builds its target packages with, must be those flags. The
# other fields of the profile (kernel, server, TPU, OpenSSL, ...) do not reach
# the toolchain, so changing them keeps it and its compiler cache namespace.
toolchain_id() {
    local flags defconfig
    flags=$(python3 "$repo/scripts/nanokvm_cpu_profile.py" userspace)
    defconfig=$(sed -n 's/^BR2_TARGET_OPTIMIZATION="\(.*\)"$/\1/p' "$repo/firmware/buildroot/configs/nanokvm_platform_defconfig")
    [ "$defconfig" = "$flags" ] || {
        echo "firmware/buildroot/configs/nanokvm_platform_defconfig: BR2_TARGET_OPTIMIZATION must be the userspace flags of platform/cpu-profile.json: $flags" >&2
        return 1
    }
    { lock buildroot; object_id "$repo/firmware/buildroot"; echo "$flags"; python3 "$repo/scripts/nanokvm_cpu_profile.py" --name
      declare -f toolchain; } | sha256sum | cut -d' ' -f1
}

toolchain_stale() {
    echo "$1 was built from different toolchain inputs" >&2
    echo "  recorded: $(cat "$1")" >&2
    echo "  current:  $2" >&2
    echo "Delete $br and $bo, or use a new output directory (-o)." >&2
    exit 1
}

toolchain() {
    local id
    id=$(toolchain_id)
    if [ -e "$bo/.platform-toolchain" ]; then
        [ "$(cat "$bo/.platform-toolchain")" = "$id" ] || toolchain_stale "$bo/.platform-toolchain" "$id"
        echo "already built in $bo"
        return
    fi
    # An interrupted run of the same inputs continues incrementally.
    if [ -e "$br/.platform-patched" ]; then
        [ "$(cat "$br/.platform-patched")" = "$id" ] || toolchain_stale "$br/.platform-patched" "$id"
    else
        rm -rf "$br" "$bo"
        mkdir -p "$br"
        tar -xf "$dl/buildroot-2026.08.2.tar.xz" -C "$br" --strip-components=1
        for patch in "$repo"/firmware/buildroot/source-patches/*.patch; do
            patch -s --batch --forward --fuzz=0 -d "$br" -p1 < "$patch"
        done
        echo "$id" > "$br/.platform-patched"
    fi
    local make=(make -C "$br" O="$bo" BR2_EXTERNAL="$repo/firmware/buildroot" BR2_JLEVEL="$jobs" BR2_CCACHE_DIR="$BR_CACHE_DIR")
    if [ ! -e "$bo/.config" ]; then
        "${make[@]}" nanokvm_platform_defconfig
        "${make[@]}" olddefconfig
    fi
    mkdir -p "$dl/buildroot"
    # host-cmake builds json-c and miniz; host f2fs-tools, mtools and
    # dosfstools write the SD image.
    BR2_DL_DIR=$dl/buildroot "${make[@]}" toolchain host-dtc host-kmod host-patchelf \
        host-python3 host-uboot-tools host-lz4 host-zstd host-cmake host-f2fs-tools host-mtools \
        host-dosfstools busybox e2fsprogs f2fs-tools
    [ "$("${cross}gcc" -dumpfullversion)" = 16.2.0 ]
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

kernel_source() {
    rm -rf "$out/kernel"
    mkdir -p "$out/kernel" "$kbuild"
    tar -xf "$dl/linux-7.3.7.tar.xz" -C "$out/kernel"
    mv "$out/kernel/linux-7.3.7" "$ksrc"
    # The order of the hot kernel functions, included by vmlinux.lds.S (patch
    # 0088, docs/KERNEL-HOT-TEXT.md).
    cp "$here/kernel/hot-text.lds" "$ksrc/arch/riscv/kernel/vmlinux-hot.lds.h"
    # CONFIG_UNUSED_KSYMS_WHITELIST: exports the out-of-tree modules import.
    cp "$here/kernel/ksyms-keep.txt" "$ksrc/nanokvm-ksyms-keep.txt"
    apply_patches "$ksrc" "$here/kernel"
    python3 "$repo/scripts/nanokvm_cpu_profile.py" kernel --record "$out/kernel/cpu-profile.json" --compiler "${cross}gcc"
    cp "$here/kernel/config" "$kbuild/.config"
    # This descriptive banner changes with Buildroot's patch releases even
    # when GCC and its capabilities do not. Resolve it before olddefconfig;
    # all numeric compiler versions, capability probes and kernel options
    # remain pinned and must survive the strict comparison below.
    local cc_version
    cc_version=$("${cross}gcc" --version | sed -n '1p')
    [ -n "$cc_version" ] || { echo "empty kernel compiler identity" >&2; return 1; }
    "$ksrc/scripts/config" --file "$kbuild/.config" --set-str CC_VERSION_TEXT "$cc_version"
    cp "$kbuild/.config" "$out/kernel/expected.config"
    # Kconfig takes the last assignment of an option.
    [ "$kernel_profile" = release ] || cat "$here/kernel/config-debug.fragment" >> "$kbuild/.config"
    # Host pahole, rustc and bindgen would be recorded in .config; ignore them.
    kernel_make olddefconfig
    if [ "$kernel_profile" = release ]; then
        diff -u "$out/kernel/expected.config" "$kbuild/.config"
    else
        # Each debug option survives olddefconfig, or the fragment is stale.
        grep '^CONFIG_' "$here/kernel/config-debug.fragment" | while read -r option; do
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
            --list "$here/kernel/hot-text.lds"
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
    apply_patches "$dest" "$here/modules/osdrv"
}

modules() {
    local m=$out/modules src name module symbols=() maps target
    rm -rf "$m" "${img:?}/lib"
    src=$m/sources
    osdrv_source
    unpack_git aic8800 src/SDIO/driver_fw/driver/aic8800 "$src/wifi"
    cp -r "$here/modules/hwcrypto" "$src/aes"
    cp -r "$here/modules/c906l" "$src/c906l"
    # The small core's program (the Opus encoder), embedded in nanokvm_c906l.
    python3 "$repo/scripts/build-c906l-firmware.py" --cross "$cross" --opus-archive "$dl/opus-1.6.1.tar.gz" \
        --jobs "$jobs" --output "$src/c906l/c906l.bin"
    cp -r "$here/modules/cv181x-aximon" "$src/aximon"
    unpack_git sipeed-sdk osdrv/extdrv/wireless/rtl8733bs "$m/rtl8733bs"
    apply_patches "$src/wifi" "$here/modules/aic8800"
    apply_patches "$m/rtl8733bs" "$here/modules/rtl8733bs"

    # __FILE__ is kept in stripped modules; map paths as the v2.0 build did.
    maps="-ffile-prefix-map=$ksrc=./linux -ffile-prefix-map=$kbuild=./linux-build -ffile-prefix-map=$src=./modules -ffile-prefix-map=$bo=./toolchain"
    build() {
        local dir=$1; shift
        (cd "$dir" && PWD=$dir make -C "$ksrc" O="$kbuild" ARCH=riscv CROSS_COMPILE="$cross" CC="${cross}gcc" \
            "KCFLAGS=$(kernel_isa) $maps" M="$dir" "$@" -j"$jobs" modules)
    }
    # Not snsr_i2c: the HDMI receivers are driven from user space over /dev/i2c.
    for name in sys base cif vi vpss ive vcodec jpeg cvi_vc_drv dwa rgn; do
        module=$src/osdrv/interdrv/$name
        build "$module" CVIARCH=CV181X CVIARCH_L=cv181x "KBUILD_EXTRA_SYMBOLS=${symbols[*]}"
        symbols+=("$module/Module.symvers")
    done
    build "$src/wifi" CONFIG_PLATFORM_UBUNTU=n CONFIG_SDIO_BT=y CONFIG_AIC8800_BTLPM_SUPPORT=n CONFIG_USE_FW_REQUEST=y
    build "$src/c906l" "C906L_FW=$src/c906l/c906l.bin"
    build "$src/aes"
    build "$src/aximon"
    # Vendor diagnostics use __DATE__ and __TIME__.
    KBUILD_BUILD_USER=nanokvm KBUILD_BUILD_HOST=builder SOURCE_DATE_EPOCH=$rtl8733bs_epoch \
        make -C "$ksrc" O="$kbuild" ARCH=riscv CROSS_COMPILE="$cross" M="$m/rtl8733bs" \
        "KCFLAGS=$(kernel_isa) -ffile-prefix-map=$ksrc=./linux -ffile-prefix-map=$kbuild=./linux-build -ffile-prefix-map=$m/rtl8733bs=./rtl8733bs" \
        CONFIG_PLATFORM_I386_PC=n \
        'USER_EXTRA_CFLAGS=-DCONFIG_LITTLE_ENDIAN -DCONFIG_IOCTL_CFG80211 -DRTW_USE_CFG80211_STA_EVENT' \
        -j"$jobs" modules

    # Immutable in-tree modules accompany the cached kernel ABI exports.
    # Out-of-tree modules can be rebuilt from modules_prepare + Module.symvers.
    mkdir -p "$img/lib"
    cp -a "$out/component-support/kernel/modules/lib/." "$img/lib/"
    mkdir -p "$img/lib/modules/$release/extra"
    while IFS= read -r -d '' module; do
        target=$img/lib/modules/$release/extra/${module##*/}
        [ ! -e "$target" ] || { echo "Duplicate module name: $target" >&2; exit 1; }
        cp "$module" "$target"
        "${cross}strip" --strip-debug "$target"
    done < <(find "$src/osdrv/interdrv" "$src/wifi" "$src/c906l" "$src/aes" "$src/aximon" "$m/rtl8733bs" -name '*.ko' -print0)
    # Name every module in sorted order; a directory scan would make the
    # order of the modules.* indexes depend on the file system.
    local mods=$img/lib/modules/$release list
    mapfile -t list < <(cd "$mods" && find kernel extra -name '*.ko' | LC_ALL=C sort | sed "s|^|$mods/|")
    "$bo/host/sbin/depmod" -b "$img" -e -F "$kbuild/System.map" "$release" "${list[@]}"
}

uboot() {
    local u=$out/uboot
    rm -rf "$u"
    mkdir -p "$u/build" "$img"
    tar -xzf "$dl/v2026.10.tar.gz" -C "$u"
    mv "$u/u-boot-2026.10" "$u/src"
    apply_patches "$u/src" "$here/uboot"
    cp "$here/uboot/defconfig" "$u/build/.config"
    local boot_flags boot_isa boot_abi flag
    boot_flags=$(python3 "$repo/scripts/nanokvm_cpu_profile.py" bootloader)
    for flag in $boot_flags; do
        case "$flag" in
            -march=*) boot_isa=${flag#-march=} ;;
            -mabi=*) boot_abi=${flag#-mabi=} ;;
        esac
    done
    # Architecture Makefile flags follow KCFLAGS; set its inputs as well.
    local make=(make -C "$u/src" O="$u/build" ARCH=riscv CROSS_COMPILE="$cross" LOCALVERSION=-nanokvm-os
                "RISCV_MARCH=$boot_isa" "ABI=$boot_abi" "KCFLAGS=$boot_flags")
    SOURCE_DATE_EPOCH=$uboot_epoch "${make[@]}" olddefconfig
    SOURCE_DATE_EPOCH=$uboot_epoch "${make[@]}" -j"$jobs"
    cp "$u/build/u-boot.bin" "$img/u-boot.bin"
    python3 "$repo/scripts/nanokvm_cpu_profile.py" bootloader --record "$u/cpu-profile.json" --compiler "${cross}gcc"
}

opensbi() {
    local o=$out/opensbi
    rm -rf "$o" "${img:?}/opensbi"
    mkdir -p "$o/build" "$img/opensbi"
    unpack_git opensbi . "$o/src"
    apply_patches "$o/src" "$here/opensbi"
    cp "$here/opensbi/defconfig" "$o/src/platform/generic/configs/nanokvm_defconfig"
    "$host/dtc" -I dts -O dtb -o "$o/build/nanokvm.dtb" "$here/opensbi/nanokvm.dts"
    # Portable scalar instructions: C906's draft vector ISA is not RVV 1.0, so
    # CC_SUPPORT_VECTOR=n drops the RVV 1.0 misaligned-access emulators (they
    # read vlenb, which XTheadVector lacks). Patch 0003 builds at -Os; with
    # both, the RX region fits 128 KiB and the separate RO/RW firmware PMP
    # regions take 192 KiB instead of 320 KiB.
    # FW_OPTIONS=0x1: no boot banner. It printed about 2800 characters,
    # 0.24 s on the 115200 baud console; Linux logs the SBI version.
    SOURCE_DATE_EPOCH=1782907200 make -C "$o/src" O="$o/build" -j"$jobs" \
        CROSS_COMPILE="$cross" \
        PLATFORM=generic PLATFORM_DEFCONFIG=nanokvm_defconfig \
        PLATFORM_RISCV_XLEN=64 PLATFORM_RISCV_ISA=rv64imac_zicsr_zifencei PLATFORM_RISCV_ABI=lp64 \
        FW_TEXT_START=0x80000000 FW_DYNAMIC=y FW_JUMP=n FW_PAYLOAD=n \
        FW_FDT_PATH="$o/build/nanokvm.dtb" FW_FDT_PADDING=0 FW_DYNAMIC_FDT_ADDR=0x80100000 \
        FW_OPTIONS=0x1 REPRODUCIBLE=y OPENSBI_VERSION_GIT= CC_SUPPORT_VECTOR=n
    "$host/python3" "$repo/scripts/nanokvm-opensbi-manifest.py" \
        --elf "$o/build/platform/generic/firmware/fw_dynamic.elf" \
        --binary "$o/build/platform/generic/firmware/fw_dynamic.bin" \
        --dtb "$o/build/nanokvm.dtb" --nm "${cross}nm" --compiler "${cross}gcc" \
        --config "$o/build/platform/generic/kconfig/.config" --fdtget "$host/fdtget" \
        --output "$img/opensbi/build-manifest.json"
    cp "$o/build/platform/generic/firmware/fw_dynamic.bin" "$img/opensbi/"
    cp "$o/build/nanokvm.dtb" "$img/opensbi/"
}

fip() {
    local f=$out/fip
    rm -rf "$f"
    mkdir -p "$f/build"
    unpack_git sipeed-sdk fsbl "$f/fsbl"
    mkdir -p "$f/fsbl/build"
    cp "$here/fsbl/cvi_board_memmap.h" "$f/fsbl/build/"
    apply_patches "$f/fsbl" "$here/fsbl"
    # The SDK's settings for sg2002_licheervnano_sd (build/scripts/fip_v2.mk).
    # The banner names this build instead of a Git hash and the build time:
    # "FSBL Jb2829:nanokvm-os:sipeed-sdk <commit>" (Jb2829 is cv181x, scrambled).
    CHIP_ARCH=CV181X ARCH=riscv BOOT_CPU=riscv DDR_CFG=ddr3_1866_x16 \
        FSBL_SECURE_BOOT_SUPPORT=n TPU_PERF_MODE=y \
        make -C "$f/fsbl" -j"$jobs" V=0 O="$f/build" CROSS_COMPILE="$cross" \
        BUILD_STRING=nanokvm-os \
        BUILD_MESSAGE_TIMESTAMP="\"sipeed-sdk $(lock sipeed-sdk | awk '{ print substr($3, 1, 8) }')\"" \
        "$f/build/bl2.bin"
    # The register writes the ROM performs before BL2 (fip.mk gen-chip-conf).
    "$host/python3" "$f/fsbl/plat/cv181x/chip_conf.py" "$f/build/chip_conf.bin"
    # The DDR parameter block is the SDK's (fip.mk DDR_PARAM_TEST_PATH); this
    # BL2 loads and CRC-checks it but only logs its first word.
    "$host/python3" "$repo/scripts/nanokvm-fip.py" build \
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
    "$host/python3" "$repo/scripts/gen-oled-boot-logo.py" "$img/oled-logo"
    # Licenses of what fip.bin contains, for nanokvm-bootloader.
    local l=$img/fip-licenses
    rm -rf "$l"
    mkdir -p "$l"
    cp "$out/opensbi/src/COPYING.BSD" "$l/opensbi-COPYING.BSD"
    cp "$out/uboot/src/Licenses/README" "$l/u-boot-Licenses-README"
    cp "$out/uboot/src/Licenses/gpl-2.0.txt" "$l/u-boot-gpl-2.0.txt"
    printf '%s\n' 'The FSBL (BL2) in fip.bin is built from fsbl/ in the Sipeed SDK pinned in' \
        'platform/sources.lock (sipeed-sdk) with platform/fsbl/*.patch. Its upstream,' \
        'https://github.com/sophgo/fsbl, is licensed under GPL-2.0 (u-boot-gpl-2.0.txt' \
        'has the text). The chip configuration and DDR parameters come from the same tree.' \
        > "$l/fsbl-NOTICE"
}

initramfs() {
    local i=$out/initramfs
    rm -rf "$i"
    mkdir -p "$i" "$img"
    # Buildroot strips and removes build-directory RPATHs only in a full
    # build; do the same for the copies that go into the initramfs.
    local type name src rest file lib
    sed -e "s|@TARGET@|$bo/target|g" -e "s|@BOOT@|$here/boot|g" "$here/boot/initramfs.list" |
    while read -r type name src rest; do
        case $type in ''|'#'*) continue ;; esac
        if [ "$type" = file ]; then
            mkdir -p "$i/root${name%/*}"
            cp "$src" "$i/root$name"
            if "${cross}readelf" -h "$i/root$name" > /dev/null 2>&1; then
                "$host/patchelf" --remove-rpath "$i/root$name"
                "${cross}strip" --remove-section=.comment --remove-section=.note "$i/root$name"
            fi
            src=$i/root$name
        fi
        echo "$type $name $src $rest"
    done > "$i/initramfs.list"
    # Every shared library that the programs need must be in the list.
    for file in $(awk '$1 == "file" { print $3 }' "$i/initramfs.list"); do
        "${cross}readelf" -h "$file" > /dev/null 2>&1 || continue
        for lib in $("${cross}readelf" -d "$file" | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p'); do
            grep -q "^file /lib/$lib " "$i/initramfs.list" || { echo "initramfs lacks /lib/$lib for $file" >&2; exit 1; }
        done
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
    for profile in "${boards[@]}"; do
        "${cross}cpp" -P -nostdinc -undef -D__DTS__ -x assembler-with-cpp \
            -I"$ksrc/arch/riscv/boot/dts/sophgo" -I"$ksrc/include" -I"$ksrc/scripts/dtc/include-prefixes" \
            "$repo/firmware/boards/nanokvm-$profile.dts" > "$b/$profile.dts"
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
        cp "$here/boot/boot.its" "$b/$profile/boot.its"
        (cd "$b/$profile" && SOURCE_DATE_EPOCH=0 "$host/mkimage" -f boot.its boot.sd > /dev/null)
        [ "$(stat -c %s "$b/$profile/boot.sd")" -lt $((16 * 1024 * 1024)) ]
        cp "$b/$profile/boot.sd" "$img/boot-fit/$profile.sd"
    done
    # The package carries one FIT template and the device trees; compose-fit
    # rebuilds an image on the device and checks it against the hash of the
    # image built here.
    python3 "$here/boot/fit-layout.py" "$img/boot-fit" "$img/dtb" "$img/boot"
    install -m 0644 "$here/boot/compose-fit" "$img/boot/compose-fit"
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
    apply_patches "$n/src/json-c" "$here/native/json-c"
    apply_patches "$n/src/cvi_mpi" "$here/native/cvi_mpi"
    apply_patches "$n/src/sensors" "$repo/firmware/sensor/patches"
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
# are add-ons (tpu/README.md).
tpu() {
    local t=$out/tpu p helper
    local src=$t/src build=$t/build inst=$t/install
    rm -rf "$t" "${img:?}/tpu"
    mkdir -p "$src" "$build" "$inst" "$img/tpu"
    for p in cviruntime cvikernel cvibuilder flatbuffers; do unpack_git tpu-runtime "$p" "$src/$p"; done
    apply_patches "$src" "$repo/tpu/patches"
    # The tpu profile: -O3 (the CPU part of a recognition: about 12 % less CPU than -O2, docs/COMPONENT-BUILD-PROFILES.md).
    local cpu_flags
    read -r -a cpu_flags <<< "$(python3 "$repo/scripts/nanokvm_cpu_profile.py" tpu)"
    # Link-time optimization across the runtime and each program: 8 to 9 % smaller, the same speed.
    cpu_flags+=("-flto=$jobs")
    cat > "$build/toolchain.cmake" <<EOF
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR riscv64)
set(CMAKE_C_COMPILER ${cross}gcc)
set(CMAKE_CXX_COMPILER ${cross}g++)
# The static libraries hold compiler bytecode, which only the plugin-aware archiver indexes.
set(CMAKE_AR ${cross}gcc-ar)
set(CMAKE_RANLIB ${cross}gcc-ranlib)
set(CMAKE_SYSROOT $("${cross}gcc" -print-sysroot))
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
    "${target[@]}" -S "$src/cvikernel" -B "$build/cvikernel" -DCHIP=cv181x > "$build/cvikernel.log"
    "$host/cmake" --build "$build/cvikernel" --target install -j "$jobs" >> "$build/cvikernel.log"
    # Without the tools (model_runner and cnpy) and the PMU profiling.
    "${target[@]}" -S "$src/cviruntime" -B "$build/cviruntime" -DCHIP=cv181x -DRUNTIME=SOC \
        -DENABLE_TEST=OFF -DENABLE_TOOLS=OFF -DENABLE_PMU=OFF -DCVIKERNEL_PATH="$inst" \
        -DRUNTIME_VERSION="$(lock tpu-runtime | awk '{ print substr($3, 1, 9) }')" \
        -DFLATBUFFERS_PATH="$inst/flatbuffers" -DCVIBUILDER_PATH="$build/cvibuilder-install" > "$build/cviruntime.log"
    "$host/cmake" --build "$build/cviruntime" --target install -j "$jobs" >> "$build/cviruntime.log"
    # Static: the programs need no library of their own on the device. The
    # runtime finds its CPU functions in a table (model.cpp), so linking only
    # what is referenced keeps them.
    for helper in nanokvm-ocr nanokvm-screen; do
        "${cross}g++" -std=gnu++17 -Wall -Wextra -pthread "${cpu_flags[@]}" -I"$inst/include" \
            -ffile-prefix-map="$repo"=. -ffile-prefix-map="$t"=tpu "$repo/tpu/helpers/$helper.cpp" \
            "$inst/lib/libcviruntime-static.a" "$inst/lib/libcvikernel-static.a" \
            -static-libstdc++ -static-libgcc -o "$t/$helper"
        "${cross}strip" --remove-section=.comment --remove-section=.note -o "$img/tpu/$helper" "$t/$helper"
        # Only the C library is loaded at run time.
        [ "$("${cross}readelf" -d "$img/tpu/$helper" | awk '/NEEDED/ { print $NF }')" = "[libc.so]" ] || {
            echo "tpu: $helper needs more than the C library" >&2; exit 1; }
    done
    cp "$repo/tpu/NOTICE" "$img/tpu/"
}

# kvm_system board service, from support/kvm_system alone.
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
server() {
    local s=$out/server src=$out/server/src name file dep
    rm -rf "$s" "${img:?}/server"
    mkdir -p "$src" "$img/server"
    for name in cups libwebsockets glaze rapidyaml libjpeg-turbo libspng live555 curl multipart-parser-c transmission; do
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
    PATH="$host:$PATH" CROSS="$cross" CFLAGS="$(python3 "$repo/scripts/nanokvm_cpu_profile.py" server)" \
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
    local w=$out/web node
    node=$(lock node | awk '{ print $2 }')
    node=${node##*/}
    rm -rf "$w" "${img:?}/web"
    mkdir -p "$w/src" "$dl/pnpm-store" "$img"
    tar -xJf "$dl/$node" -C "$w"
    tar -xzf "$dl/exe.linux-x64-12.8.1.tgz" -C "$w"
    (cd "$repo/web" && tar --exclude=./node_modules --exclude=./dist -cf - .) | tar -xf - -C "$w/src"
    (
        export PATH=$w/${node%.tar.xz}/bin:$PATH
        cd "$w/src"
        "$w/package/pnpm" install --frozen-lockfile --store-dir "$dl/pnpm-store"
        "$w/package/pnpm" build
    )
    cp -r "$w/src/dist" "$img/web"
}

# Board tools: BusyBox devmem, nanokvm_update_edid and the EDID profiles,
# nkos-board-probe, usb-audio-capture, lolcat and zlib-ng.
tools() {
    local t=$out/tools e py=$host/python3
    rm -rf "$t" "${img:?}/tools"
    mkdir -p "$t" "$img/tools/edid" "$img/tools/usb-audio"
    NANOKVM_BUILDROOT_OUTPUT=$bo BUSYBOX_SOURCE_ARCHIVE=$dl/busybox-1.38.0.tar.bz2 JOBS=$jobs \
        sh "$repo/scripts/build-busybox-devmem.sh" "$t/devmem"
    cp "$t/devmem/devmem" "$t/devmem/busybox-LICENSE" "$img/tools/"

    # The headless-Linux console helper: the script, and the read-only FAT
    # disk that S03usbdev attaches next to the virtual drive with USB serial.
    mkdir -p "$img/tools/serial-console"
    cp "$repo/firmware/services/nanokvm-serial-console.sh" "$img/tools/serial-console/"
    "$py" "$repo/scripts/build-serial-console-disk.py" \
        --script "$repo/firmware/services/nanokvm-serial-console.sh" \
        --output "$img/tools/serial-console/nanokvm-serial-console.img"

    # As Buildroot builds a target package: TARGET_CFLAGS, then its strip.
    e=$t/edid
    cp -r "$repo/support/nanokvm_update_edid" "$e"
    # Resolve shared receiver headers from the original source directory.
    make -C "$e" CC="${cross}gcc" RISCV_FLAGS= LDFLAGS=-ztext CPPFLAGS="-I$repo/support/nanokvm_update_edid" \
        CFLAGS="$(python3 "$repo/scripts/nanokvm_cpu_profile.py" userspace) -D_LARGEFILE_SOURCE -D_LARGEFILE64_SOURCE -D_FILE_OFFSET_BITS=64 -g0 -Wall -Wextra -Werror"
    "${cross}strip" --remove-section=.comment --remove-section=.note \
        -o "$img/tools/nanokvm_update_edid" "$e/nanokvm_update_edid"
    "$py" "$repo/scripts/build-qhd-edid.py" --input "$e/E21_NanoKVM.bin" --output "$e/NanoKVM-QHD30.bin"
    "$py" "$repo/scripts/build-monitor-edids.py" --input "$e/E21_NanoKVM.bin" --output "$e/monitor-profiles"
    "$py" "$repo/firmware/probes/edid120/build_experimental_edid.py" \
        --input "$e/NanoKVM-QHD30.bin" --output "$e/NanoKVM-720p120.bin" --force
    "$py" "$repo/firmware/probes/edid120/build_experimental_qhd40.py" \
        --input "$e/NanoKVM-720p120.bin" --output "$e/NanoKVM-QHD40.bin" --force
    "$py" "$repo/firmware/probes/edid120/build_experimental_fhd_high.py" --rate 75 \
        --input "$e/NanoKVM-QHD40.bin" --output "$e/NanoKVM-final-video-profiles.bin" --force
    "$py" "$repo/firmware/probes/edid120/build_final_monitor_profiles.py" \
        --input "$e/NanoKVM-final-video-profiles.bin" --output "$e/monitor-profiles"
    "$py" "$repo/scripts/build-portrait-edid.py" --input "$e/E21_NanoKVM.bin" --output "$e/NanoKVM-portrait-1080x1920.bin"
    "$py" "$repo/scripts/build-portrait-edid.py" --profile hd --input "$e/E21_NanoKVM.bin" --output "$e/NanoKVM-portrait-720x1280.bin"
    "$py" "$repo/scripts/build-portrait-edid.py" --profile max --input "$e/E21_NanoKVM.bin" --output "$e/NanoKVM-portrait-1440x2560.bin"
    "$py" "$repo/scripts/build-portrait-edid.py" --rates --input "$e/E21_NanoKVM.bin" --output "$e/portrait-rates"
    "$py" "$repo/scripts/build-wide-monitor-edids.py" --input "$e/E21_NanoKVM.bin" --output "$e/wide-rates"
    cp "$e/NanoKVM-QHD30.bin" "$e"/NanoKVM-portrait-*.bin "$e"/portrait-rates/NanoKVM-portrait-*.bin "$e"/monitor-profiles/NanoKVM-monitor-*.bin \
        "$e"/monitor-profiles/NanoKVM-cube-monitor-*.bin "$e"/wide-rates/NanoKVM-monitor-*.bin "$img/tools/edid/"
    cp "$e/monitor-profiles/NanoKVM-monitor-auto.bin" "$img/tools/edid/NanoKVM-final-video-profiles.bin"
    cp "$e/E21_NanoKVM.bin" "$img/tools/edid/NanoKVM-stock.bin"
    # Last, so the generator chain keeps its pinned inputs: every profile but
    # the stock one lets the source send full-range RGB.
    find "$img/tools/edid" -name 'NanoKVM-*.bin' ! -name NanoKVM-stock.bin -print0 |
        xargs -0 "$py" "$repo/scripts/edid-rgb-range.py"

    local cpu_flags
    read -r -a cpu_flags <<< "$(python3 "$repo/scripts/nanokvm_cpu_profile.py" userspace)"
    python3 "$repo/scripts/nanokvm_cpu_profile.py" userspace --record "$t/cpu-profile.json" --compiler "${cross}gcc"
    "${cross}gcc" "${cpu_flags[@]}" -static -Wall -Wextra -Werror "$repo/firmware/boards/nkos-board-probe.c" -o "$t/nkos-board-probe"
    "${cross}strip" -o "$img/tools/nkos-board-probe" "$t/nkos-board-probe"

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
    (cd "$exf" && export PATH="$host:$PATH" &&
        ./configure --host=riscv64-buildroot-linux-musl FILECMD=file MANIFEST_TOOL=: --prefix=/usr CC="${cross}gcc" AR="${cross}ar" \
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
    "${cross}gcc" "${cpu_flags[@]}" -std=c11 -g0 -Wall -static "$t/lolcat/lolcat.c" -lm -o "$t/lolcat/lolcat"
    "${cross}strip" --remove-section=.comment --remove-section=.note \
        -o "$img/tools/lolcat/lolcat" "$t/lolcat/lolcat"
    cp "$t/lolcat/LICENSE" "$img/tools/lolcat/"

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

    # zlib-ng as libz.so.1 for apk, curl and ssh (nanokvm-zlib replaces
    # Alpine's zlib). Its chunked copies use misaligned words, which the C906
    # handles in hardware; -mtune=thead-c906 already allows them, and
    # -mno-strict-align states it for this library. The C906 has neither
    # RVV 1.0 nor Zbc. Without XTheadVector, which GCC would use for
    # inline copies, so that the many processes loading this library keep no
    # vector state. platform/zlib-ng/*.patch: the hash table slides four entries
    # at a time. CRC-32 uses slicing-by-8 for short inputs and for the tail
    # of the small Chorba variant (platform/README.md).
    # Without the runtime CPU dispatch: on the C906 every function is the
    # generic one, called directly.
    unpack_git zlib-ng . "$t/zlib-ng"
    apply_patches "$t/zlib-ng" "$here/zlib-ng"
    "$host/cmake" -S "$t/zlib-ng" -B "$t/zlib-ng/build" -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=riscv64 \
        -DCMAKE_C_COMPILER="${cross}gcc" -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS_RELEASE=-DNDEBUG \
        -DCMAKE_C_FLAGS="${cpu_flags[*]/_xtheadvector/} -mno-strict-align -ffile-prefix-map=$t/zlib-ng=zlib-ng" \
        -DZLIB_COMPAT=ON -DWITH_RVV=OFF -DWITH_RISCV_ZBC=OFF -DWITH_RUNTIME_CPU_DETECTION=OFF \
        -DWITH_GTEST=OFF -DBUILD_TESTING=OFF
    "$host/cmake" --build "$t/zlib-ng/build" -j "$jobs"
    mkdir -p "$img/tools/zlib-ng"
    "${cross}strip" --strip-unneeded --remove-section=.comment --remove-section=.note \
        -o "$img/tools/zlib-ng/libz.so.1.3.2.zlib-ng" "$t/zlib-ng/build/libz.so.1.3.2.zlib-ng"
    # nanokvm-zlib provides zlib 1.3.2 and so:libz.so.1: it must export every
    # symbol, with its version node, that Alpine's libz.so.1.3.2 exports.
    "${cross}readelf" --dyn-syms -W "$img/tools/zlib-ng/libz.so.1.3.2.zlib-ng" |
        awk '$7 != "UND" && $5 != "LOCAL" && $8 ~ /@/ { print $8 }' | sed 's/@@/@/' | LC_ALL=C sort -u > "$t/zlib-ng/symbols"
    local missing
    missing=$(LC_ALL=C comm -23 "$repo/firmware/alpine/packages/nanokvm-zlib/zlib-1.3.2.symbols" "$t/zlib-ng/symbols")
    [ -z "$missing" ] || { echo "zlib-ng does not export these zlib 1.3.2 symbols:" $missing >&2; exit 1; }
    cp "$t/zlib-ng/LICENSE.md" "$img/tools/zlib-ng/"

    # musl, the C library and dynamic linker of every dynamically linked program (nanokvm-musl replaces Alpine's
    # musl): the release Alpine 3.24 ships with Alpine's patches (platform/musl/0001-0006), built as Alpine builds
    # it (rv64gc, musl's own -O2 profile), plus memcpy, memmove, memset and memcmp for the C906 (0010; README).
    local musl_archive musl_version
    musl_archive=$(lock musl | awk '{ print $2 }')
    musl_version=$(echo "${musl_archive##*/}" | sed -E 's/^musl-([0-9.]+)\.tar\.gz$/\1/')
    rm -rf "$t/musl"
    mkdir -p "$t/musl"
    tar -xzf "$dl/${musl_archive##*/}" -C "$t/musl" --strip-components=1
    apply_patches "$t/musl" "$here/musl"
    echo "$musl_version" > "$t/musl/VERSION"
    (cd "$t/musl" && CROSS_COMPILE="$cross" CC="${cross}gcc" \
        CFLAGS="-march=rv64gc -mabi=lp64d -ffile-prefix-map=$t/musl=musl" \
        LDFLAGS="-Wl,-soname,libc.musl-riscv64.so.1" ./configure --host=riscv64-linux-musl --prefix=/usr > /dev/null &&
        make -j "$jobs" lib/libc.so > /dev/null)
    mkdir -p "$img/tools/musl"
    "${cross}strip" --strip-unneeded --remove-section=.comment --remove-section=.note \
        -o "$img/tools/musl/ld-musl-riscv64.so.1" "$t/musl/lib/libc.so"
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

# Assemble the package payloads from packages.list.
payloads() {
    local p=$out/payloads gen pkg type path mode src dest file
    rm -rf "$p"
    gen=$out/payloads-gen
    rm -rf "$gen"
    mkdir -p "$gen"
    # Written below once the application payload is complete.
    : > "$gen/build-manifest.json"
    : > "$gen/web-build-manifest.json"
    # No package owns the video settings now; the path stays protected so that
    # an update from a release that did keeps the settings a user changed.
    printf '+kvmapp/kvm\n' > "$gen/protected-paths"
    printf '%s\n' "${version#v}" > "$gen/version"
    # The release version and source commit live only in nanokvm-release, so
    # that a component package changes only when its files do.
    commit=$(git -C "$repo" rev-parse HEAD 2>/dev/null || echo unknown)
    [ -z "$(git -C "$repo" status --porcelain 2>/dev/null)" ] || commit=$commit-dirty
    printf 'NAME="NanoKVM OS"\nVERSION="%s"\nALPINE_VERSION="3.24"\nBUILD_PROFILE="%s"\nSOURCE_COMMIT="%s"\n' \
        "$version" "$profile" "$commit" > "$gen/nanokvm-release"
    printf '%s\n' "$profile" > "$gen/nanokvm-build-profile"
    resolve() {
        case $1 in
            @*) echo "$img/${1#@}" ;;
            %*) echo "$gen/${1#%}" ;;
            *) echo "$repo/$1" ;;
        esac
    }
    while read -r pkg type path mode src; do
        case $pkg in ''|'#'*) continue ;; esac
        dest=$p/$pkg$path
        case $type in
            file)
                file=$(resolve "$src")
                [ -f "$file" ] || { echo "packages.list: missing $src" >&2; exit 1; }
                install -D -m "$mode" "$file" "$dest" ;;
            tree)
                file=$(resolve "$src")
                [ -d "$file" ] || { echo "packages.list: missing $src" >&2; exit 1; }
                [ -z "$(find "$file" -type l)" ] || { echo "packages.list: links below $src" >&2; exit 1; }
                mkdir -p "$dest"
                (cd "$file" && find . -type d) | while read -r dir; do mkdir -p "$dest/$dir"; done
                (cd "$file" && find . -type f) | while read -r name; do install -m "$mode" "$file/$name" "$dest/$name"; done ;;
            dir) mkdir -p "$dest"; chmod "$mode" "$dest" ;;
            link) mkdir -p "$(dirname "$dest")"; ln -sfn "$src" "$dest" ;;
            *) echo "packages.list: unknown type $type" >&2; exit 1 ;;
        esac
    done < "$here/packages.list"
    # The files of each application payload, for support requests.
    for component in app web; do
        "$host/python3" - "$p/$component/kvmapp" <<'PY'
import hashlib, json, sys
from pathlib import Path
root = Path(sys.argv[1])
manifest = root / ('web-build-manifest.json' if root.parent.name == 'web' else 'build-manifest.json')
files = {str(p.relative_to(root)): hashlib.sha256(p.read_bytes()).hexdigest()
         for p in sorted(root.rglob('*')) if p.is_file() and not p.is_symlink() and p != manifest}
manifest.write_text(json.dumps({'files': files}, indent=2) + '\n')
PY
    done
}

# The packages, rootfs and image steps create files of several owners and run
# riscv64 programs. build.sh runs them as root of a user namespace instead of
# host root: newuidmap maps the subordinate IDs of /etc/subuid and /etc/subgid,
# and the namespace's own binfmt_misc (Linux 6.7 or newer) starts qemu.
in_userns() (
    local user sub_u sub_g
    user=$(id -un)
    sub_u=$(awk -F: -v u="$user" '$1 == u { print $2; exit }' /etc/subuid 2>/dev/null)
    sub_g=$(awk -F: -v u="$user" '$1 == u { print $2; exit }' /etc/subgid 2>/dev/null)
    if [ -z "$sub_u" ] || [ -z "$sub_g" ] || ! command -v newuidmap > /dev/null || ! command -v newgidmap > /dev/null; then
        echo "The $1 step needs newuidmap and newgidmap (package uidmap) and subordinate" >&2
        echo "IDs for $user in /etc/subuid and /etc/subgid; see platform/README.md." >&2
        exit 1
    fi
    local sync pid="" status=0 ready_fd mapped_fd deadline
    sync=$(mktemp -d)
    cleanup_userns() {
        if [ -n "$pid" ]; then
            kill "$pid" 2>/dev/null || true
            wait "$pid" 2>/dev/null || true
        fi
        rm -rf "$sync"
    }
    trap cleanup_userns EXIT
    trap 'exit 130' INT
    trap 'exit 143' TERM
    mkfifo "$sync/ready" "$sync/mapped"
    # Opening read/write avoids an unbounded FIFO open if unshare fails early.
    exec {ready_fd}<>"$sync/ready"
    exec {mapped_fd}<>"$sync/mapped"
    unshare --user --mount --pid --fork --kill-child \
        bash -c 'echo > "$1/ready"; read -r _ < "$1/mapped"; shift; exec "$@"' sh "$sync" \
        env NANOKVM_USERNS=1 bash "$here/build.sh" -o "$out" -j "$jobs" ${eckey:+-e "$eckey"} ${devkey:+-d} ${laterkey:+-u} "$1" &
    pid=$!
    deadline=$((SECONDS + 30))
    until read -r -t 0.1 -u "$ready_fd" _; do
        if ! kill -0 "$pid" 2>/dev/null; then
            wait "$pid" || status=$?
            pid=
            echo "User namespace exited before reporting ready" >&2
            [ "$status" -ne 0 ] || status=1
            exit "$status"
        fi
        if [ "$SECONDS" -ge "$deadline" ]; then
            echo "Timed out waiting for user namespace startup" >&2
            exit 1
        fi
    done
    newuidmap "$pid" 0 "$(id -u)" 1 1 "$sub_u" 65535 || exit $?
    newgidmap "$pid" 0 "$(id -g)" 1 1 "$sub_g" 65535 || exit $?
    echo >&"$mapped_fd"
    wait "$pid" || status=$?
    pid=
    exit "$status"
)

# The build host's qemu-user (Ubuntu 26.04: static binaries). The binfmt entry
# below opens it at registration, so it runs inside the chroots too.
qemu=/usr/bin/qemu-riscv64
# Our userspace code uses the C906's T-Head extensions (cpu-profile.json), which
# qemu's default RISC-V CPU lacks, and the chroot steps run some of it: zlib-ng
# as libz.so.1 in apk and kmod. qemu has no XTheadVector, which nothing loaded
# there uses. (-cpu thead-c906 would warn on every program about zfa.)
qemu_cpu=rv64,xtheadba=true,xtheadbb=true,xtheadbs=true,xtheadcmo=true,xtheadcondmov=true,xtheadfmemidx=true
qemu_cpu=$qemu_cpu,xtheadmac=true,xtheadmemidx=true,xtheadmempair=true,xtheadsync=true

register_qemu() {
    local bfm
    if [ ! -x "$qemu" ]; then
        echo "The packages and rootfs steps need $qemu (package qemu-user); see platform/README.md." >&2
        exit 1
    fi
    # The mounts of the chroot steps stay in this namespace.
    mount --make-rprivate /
    bfm=$(mktemp -d)
    mount -t binfmt_misc binfmt_misc "$bfm"
    # F: the kernel opens qemu now, so it need not exist inside the chroot.
    printf '%s%s:F' ':nkos-riscv64:M::\x7fELF\x02\x01\x01\x00\x00\x00\x00\x00\x00\x00\x00\x00\x02\x00\xf3\x00:\xff\xff\xff\xff\xff\xff\xff\x00\xff\xff\xff\xff\xff\xff\xff\xff\xfe\xff\xff\xff:' \
        "$qemu" > "$bfm/register"
}

# A fresh Alpine 3.24 minirootfs in $1.
alpine_tree() {
    rm -rf "$1"
    mkdir -p "$1"
    tar --numeric-owner -xzf "$dl/alpine-minirootfs-3.24.4-riscv64.tar.gz" -C "$1"
}

# Run a command in the Alpine tree $1 with /dev, /proc, /sys, the host DNS
# configuration and, in $BIND (SOURCE:TARGET), one more directory.
in_chroot() (
    local root=$1
    shift
    mkdir -p "$root/dev" "$root/proc" "$root/sys"
    mount --rbind /dev "$root/dev"
    mount -t proc proc "$root/proc"
    mount --rbind /sys "$root/sys"
    if [ -n "${BIND:-}" ]; then
        mkdir -p "$root${BIND#*:}"
        mount --bind "${BIND%%:*}" "$root${BIND#*:}"
    fi
    # A lazy unmount also detaches the submounts of /dev and /sys.
    trap 'rc=$?; umount -l "$root/dev"; umount -l "$root/proc"; umount -l "$root/sys"
          [ -z "${BIND:-}" ] || umount -l "$root${BIND#*:}"; exit $rc' EXIT
    cp -L /etc/resolv.conf "$root/etc/resolv.conf"
    QEMU_CPU=$qemu_cpu chroot "$root" "$@"
)

# The ECDSA signing key: -e ECKEY, or with -d a local test key created
# on the first run. Never a key nobody chose: an image trusts it for every
# repository.
signing_key() {
    local tmp
    if [ -n "$eckey" ]; then
        ecfile=$eckey
    elif [ -n "$laterkey" ]; then
        # One key for all steps of this OUTPUT, never a published or test key.
        mkdir -p "$out/keys/build"
        ecfile=$(find "$out/keys/build" -name 'nanokvm-build-ec-*.key' | LC_ALL=C sort | head -n 1)
        if [ -z "$ecfile" ]; then
            tmp=$out/keys/build/new-ec
            openssl genpkey -algorithm EC -pkeyopt ec_paramgen_curve:P-256 -out "$tmp.key" 2> /dev/null
            openssl pkey -in "$tmp.key" -pubout -out "$tmp.pub" 2> /dev/null
            ecfile=$out/keys/build/nanokvm-build-ec-$(openssl pkey -pubin -in "$tmp.pub" -outform DER | sha256sum | cut -c1-8).key
            mv "$tmp.key" "$ecfile"
            mv "$tmp.pub" "$(ec_public "$ecfile")"
        fi
    elif [ -z "$devkey" ]; then
        echo "APK signing key required: -e path/to/key.key, or -d for a local EC test key" >&2
        exit 2
    else
        echo "Signing with a local EC test key: do not publish these packages or this image" >&2
        ecfile=
        if [ -d "$out/keys" ]; then
            ecfile=$(find "$out/keys" -name 'nanokvm-test-ec-*.key' | LC_ALL=C sort | head -n 1)
        fi
        mkdir -p "$out/keys"
        if [ -z "$ecfile" ]; then
            tmp=$out/keys/new-ec
            openssl genpkey -algorithm EC -pkeyopt ec_paramgen_curve:P-256 -out "$tmp.key" 2> /dev/null
            openssl pkey -in "$tmp.key" -pubout -out "$tmp.pub" 2> /dev/null
            ecfile=$out/keys/nanokvm-test-ec-$(openssl pkey -pubin -in "$tmp.pub" -outform DER | sha256sum | cut -c1-8).key
            mv "$tmp.key" "$ecfile"
            mv "$tmp.pub" "$(ec_public "$ecfile")"
            echo "Created APK signing key $ecfile"
        fi
    fi
    ecpub=$(ec_public "$ecfile")
    "$repo/scripts/check-ec-key.sh" "$ecfile" "$ecpub"
}

# Copy $1 of the published repository NANOKVM_PREVIOUS (an URL or a
# directory) to $2. Returns 1 when it does not have $1.
previous_file() {
    local code fallback
    case $NANOKVM_PREVIOUS in
        http://*|https://*)
            code=$(curl -sS -L -o "$2" -w '%{http_code}' "$NANOKVM_PREVIOUS/$1") || {
                echo "Cannot read $NANOKVM_PREVIOUS/$1" >&2; exit 1; }
            [ "$code" != 200 ] || return 0
            rm -f "$2"
            [ "$code" = 404 ] || { echo "$NANOKVM_PREVIOUS/$1: HTTP $code" >&2; exit 1; }
            # A new major can be built before its beta feed exists.
            # Use only its own stable feed as fallback for the beta manifest;
            # network/server errors and missing APKs must still fail visibly.
            if [ "$1" = packages.json ]; then
                case $NANOKVM_PREVIOUS in
                    https://dormancygrace.github.io/NanoKVM-OS/testing/alpine/*)
                        fallback=${NANOKVM_PREVIOUS/\/testing\/alpine\//\/stable\/alpine\/}
                        echo "Testing manifest not published; reusing stable packages from $fallback" >&2
                        NANOKVM_PREVIOUS=$fallback
                        previous_file "$1" "$2"
                        return $? ;;
                esac
            fi
            return 1 ;;
        *)
            [ -f "$NANOKVM_PREVIOUS/$1" ] || return 1
            cp "$NANOKVM_PREVIOUS/$1" "$2" ;;
    esac
}

# The version of each package (scripts/package-versions.py): a package keeps
# the version and the file it was published with while its payload and recipe
# stay the same. NANOKVM_PREVIOUS is the published repository directory with
# the packages.json of the previous release. Without it, or before the first
# release with packages.json, build every package.
package_versions() {
    local v=$b/build/versions apkver dir=$b/build/repo/stock/recipes/riscv64 file sum source feed baseline peer_feed= primary_manifest peer_manifest previous=()
    apkver=${NANOKVM_APK_VERSION:-$(sed -n 's/^NANOKVM_APK_VERSION=//p' "$repo/firmware/alpine/release.env")}
    mkdir -p "$v"
    if [ -n "${NANOKVM_PREVIOUS:-}" ] && previous_file packages.json "$v/previous.json"; then
        primary_manifest=$v/previous.json
        case $NANOKVM_PREVIOUS in
            https://dormancygrace.github.io/NanoKVM-OS/testing/alpine/*)
                peer_feed=${NANOKVM_PREVIOUS/\/testing\/alpine\//\/stable\/alpine\/}
                peer_manifest=$v/stable.json
                baseline=$("$host/python3" "$repo/scripts/package-versions.py" baseline --version "$apkver" --previous "$primary_manifest")
                if NANOKVM_PREVIOUS=$peer_feed previous_file packages.json "$peer_manifest"; then
                    if [ "$baseline" = stable ]; then
                        feed=$NANOKVM_PREVIOUS
                        NANOKVM_PREVIOUS=$peer_feed
                        peer_feed=$feed
                        primary_manifest=$v/stable.json
                        peer_manifest=$v/previous.json
                    fi
                    previous+=(--peer "$peer_manifest")
                elif [ "$baseline" = stable ]; then
                    echo "Missing stable package manifest" >&2
                    exit 1
                fi ;;
        esac
        previous+=(--previous "$primary_manifest")
    fi
    "$host/python3" "$repo/scripts/package-versions.py" select --payloads "$b/build/payloads" \
        --recipes "$repo/firmware/alpine/packages" --version "$apkver" "${previous[@]}" --output "$v"
    [ "${#previous[@]}" -gt 0 ] || return 0
    mkdir -p "$dir"
    "$host/python3" "$repo/scripts/package-versions.py" reused --versions "$v/versions.json" "${previous[@]}" > "$v/reused"
    while read -r file sum source; do
        feed=$NANOKVM_PREVIOUS
        if [ "$source" = peer ]; then feed=$peer_feed; fi
        NANOKVM_PREVIOUS=$feed previous_file "$file" "$dir/$file" || { echo "$feed/$file is missing" >&2; exit 1; }
        echo "$sum  $dir/$file" | sha256sum -c --quiet || { echo "$file differs from packages.json" >&2; exit 1; }
    done < "$v/reused"
}

# Build the OS packages with abuild in an Alpine riscv64 tree.
packages() (
    local b=$out/apk-builder
    register_qemu
    signing_key
    alpine_tree "$b"
    in_chroot "$b" /sbin/apk --no-cache add alpine-sdk coreutils musl-utils
    mkdir -p "$b/build/src/scripts" "$b/build/src/firmware/alpine" "$b/root/.abuild"
    cp "$repo/scripts/build-alpine-packages.sh" "$repo/scripts/check-ec-key.sh" "$b/build/src/scripts/"
    cp -r "$repo/firmware/alpine/packages" "$repo/firmware/alpine/release.env" "$b/build/src/firmware/alpine/"
    cp -a "$out/payloads" "$b/build/payloads"
    # A test image trusts the test keys too; nanokvm-keys owns them there.
    if [ -n "$devkey" ]; then
        install -m 0644 "$ecpub" "$b/build/payloads/keys/etc/apk/keys/"
    fi
    trap 'rm -f "$b/root/.abuild/release.key"' EXIT
    install -m 0600 "$ecfile" "$b/root/.abuild/release.key"
    install -m 0644 "$ecpub" "$b/root/.abuild/$(basename "$ecpub")"
    install -m 0644 "$ecpub" "$b/etc/apk/keys/"
    # Reused packages carry the release signature, also with -d.
    for pub in "$repo"/firmware/alpine/keys/*.pub; do install -m 0644 "$pub" "$b/etc/apk/keys/"; done
    package_versions
    printf 'PACKAGER="NanoKVM OS"\n' > "$b/root/.abuild/abuild.conf"
    # -F: abuild runs as root of the namespace. -d: the packages compile
    # nothing, so their dependencies are not installed in the builder.
    in_chroot "$b" /usr/bin/env -i HOME=/root PATH=/usr/sbin:/usr/bin:/sbin:/bin \
        PACKAGER_PRIVKEY=/root/.abuild/release.key PACKAGER_PUBKEY="/root/.abuild/$(basename "$ecpub")" \
        SOURCE_DATE_EPOCH="$(git -C "$repo" log -1 --format=%ct)" PAYLOAD_ROOT=/build/payloads \
        REPODEST=/build/repo SRCDEST=/build/distfiles ABUILD_FLAGS='-F -d' PKGVERSIONS=/build/versions/versions.txt \
        /bin/sh /build/src/scripts/build-alpine-packages.sh stock
    # The release holds only the packages built here or reused from earlier
    # releases. Packages published on their own, including those nanokvm-release
    # depends on, are in the add-on repository on Pages.
    in_chroot "$b" /bin/sh -c 'cd /build/repo/stock/recipes/riscv64 && /sbin/apk verify ./*.apk'
    # Every package signature was verified before signing the new ECDSA index.
    in_chroot "$b" /bin/sh -c 'cd /build/repo/stock/recipes/riscv64 &&
        /sbin/apk --sign-key /root/.abuild/release.key --allow-untrusted mkndx \
            --description "$1" --output Packages.adb ./*.apk' sh "NanoKVM OS $version"
    rm -f "$b/root/.abuild/release.key"
    # Neither the RSA key nor Alpine keys can satisfy these checks.
    rm -rf "$b/build/verify"
    mkdir -p "$b/build/verify/ec"
    install -m 0644 "$ecpub" "$b/build/verify/ec/"
    in_chroot "$b" /sbin/apk --keys-dir /build/verify/ec verify \
        /build/repo/stock/recipes/riscv64/APKINDEX.tar.gz /build/repo/stock/recipes/riscv64/Packages.adb
    rm -rf "${rel:?}/apk"
    mkdir -p "$rel/apk"
    cp -a "$b/build/repo/stock/." "$rel/apk/"
    cp "$ecpub" "$rel/apk/"
    "$host/python3" "$repo/scripts/package-versions.py" manifest \
        --versions "$b/build/versions/versions.json" --repo "$rel/apk/recipes/riscv64"
)

# Alpine 3.24 root file system: the minirootfs with nanokvm-release from the
# packages step and its dependencies from the Alpine mirror.
rootfs() {
    local r=$out/rootfs/root pub path
    register_qemu
    signing_key
    rm -rf "$out/rootfs"
    alpine_tree "$r"
    # apk must trust the keys before it can install nanokvm-keys; it then takes
    # over these identical files (/etc/apk is not a protected path). The -u
    # build key is trusted only for the installation below.
    [ -z "$devkey$laterkey" ] || install -m 0644 "$ecpub" "$r/etc/apk/keys/"
    for pub in "$repo"/firmware/alpine/keys/*.pub; do install -m 0644 "$pub" "$r/etc/apk/keys/"; done
    # The v3 index, as on the device, with Alpine main and community.
    # nanokvm-release also depends on packages that are built and published on
    # their own (RustDesk, the computer sensors, the screen model): they come
    # from the signed index of the add-on repository, the line nanokvm-base
    # installs for the device, whose packages its signature authenticates by
    # hash.
    printf '%s\n' /mnt/nanokvm-apk/recipes/riscv64/Packages.adb \
        "$(cat "$repo/firmware/alpine/etc/apk/repositories.d/nanokvm-addons.list")" \
        https://dl-cdn.alpinelinux.org/alpine/v3.24/main \
        https://dl-cdn.alpinelinux.org/alpine/v3.24/community > "$r/etc/apk/repositories"
    # --preserve-env keeps QEMU_CPU for the package scripts and triggers, which
    # load the new libz.so.1 (kmod's depmod, for one). The network services of
    # Settings > Services and the OpenVPN client are selected next to
    # nanokvm-release, which does not depend on them: a device updated from a
    # release without them gets them from the server (base_packages in
    # server-cpp/src/osupdate/apkpkg.cpp, the same list).
    BIND=$rel/apk:/mnt/nanokvm-apk in_chroot "$r" /sbin/apk --no-cache --preserve-env add 'nanokvm-release>=5.0.0_alpha0' \
        lldpd lldpd-openrc net-snmp net-snmp-openrc nut nut-openrc openvpn
    # They are installed: the server does not install them again, so one the
    # user removes before its first check stays removed.
    mkdir -p "$r/etc/kvm"
    : > "$r/etc/kvm/base-packages"
    if [ "$kernel_profile" = debug ]; then
        # The debug tools of platform/debug-packages, from main and community.
        # shellcheck disable=SC2046 # one package name per word
        BIND=$rel/apk:/mnt/nanokvm-apk in_chroot "$r" /sbin/apk --no-cache --preserve-env add \
            $(sed 's/#.*//' "$here/debug-packages")
    fi
    rmdir "$r/mnt/nanokvm-apk"
    [ -z "$laterkey" ] || rm "$r/etc/apk/keys/${ecpub##*/}"
    # The repositories of the device: the v3 index of NanoKVM OS releases on
    # GitHub Pages (nanokvm-keys moves older devices there), Alpine main and
    # Alpine community, where LLDP and UPS (lldpd, nut) come from.
    case ${NANOKVM_CHANNEL:-stable} in
        stable) channel_path=stable/ ;;
        beta) channel_path=testing/ ;;
        *) echo 'Unknown NanoKVM release channel' >&2; exit 1 ;;
    esac
    printf '%s\n' "https://dormancygrace.github.io/NanoKVM-OS/${channel_path}alpine/v3.24/riscv64/Packages.adb" https://dl-cdn.alpinelinux.org/alpine/v3.24/main \
        https://dl-cdn.alpinelinux.org/alpine/v3.24/community > "$r/etc/apk/repositories"
    rm -f "$r/etc/resolv.conf"
    # The settings APIs call these; refuse an incomplete root.
    for path in usr/sbin/nkos-usb-internet etc/init.d/nanokvm-usb-internet usr/sbin/iw usr/sbin/nanokvm_update_edid etc/init.d/nanokvm-policy \
                usr/libexec/nanokvm/legacy/S50sshd usr/libexec/nanokvm/legacy/S38memory \
                usr/libexec/nanokvm/legacy/S34mssclamp kvmapp/system/bin/usb-audio-capture \
                usr/sbin/nkos-board-probe usr/sbin/nkos-board-select \
                usr/bin/nanokvm-rustdesk etc/init.d/nanokvm-rustdesk; do
        [ -x "$r/$path" ] || { echo "rootfs: missing $path" >&2; exit 1; }
    done
    for path in usr/share/nanokvm/host-sensors/nanokvm-sensors.exe usr/share/nanokvm/host-sensors/nanokvm-sensors.sh \
                usr/lib/nanokvm-tpu/models/screen.cvimodel; do
        [ -f "$r/$path" ] || { echo "rootfs: missing $path" >&2; exit 1; }
    done
    # RustDesk is off until it is switched on (server-cpp/src/rustdesk).
    [ ! -e "$r/etc/runlevels/default/nanokvm-rustdesk" ] || {
        echo "rootfs: nanokvm-rustdesk starts at boot" >&2; exit 1; }
    [ -d "$r/lib/modules/$(cat "$r/usr/lib/nanokvm/boot/kernel.release")" ] || {
        echo "rootfs: boot.sd and modules differ" >&2; exit 1; }
    # One provider owns the OpenSSL command, configuration and both ABI3 libraries.
    grep -qx 'P:nanokvm-openssl3' "$r/lib/apk/db/installed" &&
        ! grep -qxE 'P:(openssl|openssl3|libcrypto3|libssl3)' "$r/lib/apk/db/installed" || {
        echo "rootfs: OpenSSL is not exclusively nanokvm-openssl3's" >&2; exit 1; }
    # nanokvm-musl replaces Alpine's musl; both installed would share the dynamic linker.
    grep -qx 'P:nanokvm-musl' "$r/lib/apk/db/installed" && ! grep -qx 'P:musl' "$r/lib/apk/db/installed" &&
        [ "$(readlink "$r/lib/libc.musl-riscv64.so.1")" = ld-musl-riscv64.so.1 ] || {
        echo "rootfs: the C library is not nanokvm-musl's" >&2; exit 1; }
    # nanokvm-zlib replaces Alpine's zlib; both installed would share libz.so.1.
    ! grep -qx 'P:zlib' "$r/lib/apk/db/installed" && [ "$(readlink "$r/usr/lib/libz.so.1")" = libz.so.1.3.2.zlib-ng ] || {
        echo "rootfs: libz.so.1 is not nanokvm-zlib's" >&2; exit 1; }
    # Every trusted key belongs to a package (nanokvm-keys, alpine-keys), so
    # that updates can add and remove keys; this also catches an .apk-new.
    for pub in "$r"/etc/apk/keys/*; do
        awk -v name="${pub##*/}" '/^F:/ { dir = substr($0, 3) }
            /^R:/ && dir == "etc/apk/keys" && substr($0, 3) == name { found = 1 }
            END { exit !found }' "$r/lib/apk/db/installed" || {
            echo "rootfs: no package owns /etc/apk/keys/${pub##*/}" >&2; exit 1; }
    done
    for path in dev proc sys mnt/nanokvm-apk; do
        ! mountpoint -q "$r/$path" || { echo "rootfs: $path is still mounted" >&2; exit 1; }
    done
    awk -F: '/^P:/ { p = substr($0, 3) } /^V:/ { print p "=" substr($0, 3) }' "$r/lib/apk/db/installed" |
        LC_ALL=C sort > "$rel/installed-packages.txt"
    # The license each Alpine package declares (its SPDX expression).
    awk '/^P:/ { p = substr($0, 3) } /^V:/ { v = substr($0, 3) } /^L:/ { print p "=" v "\t" substr($0, 3) }' \
        "$r/lib/apk/db/installed" | LC_ALL=C sort > "$rel/installed-licenses.txt"
    # The USB flags of a new root (S03usbdev, hid.USBFlagsDir): the fresh-install
    # composition, usb.dev and an empty usb.disk0. The first preset reads them.
    mkdir -p "$r/etc/kvm/usb"
    : > "$r/etc/kvm/usb/.layout-v1"
    : > "$r/etc/kvm/usb/usb.dev"
    : > "$r/etc/kvm/usb/usb.disk0"
    # A new root starts with mDNS off: the SD image and a recovery that keeps
    # no settings both unpack this archive. No package owns the marker, so APK
    # install and upgrade hooks never change an existing installation's choice.
    printf '1\n' > "$r/etc/kvm/mdns_disabled"
    chmod 0600 "$r/etc/kvm/mdns_disabled"
    # With mDNS off its service stays out of the boot; the server adds it back
    # when mDNS is turned on (server-cpp/src/system/device_settings.cpp).
    rm -f "$r/etc/runlevels/default/nanokvm-mdns"
    tar --numeric-owner -czf "$rel/alpine-rootfs.tar.gz" --exclude='./boot/*' --exclude='./data/*' \
        --exclude='./dev/*' --exclude='./proc/*' --exclude='./sys/*' --exclude='./run/*' --exclude='./tmp/*' \
        -C "$r" .
}

clean() {
    rm -rf "${out:?}/apk-builder" "$out/rootfs"
}

# The SD card image: boot partition with fip.bin and the detect boot.sd,
# F2FS root partition from the rootfs step.
image() {
    rm -rf "${rel:?}/image"
    PATH=$bo/host/sbin:$host:$PATH "$host/python3" "$repo/scripts/build-alpine-sd-image.py" \
        --rootfs-archive "$rel/alpine-rootfs.tar.gz" --fip "$img/fip.bin" --f2fs-tools "$bo/host/sbin" \
        --output "$rel/image" --version "$version" --profile "$kernel_profile"
}

# The hash of every output. CI publishes them for each build of main and
# lists the outputs a pull request changes (scripts/compare-outputs.py).
hashes() {
    (cd "$img" && find . -type f ! -name SHA256SUMS -print0 | LC_ALL=C sort -z | xargs -0 -r sha256sum |
        sed 's|  \./|  |' > SHA256SUMS)
    [ -s "$img/SHA256SUMS" ] || { echo "No build outputs in $img" >&2; return 1; }
    echo "$(wc -l < "$img/SHA256SUMS") outputs: $img/SHA256SUMS"
}

stock_installer() {
    "$host/python3" "$repo/scripts/build-stock-installer.py" --build-root "$out" \
        --output "$rel/stock-installer" --version "$version"
}

source_archive() {
    local name=NanoKVM-OS-$version-source stage pkg url
    [ -z "$(git -C "$repo" status --porcelain)" ] || { echo 'Commit local changes first' >&2; exit 2; }
    stage=$(mktemp -d "$out/.source.XXXXXX")
    mkdir -p "$stage/$name/upstream/buildroot-packages" "$stage/$name/NanoKVM-OS"
    # The GPL-licensed inputs of the image. The rest of sources.lock is
    # fetched from its upstream by build.sh and is not redistributed here.
    for pkg in buildroot linux u-boot osdrv aic8800 sipeed-sdk opensbi busybox exfatprogs; do
        url=$(lock "$pkg" | awk '{ print $2 }')
        if [[ $url == *.git ]]; then cp "$dl/$pkg.tar" "$stage/$name/upstream/"
        else cp "$dl/${url##*/}" "$stage/$name/upstream/"; fi
    done
    # GPL userland of the initramfs, as downloaded and checked by Buildroot.
    for pkg in busybox e2fsprogs util-linux f2fs-tools; do
        cp -r "$dl/buildroot/$pkg" "$stage/$name/upstream/buildroot-packages/"
    done
    cp -r "$img/licenses" "$stage/$name/licenses"
    # This repository: the application (GPL-3.0) and every build recipe.
    git -C "$repo" archive HEAD | tar -x -C "$stage/$name/NanoKVM-OS"
    git -C "$repo" rev-parse HEAD > "$stage/$name/SOURCE-COMMIT"
    cp "$here/README.md" "$stage/$name/README.md"
    (cd "$stage/$name" && find . -type f ! -name SHA256SUMS -print0 | LC_ALL=C sort -z | xargs -0 sha256sum > SHA256SUMS)
    # xz -T0 writes the multithreaded format (blocks of 3 x the dictionary) on any number of CPUs, one included
    # (XZ Utils 5.4 and later), so the archive has the same bytes everywhere; -T1 wrote a single block.
    tar --sort=name --owner=0 --group=0 --numeric-owner --mtime="@$(git -C "$repo" log -1 --format=%ct)" \
        -C "$stage" -cf - "$name" | "$host/xz" -T0 -6 > "$out/$name.tar.xz"
    rm -rf "$stage"
    (cd "$out" && sha256sum "$name.tar.xz")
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
    declare -f
    exit 0
fi

case " ${steps[*]} " in
    *" kernel "* | *" kernel-state "* | *" modules "* | *" initramfs "* | *" boot "* | *" payloads "* | *" packages "* | *" rootfs "* | *" image "* | *" stock-installer "*)
        check_output_kernel_profile ;;
esac

# Buildroot requires invalidation when the SDK configuration changes. A
# namespace isolates entries even when local builds share a cache directory.
for step in "${steps[@]}"; do
    case $step in
        toolchain|kernel|kernel-state|modules|uboot|opensbi|fip|boot|native|tpu|system|server|tools)
            export CCACHE_NAMESPACE="nkos-$(toolchain_id)"; break ;;
    esac
done

for step in "${steps[@]}"; do
    case $step in
        fetch|toolchain|kernel|modules|uboot|opensbi|fip|initramfs|boot|native|tpu|system|server|web|tools|firmware|hashes|payloads)
            log "$step"; "$step" ;;
        kernel-state) log kernel-state; kernel_state ;;
        osdrv-source) log osdrv-source; osdrv_source ;;
        packages|rootfs|image|clean)
            if [ "${NANOKVM_USERNS:-0}" = 1 ]; then log "$step"; "$step"; else in_userns "$step"; fi ;;
        stock-installer) log stock-installer; stock_installer ;;
        source) log source; source_archive ;;
        toolchain-id) toolchain_id ;;
        cache-stats) "$host/ccache" --show-stats ;;
        *) usage ;;
    esac
done
