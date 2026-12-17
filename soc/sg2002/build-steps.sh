# shellcheck shell=bash
# The build steps only the SG2002 boards have. platform/build.sh sources this
# file and runs the steps; they use its settings and helper functions.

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
        python3 "$repo/soc/sg2002/scripts/build-c906l-firmware.py" --cross "$cross" --opus-archive "$dl/opus-1.6.1.tar.gz" \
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
    env "${env[@]}" bash "$repo/soc/sg2002/scripts/build-mpi.sh"
    env "${env[@]}" "$host/python3" "$repo/soc/sg2002/scripts/build-isp.py"
    env "${env[@]}" NANOKVM_JSON_C_SOURCE="$n/src/json-c" NANOKVM_MINIZ_SOURCE="$n/src/miniz" \
        NANOKVM_MPI_THIRDPARTY_OUTPUT="$n/bin" "$host/python3" "$repo/soc/sg2002/scripts/build-mpi-bin.py"
    # Always ship one coherent HDMI-light bundle, regardless of inherited profile.
    env "${env[@]}" NANOKVM_SENSOR_SOURCE="$n/src/sensors" NANOKVM_INIH_SOURCE="$n/src/inih" \
        NANOKVM_MPI_THIRDPARTY_OUTPUT="$n/bin" NANOKVM_HDMI_LIGHT_OUTPUT="$n/hdmi-light" \
        "$host/python3" "$repo/soc/sg2002/scripts/build-hdmi-light.py"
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
        "$host/python3" "$repo/soc/sg2002/scripts/build-system.py"
    cp "$s/out/kvm_system" "$img/system/"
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
