#!/bin/sh
# board.sh ROUNDS SCALE: runs on the board from a directory in RAM holding base/ prof/ bench. Binds only inside private mount namespaces.
D=$(cd "${0%/*}" && pwd); rounds=$1 k=$2
A=$(uname -m); L=ld-musl-$A.so.1
Z=$(readlink -f /usr/lib/libz.so.1)
if [ "$1" = in ]; then
    v=$2; shift 2
    mount --bind "$D/$v/$L" "$(readlink -f /lib/$L)" && mount --bind "$D/$v/libcrypto.so.3" "$(readlink -f /usr/lib/libcrypto.so.3)" &&
    mount --bind "$D/$v/libssl.so.3" "$(readlink -f /usr/lib/libssl.so.3)" && mount --bind "$D/$v/libz" "$Z" || exit 1
    exec "$@"
fi
with() { v=$1; shift; unshare -m --propagation private "$D/board.sh" in "$v" "$@"; }
for v in base prof; do [ -e "$D/$v/libz" ] || cp "$D/$v"/libz.so* "$D/$v/libz"; done
# Each must run with the libraries it says.
for v in base prof; do with $v sh -c "sha256sum /lib/$L /usr/lib/libcrypto.so.3 /usr/lib/libssl.so.3 $Z" | awk '{print $1}' > "$D/sum.$v"
    (cd "$D/$v" && sha256sum $L libcrypto.so.3 libssl.so.3 libz) | awk '{print $1}' | cmp - "$D/sum.$v" || { echo "wrong libraries: $v"; exit 1; }; done
work="tls13-gcm:1500 tls13-chacha:1500 tls13-small:20000 tls12-gcm:1500 hs13-ec:40 hs13-rsa:20 hs12-rsa:20 sha256:40 sha1:40 sha512:40
zlib1:20 zlib6:6 zlib9:3 zlib-in:60 crc32:200 malloc:1000000 stdio:20000 strings:40000"
r=0
while [ $r -lt $rounds ]; do
    [ $((r % 2)) = 0 ] && order="base prof" || order="prof base"
    for w in $work; do for v in $order; do
        echo "$r $v $(with $v taskset 1 "$D/bench" ${w%:*} $(( ${w#*:} * k )) 2>&1)"
    done; done
    for v in $order; do
        # Process start: the dynamic loader, which the recording did not run. 40 starts, children's user + system time from times.
        echo "$r $v start $(with $v taskset 1 sh -c 'i=0; while [ $i -lt 40 ]; do openssl version >/dev/null; i=$((i+1)); done; times' | tail -1 |
            awk '{split($1,a,/[ms]/); split($2,b,/[ms]/); printf "%d 0", ((a[1]+b[1])*60+a[2]+b[2])*1000000}')"
    done
    r=$((r+1))
done
