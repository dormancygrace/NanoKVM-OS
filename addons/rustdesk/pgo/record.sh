#!/bin/sh
# Records the execution profile of the RustDesk add-on on a NanoKVM (README.md in this directory).
# SPDX-License-Identifier: AGPL-3.0-only
#
# record.sh PROGRAM RDLOAD
#   PROGRAM  the instrumented daemon: scripts/build-rustdesk-addon.py --pgo generate
#   RDLOAD   the load (pgo/load), built for riscv64gc-unknown-linux-musl
#
# Runs as root on a NanoKVM with an HDMI picture, the H.264 or H.265 codec and no RustDesk configuration of its
# own: it writes a temporary /etc/nanokvm-rustdesk/config.json (the app then opens its RustDesk bridge; USB is
# not changed), runs the sessions below and removes everything again. The counters are left in
# /var/tmp/nanokvm-rustdesk-pgo.
set -eu
[ $# -eq 2 ] || { echo "usage: record.sh PROGRAM RDLOAD" >&2; exit 2; }
program=$(readlink -f "$1")
load=$(readlink -f "$2")
etc=/etc/nanokvm-rustdesk
bridge=/run/nanokvm-rustdesk
if [ -e "$etc" ]; then
	echo "$etc exists: this device has a RustDesk configuration; record on one without" >&2
	exit 1
fi
work=$(mktemp -d /var/tmp/nanokvm-rustdesk-record.XXXXXX)
l= d=
own_etc=
# The load and the daemon of a session are this script's children: ended and reaped before their files go.
stop_children() {
	for p in $l $d; do kill -TERM "$p" 2> /dev/null || true; done
	for p in $l $d; do wait "$p" 2> /dev/null || true; done
	l= d=
}
cleanup() {
	stop_children
	if [ -n "$own_etc" ]; then
		rm -f "$etc/config.json"
		rmdir "$etc" || true
	fi
	rm -rf "$work"
}
trap cleanup EXIT
trap 'exit 1' INT TERM HUP
mkdir -p /var/tmp/nanokvm-rustdesk-pgo
umask 077
head -c 18 /dev/urandom | base64 | tr -d '/+=' > "$work/password"
mkdir "$etc"
own_etc=1
cat > "$etc/config.json" <<EOF
{
  "service_enabled": true,
  "audio_enabled": true,
  "webrtc_enabled": true,
  "listen_address": "127.0.0.1",
  "password_mode": "permanent",
  "password": "$(cat "$work/password")",
  "use_official_id_server": false,
  "rendezvous_server": "127.0.0.1",
  "server_key": "$("$load" --server-key)",
  "admin_socket": "$work/control.sock",
  "audio_socket": "$work/audio.sock",
  "codec": "auto",
  "max_clients": 1
}
EOF
# The app checks the configuration every two seconds.
i=0
until [ -S "$bridge/media.sock" ] && [ -S "$bridge/webrtc.sock" ]; do
	i=$((i + 1))
	[ $i -le 20 ] || { echo "the app did not open its RustDesk bridge" >&2; exit 1; }
	sleep 1
done

session() {
	seconds=$1
	shift
	rm -f "$work/pid"
	"$load" --dir "$work" --password-file "$work/password" --pidfile "$work/pid" --seconds "$seconds" "$@" \
		> "$work/load.out" 2> "$work/load.err" &
	l=$!
	sleep 1
	# The load's webrtc.sock in place of the app's, for this daemon only.
	unshare -m sh -c 'mount --bind "$1/webrtc.sock" "$2/webrtc.sock" && exec "$3" --config "$4/config.json"' \
		sh "$work" "$bridge" "$program" "$etc" > "$work/daemon.log" 2>&1 &
	d=$!
	echo $d > "$work/pid"
	sleep 2
	status=0
	if ! kill -0 $d 2> /dev/null; then
		# The daemon ended at once (configuration, bridge): the load would only wait for its registration.
		status=1
		kill -TERM $l 2> /dev/null || true
		wait $l 2> /dev/null || true
	else
		# The load ends by itself (its session length, or 30 s without the daemon's registration).
		wait $l || status=$?
	fi
	l=
	# The counters are written when the daemon exits normally.
	kill -TERM $d 2> /dev/null || true
	wait $d || true
	d=
	if [ $status -ne 0 ]; then
		stop_children
		cat "$work/load.err" "$work/daemon.log" >&2
		echo "session $* failed" >&2
		exit 1
	fi
	sed -n 's/^RESULT //p' "$work/load.out"
}

session 30 --mode relay
session 45 --mode relay --audio --input
session 30 --mode direct --audio --input
session 45 --mode webrtc --audio --input
session 20 --mode webrtc
ls -l /var/tmp/nanokvm-rustdesk-pgo
