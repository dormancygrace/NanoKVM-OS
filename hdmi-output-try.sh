#!/bin/sh
# hdmi-output-try.sh start|stop
#
# Tries a NanoKVM OS build with a switch for the HDMI output on a NanoKVM Pro that runs NanoKVM OS 6.0.2.
# The build runs from RAM. No installed file is overwritten: bind mounts lie over the server and the web pages
# while it runs, so a restart of the device always brings the installed version back. If you restart the device
# instead of using stop, run stop once afterwards: it removes the saved choice "HDMI output off", which 6.0.2
# ignores and a later version would follow.
#
#   start   checks the device, the version and the archive, then restarts the NanoKVM server with the test build
#   stop    turns the HDMI output on again, brings the installed version back and removes the temporary files
#
# Keep nkos-hdmi-output.tar.gz beside this script and run it as root, best over SSH.

WANT_VERSION=6.0.2
ARCHIVE=nkos-hdmi-output.tar.gz
ARCHIVE_SHA256=353df3fd26a99b1984761b9e86ab2811d73cd6b4c55f01e8a0901e2b3fe9e03b

SERVER=/kvmapp/server/NanoKVM-Server
WEB=/kvmapp/server/web
SERVICE=nanokvm-app
SUPERVISOR=/kvmapp/system/init.d/nanokvm-server-supervisor
LISTENING=/run/nanokvm/listening
HDMI=/proc/lt6911_info
OUTPUT_OFF=/etc/nkos/hdmi_output_disable
NAME=nkos-hdmi-try
DIR=/tmp/$NAME
LOG=/run/$NAME.log
LOCK=/run/$NAME.lock

PATH=/usr/sbin:/usr/bin:/sbin:/bin
export PATH
umask 022

say() { echo "$*"; }
fail() { echo "ERROR: $*"; exit 1; }

# The mounts of this script carry its name as their source.
ours() { awk -v m="$1" -v n="$NAME" '$5 == m { f = 0; for (i = 7; i <= NF; i++) if ($i == "-") f = ($(i + 2) == n) } END { exit !f }' /proc/self/mountinfo; }
server_pid() { set -- $(pidof NanoKVM-Server); echo "$1"; }
file_id() { stat -L -c %d:%i "$1" 2> /dev/null; }
# The running server is the file that now lies at its path.
runs_path_file() { p=$(server_pid); [ -n "$p" ] && [ "$(file_id "/proc/$p/exe")" = "$(file_id "$SERVER")" ]; }

wait_gone() {
	n=0
	while [ -n "$(server_pid)" ]; do
		[ "$n" -lt "$1" ] || return 1
		sleep 1
		n=$((n + 1))
	done
}

stop_server() {
	rc-service "$SERVICE" stop > /dev/null 2>&1
	wait_gone 10 && return 0
	# The service did not do it. Its supervisor would start a killed server again, so that goes first.
	"$SUPERVISOR" stop > /dev/null 2>&1
	wait_gone 10 || kill -9 $(pidof NanoKVM-Server) 2> /dev/null
	"$SUPERVISOR" wait > /dev/null 2>&1
	wait_gone 5
}

start_server() {
	for try in 1 2; do
		rm -f "$LISTENING"
		rc-service "$SERVICE" start > /dev/null 2>&1
		n=0
		while [ "$n" -lt 30 ]; do
			if [ -e "$LISTENING" ] && runs_path_file; then
				p=$(server_pid)
				sleep 3
				[ "$p" = "$(server_pid)" ] && return 0
			fi
			sleep 1
			n=$((n + 1))
		done
		stop_server
	done
	return 1
}

output_on() {
	[ -e "$HDMI/loopout_power" ] || return 0
	[ "$(cat "$HDMI/loopout_power")" != on ] || [ "$(cat "$HDMI/hdmi_power")" != on ] || return 0
	say "Turning the HDMI output on. The computer loses the monitor for some seconds."
	printf on > "$HDMI/power"
	printf on > "$HDMI/loopout_power"
	printf off > "$HDMI/hdmi_power"
	sleep 3
	printf on > "$HDMI/hdmi_power"
	[ "$(cat "$HDMI/loopout_power")" = on ] && [ "$(cat "$HDMI/hdmi_power")" = on ]
}

unmount() {
	n=0
	while ours "$1"; do
		[ "$n" -lt 10 ] || return 1
		umount "$1" 2> /dev/null || sleep 1
		[ "$n" -lt 8 ] || umount -l "$1" 2> /dev/null
		n=$((n + 1))
	done
}

nothing_left() { ! ours "$SERVER" && ! ours "$WEB" && ! ours "$DIR" && [ ! -e "$DIR" ] && [ ! -e "$OUTPUT_OFF" ] && runs_path_file; }

# From any state: the output on, the installed version running, nothing of this script left.
back() {
	bad=0
	restart=0
	if ours "$SERVER" || ours "$WEB" || ! runs_path_file; then restart=1; fi
	[ "$restart" = 0 ] || stop_server || { say "ERROR: the NanoKVM server does not stop."; bad=1; }
	rm -f "$OUTPUT_OFF"
	output_on || { say "ERROR: the HDMI output could not be turned on."; bad=1; }
	for m in "$WEB" "$SERVER" "$DIR"; do
		unmount "$m" || { say "ERROR: cannot remove the mount at $m."; bad=1; }
	done
	if [ -d "$DIR" ] && [ ! -L "$DIR" ]; then rmdir "$DIR" 2> /dev/null || { say "ERROR: $DIR is not empty."; bad=1; }; fi
	[ "$restart" = 0 ] || start_server || { say "ERROR: the installed NanoKVM server does not start."; bad=1; }
	[ "$bad" = 0 ] || say "Restart the device: that always brings the installed version back."
	return "$bad"
}

check_device() {
	[ "$(id -u)" = 0 ] || fail "run this script as root."
	tr '\0' '\n' < /proc/device-tree/compatible 2> /dev/null | grep -qx 'axera,ax630c' && [ -e "$HDMI/loopout_power" ] ||
		fail "this is not a NanoKVM Pro with an AX630C. Nothing was changed."
}

check_version() {
	version=$(cat /kvmapp/version 2> /dev/null)
	release=$(sed -n 's/^VERSION="v\{0,1\}\(.*\)"$/\1/p' /etc/nanokvm-release 2> /dev/null)
	[ "$version" = "$WANT_VERSION" ] && [ "$release" = "$WANT_VERSION" ] && return 0
	[ "$NKOS_TRY_ANY_VERSION" != 1 ] || { say "Version check skipped: this device runs ${version:-an unknown version}."; return 0; }
	fail "this build is for NanoKVM OS $WANT_VERSION, this device runs ${version:-an unknown version}. Nothing was changed."
}

do_start() {
	check_version
	if ours "$SERVER" && ours "$WEB" && runs_path_file; then
		say "The test build is already running."
		return 0
	fi
	[ -f "$HERE/$ARCHIVE" ] || fail "$ARCHIVE is not beside this script. Nothing was changed."
	set -- $(sha256sum "$HERE/$ARCHIVE")
	[ "$1" = "$ARCHIVE_SHA256" ] || fail "$ARCHIVE is damaged: its sha256 is $1, expected $ARCHIVE_SHA256. Nothing was changed."
	if ours "$SERVER" || ours "$WEB" || ours "$DIR"; then
		say "Cleaning up after an unfinished start."
		back || return 1
	fi
	[ "$(awk '/^MemAvailable:/ { print int($2 / 1024) }' /proc/meminfo)" -ge 200 ] || fail "less than 200 MB of memory is free. Nothing was changed."
	# A directory left by a start that ended before its mount is empty.
	[ ! -L "$DIR" ] && { [ ! -e "$DIR" ] || rmdir "$DIR" 2> /dev/null; } && mkdir -m 700 "$DIR" || fail "$DIR is in use by something else. Nothing was changed."
	# Its own mount: /tmp is small and runs no programs.
	mount -t tmpfs -o size=96m,mode=755,nosuid,nodev "$NAME" "$DIR" || { rmdir "$DIR"; fail "cannot mount a RAM disk. Nothing was changed."; }
	say "Unpacking to RAM."
	if ! tar -xzf "$HERE/$ARCHIVE" -C "$DIR" || [ ! -x "$DIR/NanoKVM-Server" ] || [ ! -s "$DIR/web/index.html" ]; then
		back
		fail "cannot unpack $ARCHIVE. The installed version stays."
	fi
	say "Restarting the NanoKVM server with the test build. The web page is away for some seconds."
	if stop_server && mount --bind "$DIR/NanoKVM-Server" "$SERVER" && mount --bind "$DIR/web" "$WEB" && start_server; then
		say "The test build runs. Reload the page and open Settings > Video > HDMI output."
		say "Do not install updates meanwhile. To end the test, also after a restart of the device: sh $HERE/${0##*/} stop"
		return 0
	fi
	say "ERROR: the test build does not start. Bringing the installed version back."
	back
	return 1
}

do_stop() {
	if nothing_left; then
		say "The installed version runs and the test build is not there. Nothing to do."
		return 0
	fi
	say "Bringing the installed version back. The web page is away for some seconds."
	back || return 1
	say "Done: the installed version runs, the HDMI output is on and the temporary files are removed."
}

lock() {
	n=0
	until mkdir "$LOCK" 2> /dev/null; do
		holder=$(cat "$LOCK/pid" 2> /dev/null)
		if [ -n "$holder" ] && grep -q "$NAME-worker" "/proc/$holder/cmdline" 2> /dev/null; then
			fail "another start or stop is still running. Try again in a minute."
		fi
		[ "$n" -lt 2 ] || rm -rf "$LOCK"
		[ "$n" -lt 5 ] || fail "cannot create $LOCK."
		n=$((n + 1))
		sleep 1
	done
	echo $$ > "$LOCK/pid"
	trap 'rm -rf "$LOCK"' EXIT
}

case $1 in
start | stop)
	check_device
	case $0 in */*) HERE=$(cd "${0%/*}" && pwd) ;; *) HERE=$(pwd) ;; esac
	out=$LOG.$$
	# The work goes on in its own session: a terminal in the web page ends with the server.
	: > "$out" || exit 1
	setsid sh "$HERE/${0##*/}" "$1-worker" "$NAME-worker" "$HERE" > "$out" 2>&1 < /dev/null &
	worker=$!
	trap '' INT HUP PIPE
	shown=0
	while :; do
		alive=0
		[ ! -d "/proc/$worker" ] || grep -q '^State:[[:space:]]*Z' "/proc/$worker/status" 2> /dev/null || alive=1
		lines=$(wc -l < "$out")
		[ "$lines" -le "$shown" ] || sed -n "$((shown + 1)),${lines}p" "$out"
		shown=$lines
		[ "$alive" = 1 ] || break
		sleep 1
	done
	wait "$worker"
	code=$?
	rm -f "$out"
	# What killed runs left.
	for f in "$LOG".*; do [ -d "/proc/${f##*.}" ] || rm -f "$f"; done
	exit "$code"
	;;
start-worker | stop-worker)
	[ "$2" = "$NAME-worker" ] || exit 1
	HERE=$3
	lock
	"do_${1%-worker}"
	;;
*)
	echo "Usage: sh $0 start|stop"
	exit 2
	;;
esac
