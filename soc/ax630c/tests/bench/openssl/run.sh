#!/bin/sh
# run.sh: the OpenSSL that uses the crypto engine against the installed one: equal output, then MB/s and CPU time.
cd "$(dirname "$0")" || exit 1
new() { LD_LIBRARY_PATH=$PWD ./openssl "$@"; }
old() { openssl "$@"; }
new version
t=/tmp/ossl-test; mkdir -p $t; bad=0
k=000102030405060708090a0b0c0d0e0f; iv=f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff
for n in 1 100 511 512 513 1000 1024 4095 4096 5000 65536 65537 300000 1500000; do
	head -c $n /dev/urandom >$t/in
	for c in aes-128-ecb aes-128-cbc aes-128-ctr aes-256-cbc aes-256-ctr; do
		key=$k; [ "${c#aes-256}" = "$c" ] || key=$k$k
		new enc -$c -K $key -iv $iv -in $t/in -out $t/a 2>/dev/null; old enc -$c -K $key -iv $iv -in $t/in -out $t/b 2>/dev/null
		cmp -s $t/a $t/b || { echo "WRONG $c $n"; bad=1; }
		new enc -d -$c -K $key -iv $iv -in $t/a -out $t/c 2>/dev/null; cmp -s $t/in $t/c || { echo "WRONG -d $c $n"; bad=1; }
	done
	for d in sha1 sha256; do [ "$(new dgst -$d -r <$t/in)" = "$(old dgst -$d -r <$t/in)" ] || { echo "WRONG $d $n"; bad=1; }; done
done
rm -r $t; echo "wrong: $bad"
for w in old new; do for c in aes-128-gcm aes-256-gcm aes-128-ctr aes-128-cbc sha1 sha256; do
	for e in -elapsed ""; do echo "$w $c ${e:-cpu}: $($w speed $e -seconds 1 -bytes 1024 -evp $c 2>/dev/null | tail -1 | awk '{print $NF}') $($w speed $e -seconds 1 -bytes 16384 -evp $c 2>/dev/null | tail -1 | awk '{print $NF}')"; done
done; done
