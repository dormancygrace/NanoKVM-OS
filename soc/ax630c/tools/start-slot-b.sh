#!/bin/sh
# The factory SPL selects A on power-up. Leave recovery flags and warm
# returns from B alone. A failed B can also present as a bare A.
set -eu
cd /nkos
reg=$(devmem 0x02390024 32)
[ "$((reg))" = 4 ] || exit 0
[ -s rootfs.img ] && [ -f boot-once ] || exit 0

# B's initramfs unlinks boot-once. Only a successful boot creates a new
# inode after SSH starts. Pin the old one before trying B, so a failure
# even before the initramfs cannot send A back into the same attempt.
[ ! boot-once -ef attempted ] || exit 0
ln -fT boot-once attempted
sync
if /etc/init.d/S99checkboot systemB && reg=$(devmem 0x02390024 32) &&
   [ "$((reg & 0x3c))" = 40 ] && systemctl --no-block reboot; then
    exit 0
fi
/etc/init.d/S99checkboot systemA
exit 1
