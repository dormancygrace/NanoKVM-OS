#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Runs sgdesk on a NanoKVM for at most LIMIT seconds (default 1200), then gives the device back to NanoKVM OS:
#   sgdesk-run.sh [LIMIT]   (from a directory that holds sgdesk, as root; /tmp is noexec, /run works)
# It stops the NanoKVM server, unloads the small core's audio driver and loads the TPU and RGN drivers; on every
# way out (the limit, sgdesk ending, a failure, SIGTERM or SIGINT to this script) it undoes that. Stop it early
# with kill -TERM $(cat desk.pid). Never kill sgdesk with SIGKILL while it runs: overlay regions still attached
# to VPSS when the process dies panic the kernel.
LIM=${1:-1200}
cd "$(dirname "$0")" || exit 1
P= W=
log() { echo "$(date +%T) $*" >> desk.log; }
restore() {
    trap - EXIT INT TERM HUP
    if [ -n "$P" ]; then
        kill -TERM "$P" 2>/dev/null
        wait "$P" 2>/dev/null
        log "sgdesk exit $?"
    fi
    if [ -n "$W" ]; then
        pkill -P "$W" 2>/dev/null
        kill "$W" 2>/dev/null
    fi
    sleep 1
    rmmod cv181x_rgn 2>/dev/null
    rmmod cv181x_tpu 2>/dev/null
    log "TPU and RGN drivers unloaded"
    modprobe nanokvm_c906l
    log "nanokvm_c906l loaded"
    rc-service nanokvm-app start >/dev/null 2>&1
    log "restored"
}
trap restore EXIT
trap 'exit 1' INT TERM HUP
rc-service nanokvm-app stop >/dev/null 2>&1
if pidof NanoKVM-Server >/dev/null; then echo "the NanoKVM server is still running" >&2; exit 1; fi
if lsmod | grep -q nanokvm_c906l; then rmmod nanokvm_c906l || exit 1; fi
modprobe cv181x_tpu && modprobe cv181x_rgn || exit 1
./sgdesk 30 8000 8088 > desk.log 2>&1 &
P=$!
echo "$P" > desk.pid
( sleep "$LIM"; kill -TERM "$P" 2>/dev/null ) &
W=$!
wait "$P"
log "sgdesk exit $?"
P=
