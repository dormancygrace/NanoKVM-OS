# build.sh: lzbench for the SG2002 and the Pro.
set -e
cd /tmp/lz; T=/home/user/llvm/c906/tool/bin; CL=/tmp/ne/clang-e9
one() { # NAME CHIP SRC "FLAGS"
  $CL $F -O2 -fomit-frame-pointer -ffreestanding -fno-builtin-memcpy -fno-stack-protector -DV=$1 $3 -c $2 -o o/$C-$1.o
  $T/llvm-objcopy --keep-global-symbol=$1_dec --keep-global-symbol=$1_fast o/$C-$1.o; }
mkdir -p o
RES="-isystem /home/user/pro/server/sdk/resource/include -isystem /tmp/lz/inc"
for C in sg2002 pro; do
  if [ $C = sg2002 ]; then F="--target=riscv64-linux-gnu -march=rv64gc_xtheadba_xtheadbb_xtheadbs_xtheadcondmov_xtheadmac_xtheadmemidx_xtheadmempair -mabi=lp64d -mtune=thead-c906 -mno-strict-align -mcmodel=medany -mno-relax $RES"; G=
  else F="--target=aarch64-linux-gnu -mcpu=ax630c $RES"; G=-mgeneral-regs-only; fi
  D=; M=
  for v in 1.11.1 1.12.0; do n=v$(echo $v | tr -d .)
    one $n v.c "-Iv$v -DLZ4_MEMORY_USAGE=12 $G"; M="$M C($n)"; D="$D D($n)"
    one ${n}_loop0 v.c "-Iv$v -DLZ4_MEMORY_USAGE=12 -DLZ4_FAST_DEC_LOOP=0 $G"; D="$D D(${n}_loop0)"
    if [ $C = pro ]; then one ${n}_neon v.c "-Iv$v -DLZ4_MEMORY_USAGE=12"; M="$M C(${n}_neon)"; D="$D D(${n}_neon)"; one ${n}_neon0 v.c "-Iv$v -DLZ4_MEMORY_USAGE=12 -DLZ4_FAST_DEC_LOOP=0";  D="$D D(${n}_neon0)"; fi
  done
  one ours u.c "-DOURS -Iub/lib -I/tmp/lzb/inc $G"; one ustock u.c "-I/tmp/lzb -I/tmp/lzb/inc $G"; one kern u.c "-Iub7/lib -I/tmp/lzb/inc $G"; D="$D D(ours) D(ustock) D(kern)"
  for k in old c906 src; do one k$k k.c "-std=gnu2x -w -I/tmp/ld/sh -I/tmp/ld/$k $G"; D="$D D(k$k)"; done
  $CL $F $G -O2 -ffreestanding -fno-stack-protector "-DDECS=$D" "-DCMPS=$M" -c b.c -o o/$C-b.o
  printf '.section .rodata\n.balign 8\n.globl data\ndata: .incbin "%s"\n.globl data_end\ndata_end:\n.balign 4096\n.globl pages\npages: .incbin "pages.bin"\n.globl pages_end\npages_end:\n' $C.bin > o/$C-d.S
  $CL $F -c o/$C-d.S -o o/$C-d.o
  $T/ld.lld -static --gc-sections -o lzbench-$C o/$C-*.o
done
ls -la lzbench-*
