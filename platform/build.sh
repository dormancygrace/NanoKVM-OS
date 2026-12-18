#!/bin/bash
# NanoKVM OS platform helper: the pinned inputs and the package, root file
# system and SD card image steps of the LLVM build. soc/sg2002/llvm/build
# compiles everything (soc/sg2002/llvm/README.md); it uses this file's
# functions (component-functions) and runs the steps below in its output.
#
#   platform/build.sh [-o OUTPUT] [-j JOBS] [-e ECKEY | -d | -u] STEP...
#
# Steps:
#   fetch      download and verify every input pinned in sources.lock and ../soc/sg2002/sources.lock
# In the boardbuild directory of an LLVM build (OUTPUT/.llvm-build):
#   hashes     write OUTPUT/images/SHA256SUMS, the hash of every output
#   packages   signed APK repository of the OS packages
#   rootfs     Alpine 3.25 root file system with nanokvm-release
#   image      SD card image
#   stock-installer  experimental stock offline/SSH migration package
#   source     OUTPUT/NanoKVM-OS-VERSION-source.tar.xz, the GPL corresponding source
#              of the build (the clean checkout of the release commit is required)
#   clean      delete OUTPUT/apk-builder and OUTPUT/rootfs, whose files belong
#              to subordinate IDs (see packages)
#
# Outputs are in OUTPUT/images, the
# APK repository and the SD card image in OUTPUT/release. The packages step
# signs packages and both indexes with -e ECKEY, an ECDSA P-256/P-384 private
# key NAME.key with NAME.pub next to it. The public key must already be in
# firmware/alpine/keys; old public keys remain trusted for historical packages.
# For local tests -d creates an EC test key in OUTPUT/keys. Such an image also
# trusts that test key: never publish it. -u, for the Release workflow, signs
# with a throwaway key made in OUTPUT/keys/build; the image trusts only the
# published keys, and scripts/sign-release.sh then signs the repository with
# the release key, outside the build. With NANOKVM_PREVIOUS (the URL or directory of the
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
shift $((OPTIND - 1))
out=$(realpath -m "$out")
steps=("$@")
[ "${#steps[@]}" -gt 0 ] || usage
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
boards=(detect alpha beta pcie lite)

dl=$out/downloads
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


prepare_kernel_tree() {
    rm -rf "$out/kernel"
    mkdir -p "$out/kernel" "$kbuild"
    tar -xf "$dl/linux-7.3.9.tar.xz" -C "$out/kernel"
    mv "$out/kernel/linux-7.3.9" "$ksrc"
    # CONFIG_UNUSED_KSYMS_WHITELIST: exports the out-of-tree modules import.
    cp "$repo/soc/sg2002/kernel/ksyms-keep.txt" "$ksrc/nanokvm-ksyms-keep.txt"
    apply_patches "$ksrc" "$here/kernel" "$repo/soc/sg2002/kernel"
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

# The steps only the SG2002 boards have: the media and Wi-Fi modules, the boot
# chain, the media libraries, the TPU, the board service and the board firmware.
source "$repo/soc/sg2002/build-steps.sh"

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
    cc=$B/bb-clang
    cpu_flags=(-O2)
    configure_host=(--host="$A" --build=x86_64-linux-gnu)
    tool_path=$PATH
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

for step in "${steps[@]}"; do
    case $step in
        fetch) log fetch; fetch ;;
        hashes|packages|rootfs|image|stock-installer|source|clean)
            # OUTPUT is the boardbuild directory of soc/sg2002/llvm/build.
            [ -f "$out/.llvm-build" ] || { echo "$step: use the boardbuild directory of soc/sg2002/llvm/build as OUTPUT" >&2; exit 2; }
            if [ "$step" = hashes ]; then hashes; continue; fi
            case "$step" in
                packages|rootfs|image)
                    [ -n "$devkey$laterkey" ] || { echo "Images require -d or -u" >&2; exit 2; } ;;
            esac
            host=/usr/bin
            bo=$out/host-tools
            declare -F package_step >/dev/null || source "$here/package-steps.sh"
            package_step "$step" ;;
        *) echo "$step: the firmware is built by soc/sg2002/llvm/build (soc/sg2002/llvm/README.md)" >&2; exit 2 ;;
    esac
done
