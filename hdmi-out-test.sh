#!/bin/sh
# NanoKVM Pro: what happens to the monitor on HDMI OUT, and to the modes the
# source offers, when the HDMI output is switched off.
#
# Run as root on the NanoKVM Pro:  sh hdmi-out-test.sh
# It installs nothing and writes no settings, firmware or EDID. It switches the
# output and the power of the HDMI splitter, and puts both back at the end, on
# Ctrl+C and when the terminal closes. The report has no addresses or names.

P=/proc/lt6911_info
LOG=

get() { cat "$P/$1" 2>/dev/null | tr -d '\n'; }
say() { printf '%s\n' "$*"; }
log() { printf '%s\n' "$*" >> "$LOG"; }
both() { say "$*"; log "$*"; }
# LAST: each step logs its first state, changed or not.
step() { both ""; both "== $*"; LAST=; }

[ "$(id -u)" = 0 ] || { say "Run this as root."; exit 1; }
for f in loopout_power hdmi_power power hdmi_tx_status hdmi_rx_status width height fps; do
	[ -e "$P/$f" ] || { say "$P/$f is missing: this is not a NanoKVM Pro, or its HDMI driver is not loaded."; exit 1; }
done
[ -t 0 ] || { say "Run it in a terminal: it asks questions."; exit 1; }

LAST=
# One line whenever something changes.
state() {
	now="input=$(get width)x$(get height)@$(get fps) status=$(get status) in=$(get hdmi_rx_status) out=$(get hdmi_tx_status) output=$(get loopout_power) splitter=$(get hdmi_power) receiver=$(get power)"
	[ "$now" = "$LAST" ] && return
	LAST=$now
	log "$(cut -d' ' -f1 /proc/uptime) $now"
}
watch_state() {
	n=0
	while [ "$n" -lt "$1" ]; do state; sleep 1; n=$((n + 1)); done
}
ask() {
	printf '%s ' "$1"
	read -r answer || exit 1
	log "Q: $1"
	log "A: $answer"
}
questions() {
	ask "Monitor on HDMI OUT: does it show the picture, or is it black / no signal?"
	ask "Source: which resolutions and rates does it offer now? (the highest ones are enough)"
}
# The splitter must not be powered up while the receiver is off: the source would see no monitor.
need_receiver() {
	[ "$(get power)" = on ] && return
	say "The HDMI receiver is asleep. Open the NanoKVM page with the picture in its own browser window and keep it visible."
	n=0
	while [ "$(get power)" != on ]; do
		[ "$n" -lt 120 ] || { both "The receiver stayed off."; exit 1; }
		sleep 1; n=$((n + 1))
	done
	sleep 5
}
restart_splitter() {
	tries=0
	while :; do
		need_receiver
		echo off > "$P/hdmi_power"
		sleep 3
		# The server may have put the receiver to sleep meanwhile.
		need_receiver
		echo on > "$P/hdmi_power"
		sleep 1
		[ "$(get power)" = on ] && return
		tries=$((tries + 1))
		[ "$tries" -lt 3 ] || { both "The receiver keeps going to sleep."; exit 1; }
	done
}

OUTPUT=$(get loopout_power)
[ "$OUTPUT" = on ] || { say "HDMI OUT is switched off already ('$OUTPUT'). Switch it on first: echo on > $P/loopout_power"; exit 1; }
[ "$(get hdmi_power)" = on ] || { say "The HDMI splitter is off. Turn HDMI on first."; exit 1; }

FINISHED=
restore() {
	trap '' HUP INT QUIT TERM PIPE
	trap - EXIT
	echo on > "$P/loopout_power"
	echo on > "$P/hdmi_power"
	log "restored: output=$(get loopout_power) splitter=$(get hdmi_power)"
	if [ "$(get loopout_power)" != on ] || [ "$(get hdmi_power)" != on ]; then
		say "The output could not be switched back on. Restart the NanoKVM: it starts with the output on."
	elif [ -z "$FINISHED" ]; then
		say ""
		say "Stopped. The output is on again. If a picture is missing, reconnect HDMI IN or restart the NanoKVM."
	fi
}
LOG=$(mktemp /tmp/hdmi-out-test.XXXXXX) || exit 1
trap restore EXIT
trap 'exit 1' HUP INT QUIT TERM PIPE

log "hdmi-out-test 1"
log "system: $(head -n 1 /kvmapp/version 2>/dev/null) $(. /etc/os-release 2>/dev/null; echo "$PRETTY_NAME"), kernel $(uname -r)"
log "receiver: $(get chip_id), board: $(get version | grep -oiE 'desk|atx' | head -n 1)"
log "own EDID: $(od -An -v -tu1 -N72 "$P/edid_snapshot" 2>/dev/null | awk '
	{ for (i = 1; i <= NF; i++) b[n++] = $i }
	END {
		if (n < 72) { print "unknown"; exit }
		w = b[56] + int(b[58] / 16) * 256; h = b[59] + int(b[61] / 16) * 256
		ht = w + b[57] + b[58] % 16 * 256; vt = h + b[60] + b[61] % 16 * 256
		printf "%dx%d at %.2f Hz", w, h, (b[54] + b[55] * 256) * 10000 / (ht * vt)
	}')"

say "This takes about five minutes. The source sees its monitor disconnect a few times."
say "Connect the source to HDMI IN and a monitor or TV to HDMI OUT, both on."
say "Open the NanoKVM page with the picture in its own browser window and keep it visible: a hidden tab does not count."
ask "Ready? Press Enter."
need_receiver
if [ "$(get hdmi_tx_status)" != access ]; then
	both "No cable is detected on HDMI OUT."
	ask "Continue anyway? (y/n)"
	case $answer in y | Y) ;; *) exit 1 ;; esac
fi
ask "What is the source, and what is the monitor or TV (model)?"

step "0. Before the test"
state
questions

step "1. The output is switched off"
echo off > "$P/loopout_power" || { both "The driver refused."; exit 1; }
say "Waiting 15 seconds..."
watch_state 15
questions

step "2. The splitter restarts with the output off"
restart_splitter
say "Waiting 20 seconds..."
watch_state 20
questions

step "3. HDMI IN is reconnected with the output off"
ask "Unplug the cable from HDMI IN, wait 10 seconds, then press Enter."
state
ask "Plug it in again, then press Enter."
say "Waiting 20 seconds..."
watch_state 20
questions

step "4. Everything is put back"
echo on > "$P/loopout_power"
restart_splitter
say "Waiting 20 seconds..."
watch_state 20
ask "Is the picture back on the monitor and on the page? (y/n)"
FINISHED=1
restore

say ""
say "Done. If a picture is missing, reconnect HDMI IN or restart the NanoKVM."
say "Please copy the report below into the issue (it is also in $LOG)."
say ""
cat "$LOG"
