#!/bin/bash
# Sourced by build.sh for the APKs, root filesystem, SD image and release archives.
# NKOS_SOC names another chip. What differs is in its chip.toml, and for the
# rootfs and image steps in its image.sh; the Pro has no SD card and makes its
# image in soc/ax630c/build-rootfs.sh.
soc=${NKOS_SOC:-sg2002}
chip_facts=$(python3 "$repo/scripts/chips.py" shell "$soc") || exit 2
eval "$chip_facts"
apk_arch=$chip_arch

package_step() {
    local version profile=stock
    if [ "$1" != clean ]; then
        version=${NANOKVM_VERSION:-$(sed -n 's/^NANOKVM_VERSION=//p' "$repo/firmware/alpine/release.env")}
    fi
    case $1 in
        payloads) log payloads; payloads ;;
        packages|rootfs|image|clean)
            if [ "${NANOKVM_USERNS:-0}" = 1 ]; then log "$1"; "$1"; else in_userns "$1"; fi ;;
        stock-installer) log stock-installer; stock_installer ;;
        source) log source; source_archive ;;
        *) usage ;;
    esac
}

# The public half of the EC key: NAME.pub next to NAME.key.
ec_public() { echo "${1%.key}.pub"; }

# Assemble the package payloads from packages.list and the SoC's list.
payloads() {
    local p=$out/payloads gen pkg type path mode src dest file twice
    local lists=("$here/packages.list" "$repo/soc/$soc/packages.list")
    # A payload path belongs to one list only.
    twice=$(awk '!/^#/ && NF { print $1 $3 }' "${lists[@]}" | sort | uniq -d)
    [ -z "$twice" ] || { echo "packages.list: listed twice: $twice" >&2; exit 1; }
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
    printf 'NAME="NanoKVM OS"\nVERSION="%s"\nALPINE_VERSION="3.25"\nBUILD_PROFILE="%s"\nSOURCE_COMMIT="%s"\n' \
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
    done < <(cat "${lists[@]}")
    # A package that follows a version of its own (scripts/package-versions.py).
    for file in "$img"/*.version; do [ ! -f "$file" ] || cp "$file" "$p/"; done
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
qemu=/usr/bin/qemu-$chip_qemu
# Our userspace code uses the C906's T-Head extensions (cpu-profile.json), which
# qemu's default RISC-V CPU lacks, and the chroot steps run some of it: zlib-ng
# as libz.so.1 in apk and kmod. qemu has no XTheadVector, which nothing loaded
# there uses. (-cpu thead-c906 would warn on every program about zfa.)
# chip_qemu_cpu names them.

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
    printf '%s%s:F' ":nkos-$apk_arch:M::"'\x7fELF\x0'"$((chip_elf_class / 32))"'\x01\x01\x00\x00\x00\x00\x00\x00\x00\x00\x00\x02\x00\x'"$chip_elf_machine"'\x00:\xff\xff\xff\xff\xff\xff\xff\x00\xff\xff\xff\xff\xff\xff\xff\xff\xfe\xff\xff\xff:' \
        "$qemu" > "$bfm/register"
}

# A fresh Alpine 3.25 minirootfs in $1.
alpine_tree() {
    rm -rf "$1"
    mkdir -p "$1"
    local url
    read -r _ url _ <<< "$(lock "$chip_minirootfs")"
    tar --numeric-owner -xzf "$dl/${url##*/}" -C "$1"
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
    QEMU_CPU=$chip_qemu_cpu chroot "$root" "$@"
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
            if [ "$code" = 200 ]; then
                [ "$1" != packages.json ] || resolved_previous=$NANOKVM_PREVIOUS
                return 0
            fi
            rm -f "$2"
            [ "$code" = 404 ] || { echo "$NANOKVM_PREVIOUS/$1: HTTP $code" >&2; exit 1; }
            # A new major can be built before its beta feed exists.
            # Use only its own stable feed as fallback for the beta manifest;
            # network/server errors and missing APKs must still fail visibly.
            if [ "$1" = packages.json ]; then
                case $NANOKVM_PREVIOUS in
                    https://dormancygrace.github.io/NanoKVM-OS/beta/alpine/*)
                        fallback=${NANOKVM_PREVIOUS/\/beta\/alpine\//\/stable\/alpine\/}
                        echo "Beta manifest not published; reusing stable packages from $fallback" >&2
                        NANOKVM_PREVIOUS=$fallback
                        previous_file "$1" "$2"
                        return $? ;;
                    https://dormancygrace.github.io/NanoKVM-OS/stable/alpine/v3.25/riscv64)
                        # Seed the first 3.25 build with the previous branch's
                        # package identities so unchanged APKs keep their digests.
                        NANOKVM_PREVIOUS=${NANOKVM_PREVIOUS/\/v3.25\//\/v3.24\/}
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
    local v=$b/build/versions apkver dir=$b/build/repo/stock/recipes/$apk_arch file sum source feed baseline peer_feed= primary_manifest peer_manifest resolved_previous= previous=()
    apkver=${NANOKVM_APK_VERSION:-$(sed -n 's/^NANOKVM_APK_VERSION=//p' "$repo/firmware/alpine/release.env")}
    mkdir -p "$v"
    if [ -n "${NANOKVM_PREVIOUS:-}" ] && previous_file packages.json "$v/previous.json"; then
        primary_manifest=$v/previous.json
        case $NANOKVM_PREVIOUS in
            https://dormancygrace.github.io/NanoKVM-OS/beta/alpine/*)
                peer_feed=${NANOKVM_PREVIOUS/\/beta\/alpine\//\/stable\/alpine\/}
                peer_manifest=$v/stable.json
                baseline=$("$host/python3" "$repo/scripts/package-versions.py" baseline --version "$apkver" --previous "$primary_manifest")
                if NANOKVM_PREVIOUS=$peer_feed previous_file packages.json "$peer_manifest"; then
                    peer_feed=$resolved_previous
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
        --recipes "$b/build/src/firmware/alpine/packages" --chip "$soc" --version "$apkver" "${previous[@]}" --output "$v"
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

# Build the OS packages with abuild in an Alpine tree of the chip.
packages() (
    local b=$out/apk-builder entry recipe
    register_qemu
    signing_key
    alpine_tree "$b"
    # abuild -d packages precompiled payloads without installing GCC.
    in_chroot "$b" /sbin/apk --no-cache add abuild coreutils musl-utils tar gzip xz zstd bash file binutils openssl libcurl libblkid
    if grep -Eq '^P:(gcc|g\+\+|alpine-sdk)$' "$b/lib/apk/db/installed"; then
        echo "Unexpected compiler in the package builder" >&2
        exit 1
    fi
    mkdir -p "$b/build/src/scripts" "$b/build/src/firmware/alpine" "$b/root/.abuild"
    cp "$repo/scripts/build-alpine-packages.sh" "$repo/scripts/check-ec-key.sh" "$b/build/src/scripts/"
    cp -r "$repo/firmware/alpine/packages" "$repo/firmware/alpine/release.env" "$b/build/src/firmware/alpine/"
    # The recipes of programs that are add-ons on the SG2002 and in the OS repository of the other chips.
    for entry in $chip_packages; do
        recipe=$here/chip/packages/${entry%%:*}
        [ ! -d "$recipe" ] || cp -r "$recipe" "$b/build/src/firmware/alpine/packages/"
    done
    # A chip's own recipes, and its files over the shared ones.
    [ ! -d "$repo/soc/$soc/packages" ] || cp -r "$repo/soc/$soc/packages" "$b/build/src/firmware/alpine/"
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
        CARCH="$chip_arch" CHIP_PACKAGES="$chip_packages" CHIP_BASE_DEPENDS="$chip_base_depends" \
        CHIP_RELEASE_DEPENDS="$chip_release_depends" REPODEST=/build/repo SRCDEST=/build/distfiles ABUILD_FLAGS='-F -d' PKGVERSIONS=/build/versions/versions.txt \
        /bin/sh /build/src/scripts/build-alpine-packages.sh stock
    # The release holds only the packages built here or reused from earlier
    # releases. Packages published on their own, including those nanokvm-release
    # depends on, are in the add-on repository on Pages.
    in_chroot "$b" /bin/sh -c 'cd /build/repo/stock/recipes/'"$apk_arch"' && /sbin/apk verify ./*.apk'
    # Every package signature was verified before signing the new ECDSA index.
    in_chroot "$b" /bin/sh -c 'cd "/build/repo/stock/recipes/$2" &&
        /sbin/apk --sign-key /root/.abuild/release.key --allow-untrusted mkndx \
            --description "$1" --output Packages.adb ./*.apk' sh "NanoKVM OS $version" "$apk_arch"
    rm -f "$b/root/.abuild/release.key"
    # Neither the RSA key nor Alpine keys can satisfy these checks.
    rm -rf "$b/build/verify"
    mkdir -p "$b/build/verify/ec"
    install -m 0644 "$ecpub" "$b/build/verify/ec/"
    in_chroot "$b" /sbin/apk --keys-dir /build/verify/ec verify \
        "/build/repo/stock/recipes/$apk_arch/APKINDEX.tar.gz" "/build/repo/stock/recipes/$apk_arch/Packages.adb"
    rm -rf "${rel:?}/apk"
    mkdir -p "$rel/apk"
    cp -a "$b/build/repo/stock/." "$rel/apk/"
    cp "$ecpub" "$rel/apk/"
    "$host/python3" "$repo/scripts/package-versions.py" manifest \
        --versions "$b/build/versions/versions.json" --repo "$rel/apk/recipes/$apk_arch"
)

# What soc/$soc/image.sh tells of the chip's root file system and image.
console=ttyS0                                    # the serial port of the login
chip_programs=() chip_files=()                   # that the root file system must have
check_chip_root() { :; }                         # called with the root file system
sd_image=()                                      # arguments of build-sd-image.py

# Alpine 3.25 root file system: the minirootfs with nanokvm-release from the
# packages step and its dependencies from the Alpine mirror.
rootfs() {
    local r=$out/rootfs/root pub path
    source "$repo/soc/$soc/image.sh"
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
    printf '%s\n' "/mnt/nanokvm-apk/recipes/$apk_arch/Packages.adb" "$(cat "$repo/$chip_addons_list")" \
        https://dl-cdn.alpinelinux.org/alpine/v3.25/main \
        https://dl-cdn.alpinelinux.org/alpine/v3.25/community > "$r/etc/apk/repositories"
    # --preserve-env keeps QEMU_CPU for the package scripts and triggers, which
    # load the new libz.so.1 (kmod's depmod, for one). The network services of
    # Settings > Services and the OpenVPN client are selected next to
    # nanokvm-release, which does not depend on them: a device updated from a
    # release without them gets them from the server (base_packages in
    # server-cpp/src/osupdate/apkpkg.cpp, the same list).
    [ "$console" = ttyS0 ] || printf '%s\n' "$console::respawn:/sbin/getty -L 115200 $console vt100" >> "$r/etc/inittab"
    BIND=$rel/apk:/mnt/nanokvm-apk in_chroot "$r" /sbin/apk --no-cache --preserve-env add 'nanokvm-release>=5.0.0_alpha0' \
        lldpd lldpd-openrc net-snmp net-snmp-openrc nut nut-openrc openvpn
    # They are installed: the server does not install them again, so one the
    # user removes before its first check stays removed.
    mkdir -p "$r/var/lib/nanokvm/device"
    : > "$r/var/lib/nanokvm/device/base-packages"
    if [ "$kernel_profile" = debug ]; then
        # The debug tools of soc/sg2002/debug-packages, from main and community.
        # shellcheck disable=SC2046 # one package name per word
        BIND=$rel/apk:/mnt/nanokvm-apk in_chroot "$r" /sbin/apk --no-cache --preserve-env add \
            $(sed 's/#.*//' "$repo/soc/sg2002/debug-packages")
    fi
    rmdir "$r/mnt/nanokvm-apk"
    [ -z "$laterkey" ] || rm "$r/etc/apk/keys/${ecpub##*/}"
    # The repositories of the device: the v3 index of NanoKVM OS releases on
    # GitHub Pages (nanokvm-keys moves older devices there), Alpine main and
    # Alpine community, where LLDP and UPS (lldpd, nut) come from.
    case ${NANOKVM_CHANNEL:-stable} in
        stable) channel_path=stable/ ;;
        beta) channel_path=beta/ ;;
        *) echo 'Unknown NanoKVM release channel' >&2; exit 1 ;;
    esac
    printf '%s\n' "https://dormancygrace.github.io/NanoKVM-OS/${channel_path}alpine/v3.25/$chip_feed/Packages.adb" https://dl-cdn.alpinelinux.org/alpine/v3.25/main \
        https://dl-cdn.alpinelinux.org/alpine/v3.25/community > "$r/etc/apk/repositories"
    rm -f "$r/etc/resolv.conf"
    # OpenRC and the server must agree on the installed helper paths.
    for helper in usb-gadget usb-normal usb-hid usb-network identity ethernet ipv6 wifi wifi-driver \
                  ssh-policy persistent-cron memory mss-clamp application watchdog firstboot-storage activate-kernel; do
        [ -x "$r/usr/libexec/nanokvm/$helper" ] || { echo "rootfs: missing helper $helper" >&2; exit 1; }
    done
    for script in "$r"/etc/init.d/S[0-9][0-9]*; do
        if [ -e "$script" ] || [ -L "$script" ]; then
            echo "rootfs: unexpected numbered init script $script" >&2
            exit 1
        fi
    done
    # The settings APIs call these; refuse an incomplete root.
    for path in usr/sbin/nkos-usb-internet etc/init.d/nanokvm-usb-internet usr/sbin/iw usr/sbin/ethtool usr/sbin/nanokvm_update_edid etc/init.d/nanokvm-policy \
                kvmapp/system/bin/usb-audio-capture usr/libexec/nanokvm/nkos-uvc usr/libexec/nanokvm/nkos-agent \
                usr/bin/nanokvm-rustdesk etc/init.d/nanokvm-rustdesk "${chip_programs[@]}"; do
        [ -x "$r/$path" ] || { echo "rootfs: missing $path" >&2; exit 1; }
    done
    for path in usr/share/nanokvm/host-sensors/nanokvm-sensors.exe usr/share/nanokvm/host-sensors/nanokvm-sensors.sh "${chip_files[@]}"; do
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
    check_chip_root "$r"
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
    # The USB flags of a new root (usb-gadget, hid.USBFlagsDir): the fresh-install
    # composition, usb.dev and an empty usb.disk0. The first preset reads them.
    mkdir -p "$r/etc/nkos/usb"
    : > "$r/etc/nkos/usb/.layout-v1"
    : > "$r/etc/nkos/usb/usb.dev"
    : > "$r/etc/nkos/usb/usb.disk0"
    # A new root starts with mDNS off: the SD image and a recovery that keeps
    # no settings both unpack this archive. No package owns the marker, so APK
    # install and upgrade hooks never change an existing installation's choice.
    printf '1\n' > "$r/etc/nkos/mdns_disabled"
    chmod 0600 "$r/etc/nkos/mdns_disabled"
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

# The SD card image: boot partition with boot.sd,
# F2FS root partition from the rootfs step.
image() {
    local f2fs=$bo/host/sbin
    # The SG2002 build has its own; the other chips take those of the build host.
    [ -x "$f2fs/mkfs.f2fs" ] || f2fs=$(dirname "$(command -v mkfs.f2fs)")
    source "$repo/soc/$soc/image.sh"
    rm -rf "${rel:?}/image"
    PATH=$bo/host/sbin:$host:$PATH "$host/python3" "$here/build-sd-image.py" \
        --rootfs-archive "$rel/alpine-rootfs.tar.gz" --f2fs-tools "$f2fs" "${sd_image[@]}" \
        --output "$rel/image" --version "$version" --profile "$kernel_profile"
}

stock_installer() {
    "$host/python3" "$repo/soc/sg2002/scripts/build-stock-installer.py" --build-root "$out" \
        --output "$rel/stock-installer" --version "$version"
}

# The corresponding source of the LLVM build: the GPL inputs that
# soc/sg2002/llvm/build uses, from the downloads of the boardbuild directory.
# musl (MIT), and compiler-rt, libc++ and libunwind (Apache-2.0 with the LLVM
# exception) need no source offer; the pinned upstream archives of them stay
# with their publishers, as do the other permissively licensed inputs.
source_archive() {
    local name=NanoKVM-OS-$version-source stage pkg url file sum
    [ -z "$(git -C "$repo" status --porcelain)" ] || { echo 'Commit local changes first' >&2; exit 2; }
    [ -d "$bo/nanokvm-licenses" ] || { echo "source: $bo/nanokvm-licenses is missing; run soc/sg2002/llvm/build first" >&2; exit 2; }
    fetch linux u-boot osdrv aic8800 sipeed-sdk opensbi busybox exfatprogs buildroot f2fs-tools
    stage=$(mktemp -d "$out/.source.XXXXXX")
    mkdir -p "$stage/$name/upstream" "$stage/$name/NanoKVM-OS"
    # Linux, U-Boot, BusyBox (initramfs and devmem), exfatprogs, f2fs-tools (of the
    # initramfs and the host) and Buildroot (its patches), and the Git inputs: osdrv, AIC8800, the
    # Sipeed SDK paths (FSBL) and upstream OpenSBI. All are checked against their pins.
    for pkg in linux u-boot osdrv aic8800 sipeed-sdk opensbi busybox exfatprogs buildroot f2fs-tools; do
        url=$(lock "$pkg" | awk '{ print $2 }')
        if [[ $url == *.git ]]; then
            check_git_archive "$pkg"
            cp "$dl/$pkg.tar" "$stage/$name/upstream/"
        else
            file=$dl/${url##*/}
            sum=$(lock "$pkg" | awk '{ print $3 }')
            echo "$sum  $file" | sha256sum -c --quiet
            cp "$file" "$stage/$name/upstream/"
        fi
    done
    # The license texts the build collected for the image.
    mkdir -p "$stage/$name/licenses"
    cp -r "$bo/nanokvm-licenses" "$stage/$name/licenses/initramfs"
    [ ! -d "$img/fip-licenses" ] || cp -r "$img/fip-licenses" "$stage/$name/licenses/fip"
    # This repository: the application (GPL-3.0), the patches and every build recipe.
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
