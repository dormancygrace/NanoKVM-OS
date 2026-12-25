# lz4-uboot.bin: position-independent, for 0x50000000. Sources of lz4 1.11.1 and U-Boot's decoder in /tmp/lz, /tmp/lzb.
set -e
T=/home/user/llvm/c906/tool/bin; CL=/tmp/ne/clang-e9; o=${O:-/tmp/chk/uo}; mkdir -p $o
F="--target=aarch64-linux-gnu -mcpu=ax630c -mgeneral-regs-only -O2 -fomit-frame-pointer -ffreestanding -fno-stack-protector -fno-builtin-memcpy -fPIE -mno-outline-atomics -isystem /home/user/pro/server/sdk/resource/include -isystem /tmp/lz/inc $X"
$CL $F -c u.c -o $o/u.o
$CL $F -w -DLZ4_HEAPMODE=0 -DLZ4_FAST_DEC_LOOP=0 -I/tmp/lz/v1.11.1 -c /tmp/lz/v1.11.1/lz4.c -o $o/lz4.o
$CL $F -w -DLZ4_HEAPMODE=0 -DLZ4HC_HEAPMODE=0 -I/tmp/lz/v1.11.1 -c /tmp/lz/v1.11.1/lz4hc.c -o $o/hc.o
$CL $F -w -DV=ustock -I/tmp/lzb -I/tmp/lzb/inc -c /tmp/lz/u.c -o $o/ustock.o
$T/llvm-objcopy --keep-global-symbol=ustock_dec $o/ustock.o
printf 'SECTIONS{ . = 0x50000000; .text : { *(.text.entry) *(.text*) *(.rodata*) } .data : { *(.data*) *(.got*) } .bss : { *(.bss*) } /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) *(.dyn*) *(.gnu*) *(.hash) } }\n' > $o/l.ld
$T/ld.lld -static --gc-sections -e entry -T $o/l.ld $o/*.o -o $o/a.elf
$T/llvm-objcopy -O binary $o/a.elf ${B:-lz4-uboot.bin}
