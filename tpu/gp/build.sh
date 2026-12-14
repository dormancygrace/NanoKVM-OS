#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Builds the TPU compute experiments (README.md): the small-core program and the two device programs,
# tpuplasma and sgdesk, linked statically except for the C library, like the nanokvm-tpu programs.
#
#   tpu/gp/build.sh -o OUTPUT [-d DEST]
#
# OUTPUT is a platform build output that has run the fetch, toolchain, kernel, modules, native and tpu
# steps: the cross compiler, the TPU runtime and the SOPHGO media libraries come from there. CROSS,
# TPU_INSTALL and MPI override each of them. DEST defaults to OUTPUT/tpu-gp. The desktop's fonts are
# drawn at build time from the host's DejaVu fonts (python3-pil, fonts-dejavu-core).
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
out= dest=
while getopts o:d: opt; do
    case $opt in
        o) out=$(realpath "$OPTARG") ;;
        d) dest=$OPTARG ;;
        *) sed -n '3,11p' "$0" >&2; exit 2 ;;
    esac
done
shift $((OPTIND - 1))
[ -n "$out" ] && [ $# -eq 0 ] || { sed -n '3,11p' "$0" >&2; exit 2; }
cross=${CROSS:-$out/buildroot-output/host/bin/riscv64-buildroot-linux-musl-}
tpu=${TPU_INSTALL:-$out/tpu/install}
mpi=${MPI:-$out/native/src/cvi_mpi}
dest=${dest:-$out/tpu-gp}
for need in "${cross}g++" "$tpu/lib/libcviruntime-static.a" "$mpi/include/cvi_venc.h" "$mpi/lib/libvenc.a"; do
    [ -e "$need" ] || { echo "build.sh: $need is missing: run platform/build.sh -o OUTPUT with the native and tpu steps" >&2; exit 1; }
done
mkdir -p "$dest/gen"
gen=$dest/gen
read -r -a cpu_flags <<< "$(python3 "$repo/scripts/nanokvm_cpu_profile.py" tpu)"
# The runtime's archives may hold link-time bytecode (platform/build.sh tpu builds them with -flto).
cpu_flags+=(-flto=auto)
paths=(-ffile-prefix-map="$repo"=. -ffile-prefix-map="$dest"=tpu-gp)

# The small core (C906L): rv64gc without vector, machine mode, position independent with no data relocations,
# embedded in the programs as bytes. It is one flat image, code, data and stack in one writable, executable
# segment.
sc_flags=(-march=rv64imafdc -mabi=lp64d -mcmodel=medany -O2 -ffreestanding -fno-pic -fno-stack-protector
          -nostdlib -nostartfiles -Wall -Wextra -Werror "${paths[@]}")
"${cross}gcc" "${sc_flags[@]}" -c -o "$gen/sc_start.o" "$here/sc/sc_start.S"
"${cross}gcc" "${sc_flags[@]}" -c -o "$gen/sc_main.o" "$here/sc/sc_main.c"
# It runs wherever it is loaded: no absolute address may be in it (only PC-relative relocations).
if "${cross}readelf" -rW "$gen/sc_start.o" "$gen/sc_main.o" | grep -E -q 'R_RISCV_(32|64|HI20|LO12_I|LO12_S)( |$)'; then
    echo "build.sh: absolute relocations in the small-core program" >&2; exit 1
fi
"${cross}gcc" "${sc_flags[@]}" -T "$here/sc/sc.ld" -Wl,--no-relax -Wl,-z,norelro -Wl,--build-id=none \
    -Wl,--no-warn-rwx-segments -o "$gen/sc_fw.elf" "$gen/sc_start.o" "$gen/sc_main.o"
"${cross}objcopy" -O binary "$gen/sc_fw.elf" "$gen/sc_fw.bin"
python3 - "$gen/sc_fw.bin" "$gen/sc_fw.h" <<'PY'
import sys
b = open(sys.argv[1], 'rb').read()
with open(sys.argv[2], 'w') as f:
    f.write('static const unsigned char sc_fw[] = {' + ','.join(str(x) for x in b) + '};\n')
    f.write(f'static const unsigned sc_fw_len = {len(b)};\n')
PY
# The desktop's page and fonts.
python3 "$here/desk/gen_font.py" "$gen/font.h"
python3 - "$here/desk/client.html" "$gen/client_html.h" <<'PY'
import sys
b = open(sys.argv[1], 'rb').read()
open(sys.argv[2], 'w').write('static const char CLIENT_HTML[] = {' + ','.join(str(x) for x in b) + ',0};\n')
PY

build() {  # name, sources..., then -- and the media libraries
    local name=$1 src=() libs=()
    shift
    while [ "$1" != -- ]; do src+=("$1"); shift; done
    shift
    libs=("$@")
    "${cross}g++" -std=gnu++17 -O2 -Wall -Wextra -Wno-missing-field-initializers -pthread "${cpu_flags[@]}" "${paths[@]}" \
        -D__CV181X__ -DOS_IS_LINUX -I"$mpi/include" -I"$tpu/include" -I"$here" -I"$here/sc" -I"$here/desk" -I"$gen" \
        "${src[@]}" "$here/tpugp.cpp" "$tpu/lib/libcviruntime-static.a" "$tpu/lib/libcvikernel-static.a" \
        -L"$mpi/lib" -Wl,-Bstatic -Wl,--start-group "${libs[@]}" -Wl,--end-group -Wl,-Bdynamic \
        -static-libstdc++ -static-libgcc -o "$gen/$name"
    "${cross}strip" --remove-section=.comment --remove-section=.note -o "$dest/$name" "$gen/$name"
    [ "$("${cross}readelf" -d "$dest/$name" | awk '/NEEDED/ { print $NF }')" = "[libc.so]" ] || {
        echo "build.sh: $name needs more than the C library" >&2; exit 1; }
}
build tpuplasma "$here/tpuplasma.cpp" -- -lvenc -lsys -lvdec -lmisc
build sgdesk "$here/desk/sgdesk.cpp" -- -lvpss -lrgn -lvenc -lsys -lvdec -lmisc -lgdc -lvi -lvo
install -m 0755 "$here/desk/run.sh" "$dest/sgdesk-run.sh"
ls -l "$dest/tpuplasma" "$dest/sgdesk" "$dest/sgdesk-run.sh"
