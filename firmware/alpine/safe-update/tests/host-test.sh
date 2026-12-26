#!/bin/sh
# Host tests for nkos-safe-update (no device, no root). Run: sh tests/host-test.sh
# The tool is sourced with NKOS_SU_LIB=1. mount, reboot, rc-service, pgrep and setsid are stubs;
# the state, run and module directories are temporary. The guard is driven one step at a time with
# an explicit uptime, so nothing depends on timing.
# shellcheck disable=SC2016,SC2034,SC2015 # checks are eval'd strings that read these variables
set -u
HERE=$(cd "$(dirname "$0")/.." && pwd)
T=$(mktemp -d) || exit 1
trap 'rm -rf "${T:?}"' EXIT
mkdir -p "$T/bin" "$T/libexec"
for c in rc-service pgrep pkill logger; do printf '#!/bin/sh\nexit 1\n' > "$T/bin/$c"; done
printf '#!/bin/sh\necho 1.0-old\n' > "$T/bin/uname"
setsid_exits() { printf '#!/bin/sh\nexit 1\n' > "$T/bin/setsid"; }
setsid_arms() { printf '#!/bin/sh\necho armed > "%s/w/run/guard.state"; exec sleep 2\n' "$T" > "$T/bin/setsid"; }
setsid_exits
# Everything a test changes is in $T/w, made afresh by reset.
W=$T/w
# mount: note which state is on the root at the commit, then (unless told otherwise) set or clear
# the checkpoint flag the way a successful remount does
cat > "$T/bin/mount" <<EOF
#!/bin/sh
echo "\$*" >> "$W/mount.calls"
case "\$*" in
	*checkpoint=enable*)
		[ ! -e "$W/state/applied" ] || touch "$W/applied-before-commit"
		[ ! -e "$W/activate.calls" ] || touch "$W/activated-before-commit"
		[ -e "$W/mount.keeps-disabled" ] || rm -f "$W/cp.disabled" ;;
	*checkpoint=disable*)
		[ ! -e "$W/state/pending" ] || touch "$W/pending-before-disable"
		[ ! -e "$W/mount.fails" ] || exit 1
		touch "$W/cp.disabled" ;;
esac
EOF
for part in kernel bootloader; do
	printf '#!/bin/sh\necho %s$1 >> "%s/activate.calls"\n[ ! -e "%s/activate.%s$1.fails" ]\n' "$part" "$W" "$W" "$part" > "$T/libexec/activate-$part"
done
printf '#!/bin/sh\n[ -e "%s/server.up" ]\n' "$W" > "$T/libexec/server-up"
printf '#!/bin/sh\necho default\n' > "$T/bin/ip"
chmod 755 "$T/bin"/* "$T/libexec"/*
export NKOS_SU_PATH="$T/bin" NKOS_SU_LIB=1 NKOS_SU_STATE="$W/state" NKOS_SU_RUN="$W/run" \
	NKOS_SU_LOCK="$W/os-update/lock" NKOS_SU_WDT="$W/wdt" NKOS_SU_DEFER="$W/defer/flag" NKOS_SU_LIBEXEC="$T/libexec" \
	NKOS_SU_PAYLOAD="$W/payload" NKOS_SU_MODULES="$W/modules" NKOS_SU_APKDB="$W/apkdb" NKOS_SU_BOOT="$W/boot" NKOS_SU_BOOTLOADER="$W/fip.bin" NKOS_SU_KERNEL_MAX=10 NKOS_SU_TOOL="$T/bin/uname"
# shellcheck source=/dev/null
. "$HERE/nkos-safe-update"
NOW=1000
# up(): $NOW, or, when $W/clock lists values, the next one on each call (time moving between steps)
up() {
	if [ -s "$W/clock" ]; then head -1 "$W/clock"; [ "$(wc -l < "$W/clock")" -gt 1 ] && sed -i 1d "$W/clock"; else echo "$NOW"; fi
}
cp_disabled() { [ -e "$W/cp.disabled" ]; }
boot_id() { echo test-boot; }
preflight() { :; }
feed() { echo fed >> "$W/feed.calls"; }
do_reboot() { echo reboot >> "$W/reboot.calls"; }
disarm() { echo disarm >> "$W/disarm.calls"; }
sync() { :; }

fails=0
check() { if eval "$2"; then echo "ok   $1"; else echo "FAIL $1"; fails=$((fails + 1)); fi; }
calls() { if [ -e "$W/$1.calls" ]; then wc -l < "$W/$1.calls" | tr -d ' '; else echo 0; fi; }
reset() {
	rm -rf "${T:?}/w"
	mkdir -p "$W/run" "$W/state" "$W/defer" "$W/modules" "$W/payload" "$W/os-update/offline" "$W/boot"
	echo 1.0-old > "$W/payload/kernel.release"
	NOW=1000 rebooting="" TOOL=$T/bin/uname
}
trial() { touch "$W/cp.disabled" "$W/defer/flag"; printf 'id=%s\nboot=test-boot\n' "$1" > "$W/state/pending"; echo 2000 > "$W/run/deadline"; echo disarmed > "$W/run/guard.state"; }
applied() { trial "$1"; echo "id=$1" > "$W/state/applied"; }

# --- decisions: published complete, first wins, only the winner may change it ----------------------
reset
check "a decision is published with its time" 'decide confirm 950 && [ "$(decision)" = confirm ] && [ "$(decision 2)" = 950 ]'
check "a second decision loses" '! decide rollback && [ "$(decision)" = confirm ]'
check "the winner can hand over to rollback" 'redecide rollback && [ "$(decision)" = rollback ]'
reset; echo "confi" > "$W/run/decision.4242"         # an interrupted claim: a private file only
check "an interrupted claim is not a decision" '[ -z "$(decision)" ] && decide rollback && [ "$(decision)" = rollback ]'

# --- guard_step: one round at a given uptime --------------------------------------------------------
reset; trial g1
guard_step 1500; r=$?
check "before the deadline: feed" '[ "$r" = 0 ] && [ "$(calls feed)" = 1 ] && [ "$(calls reboot)" = 0 ]'
guard_step 2000
check "at the deadline: rollback is decided and the board reboots once" '[ "$(decision)" = rollback ] && [ "$(calls reboot)" = 1 ]'
guard_step 2010
check "while rebooting: no second reboot, still fed" '[ "$(calls reboot)" = 1 ] && [ "$(calls feed)" = 3 ]'
n=$(calls feed); guard_step $((2000 + GRACE))
check "a shutdown that hangs past GRACE: feeding stops" '[ "$(calls feed)" = "$n" ]'
reset; trial g2; decide confirm 1990
guard_step 2005
check "deadline passed after a won confirm: no rollback, feed for the confirm" '[ "$(calls reboot)" = 0 ] && [ "$(decision)" = confirm ] && [ "$(calls feed)" = 1 ]'
n=$(calls feed); guard_step $((1990 + CONFIRM_MAX))
check "a confirm that stalls past CONFIRM_MAX: feeding stops, no reboot" '[ "$(calls feed)" = "$n" ] && [ "$(cat "$W/run/guard.state")" = stalled ] && [ "$(calls reboot)" = 0 ]'
touch "$W/run/confirmed"; guard_step $((1990 + CONFIRM_MAX + 5)); r=$?
check "a finished confirm: disarm and stop" '[ "$r" = 1 ] && [ "$(calls disarm)" = 1 ] && [ "$(cat "$W/run/guard.state")" = disarmed ]'
reset; trial g3; rm "$W/cp.disabled"                  # committed behind our back
guard_step 1500; r=$?
check "checkpointing re-enabled by someone else: warning, disarm, stop" '[ "$r" = 1 ] && [ "$(calls disarm)" = 1 ] && grep -q WARNING "$W/state/history" && [ ! -e "$W/defer/flag" ]'

# --- guard_setup: the states it publishes on success never include failed ----------------------------
reset; : > "$W/wdt"
( put() { echo "$2" >> "$W/states"; printf '%s\n' "$2" > "$RUN/$1"; }; guard_setup ) > /dev/null 2>&1
check "a successful setup never publishes failed" '! grep -q failed "$W/states" && [ "$(tail -1 "$W/states")" = armed ]'

# --- begin ----------------------------------------------------------------------------------------------
reset; ( cmd_begin ) > /dev/null 2>&1; r=$?
check "begin without the update lock is refused" '[ "$r" != 0 ] && [ "$(calls mount)" = 0 ]'
reset; touch "$W/mount.fails"
( cmd_begin ) 9>> "$W/os-update/lock" > /dev/null 2>&1; r=$?
check "a root that cannot stop checkpointing: refused, nothing pending" '[ "$r" != 0 ] && [ ! -e "$W/state/pending" ] && [ ! -e "$W/defer/flag" ]'
reset
( cmd_begin ) 9>> "$W/os-update/lock" > /dev/null 2>&1; r=$?
check "a guard that does not arm: refused, checkpointing back on, nothing pending" '[ "$r" != 0 ] && ! cp_disabled && [ ! -e "$W/state/pending" ] && [ ! -e "$W/defer/flag" ]'
check "the pending record is on the root before checkpointing stops" '[ -e "$W/pending-before-disable" ]'
reset; mkdir -p "$W/modules/1.0-old"; echo mod > "$W/modules/1.0-old/a.ko"; echo old > "$W/state/last"; touch "$W/defer/kernel-activation-deferred"
setsid_arms; ( cmd_begin -t 90 ) 9>> "$W/os-update/lock" > /dev/null 2>&1; r=$?; setsid_exits
check "begin: checkpointing off, /boot deferred, modules linked aside" '[ "$r" = 0 ] && cp_disabled && [ -e "$W/defer/flag" ] && [ -e "$W/modules/$KEPT/1.0-old/a.ko" ]'
check "begin clears what an earlier update left" '[ ! -e "$W/state/last" ] && [ ! -e "$W/defer/kernel-activation-deferred" ]'
check "the transaction has its own deadline" '[ "$(cat "$W/run/deadline")" = $((NOW + APPLY_MAX)) ]'
( cmd_applied ) > /dev/null 2>&1
check "applied starts the confirm window" '[ "$(cat "$W/run/deadline")" = $((NOW + 90)) ] && [ -e "$W/state/applied" ]'

# --- modules of the running kernel ----------------------------------------------------------------------
new_kernel() { rm -rf "${T:?}/w/modules/1.0-old"; mkdir -p "$W/modules/2.0-new"; echo 2.0-new > "$W/payload/kernel.release"; }
reset; trial m1; mkdir -p "$W/modules/1.0-old" "$W/modules/0.9-older" "$W/modules/local"; echo mod > "$W/modules/1.0-old/a.ko"; touch "$W/modules/0.9-older/$KEPT"
keep_modules; new_kernel; restore_modules
check "a new kernel: the running one's modules come back, marked" '[ "$(cat "$W/modules/1.0-old/a.ko")" = mod ] && [ -e "$W/modules/1.0-old/$KEPT" ] && [ -d "$W/modules/2.0-new" ]'
check "the kernel kept before goes, other directories stay" '[ ! -e "$W/modules/0.9-older" ] && [ -d "$W/modules/local" ] && [ ! -e "$W/modules/$KEPT" ]'
restore_modules
check "a second restore changes nothing" '[ -e "$W/modules/1.0-old/a.ko" ] && [ -d "$W/modules/2.0-new" ]'
reset; trial m2; mkdir -p "$W/modules/1.0-old" "$W/modules/0.9-older"; echo 1.0-old > "$W/payload/kernel.release"; touch "$W/modules/0.9-older/$KEPT"
keep_modules; echo rebuilt > "$W/modules/1.0-old/b.ko"; restore_modules
check "the same kernel: the packaged modules stay, and so does boot.prev's kernel" '[ -e "$W/modules/1.0-old/b.ko" ] && [ ! -e "$W/modules/1.0-old/$KEPT" ] && [ -d "$W/modules/0.9-older" ]'
reset; trial m3; mkdir -p "$W/modules/1.0-old" "$W/modules/2.0-new"; touch "$W/modules/2.0-new/$KEPT" "$W/modules/1.0-old/a.ko"
keep_modules; new_kernel; restore_modules
check "back to the kernel kept before: its directory is the package's again" '[ -d "$W/modules/2.0-new" ] && [ ! -e "$W/modules/2.0-new/$KEPT" ] && [ -e "$W/modules/1.0-old/$KEPT" ]'

reset; mkdir -p "$W/modules/1.0-old" "$W/modules/$KEPT/1.0-old"; touch "$W/modules/1.0-old/a.ko"; cp() { return 1; }
check "modules that cannot be kept: reported, the copy before stays" '! keep_modules && [ -d "$W/modules/$KEPT/1.0-old" ] && [ ! -e "$W/modules/$KEPT.new" ]'; unset -f cp

# --- applied ----------------------------------------------------------------------------------------------
reset; trial a1; touch "$W/defer/kernel-activation-deferred" "$W/defer/bootloader-activation-deferred"
( cmd_applied ) > /dev/null 2>&1
check "applied lists the boot files left out" '[ "$(cat "$W/state/activate")" = " bootloader kernel" ]'
( cmd_applied ) > /dev/null 2>&1; r=$?
check "applied twice is refused: the window does not move" '[ "$r" != 0 ]'
reset; trial a2; TOOL=$T/none
( cmd_applied ) > /dev/null 2>&1; r=$?
check "a version without this tool is kept at once" '[ "$r" = 0 ] && ! cp_disabled && grep -q result=kept "$W/state/last"'
reset; trial a3; ( cmd_failed ) > /dev/null 2>&1
check "a failed transaction rolls back" '[ "$(decision)" = rollback ]'

# --- confirm ------------------------------------------------------------------------------------------------
reset; trial c0; ( cmd_confirm ) > /dev/null 2>&1; r=$?
check "confirm while the update is applying is refused" '[ "$r" != 0 ] && [ -z "$(decision)" ]'
reset; applied c1; echo 99 > "$W/run/deadline"; NOW=100
( cmd_confirm ) > /dev/null 2>&1; r=$?
check "confirm after the deadline (before the guard notices) is refused" '[ "$r" != 0 ] && [ -z "$(decision)" ] && [ "$(calls mount)" = 0 ]'
reset; applied c2; decide rollback 1500
( cmd_confirm ) > /dev/null 2>&1; r=$?
check "confirm after a rollback decision is refused" '[ "$r" != 0 ] && [ "$(decision)" = rollback ] && [ "$(calls mount)" = 0 ]'
reset; applied c3; echo 100 > "$W/run/deadline"; printf '99\n100\n' > "$W/clock"   # the deadline passes while claiming
( cmd_confirm ) > /dev/null 2>&1; r=$?
check "a deadline that passes while the claim is published: no commit, handed to rollback" '[ "$r" != 0 ] && [ "$(decision)" = rollback ] && [ "$(calls mount)" = 0 ]'
reset; applied c4; echo " kernel" > "$W/state/activate"; touch "$W/mount.keeps-disabled"
( cmd_confirm ) > /dev/null 2>&1; r=$?
check "a remount that leaves checkpointing disabled hands over to rollback, /boot untouched" '[ "$r" != 0 ] && [ "$(decision)" = rollback ] && [ "$(calls activate)" = 0 ]'
reset; applied c5; echo " bootloader kernel" > "$W/state/activate"
( cmd_confirm ) > /dev/null 2>&1; r=$?
check "confirm commits, then installs the boot files" '[ "$r" = 0 ] && [ -e "$W/applied-before-commit" ] && [ ! -e "$W/activated-before-commit" ] && [ "$(tr "\n" " " < "$W/activate.calls")" = "bootloader kernel " ]'
check "confirm leaves no trial behind" '[ ! -e "$W/state/pending" ] && [ ! -e "$W/state/applied" ] && [ ! -e "$W/state/activate" ] && [ ! -e "$W/defer/flag" ] && [ -e "$W/run/confirmed" ]'
reset; applied c6; echo " bootloader kernel" > "$W/state/activate"; touch "$W/activate.kernel.fails"
( cmd_confirm ) > /dev/null 2>&1; r=$?
check "a boot file that cannot be installed: kept, reported, listed for the next boot" '[ "$r" != 0 ] && [ -e "$W/run/confirmed" ] && [ "$(cat "$W/state/activate")" = " kernel" ] && grep -q ERROR "$W/state/history"'
rm "$W/activate.kernel.fails"; ( cmd_boot ) > /dev/null 2>&1; r=$?
check "the next boot installs it" '[ "$r" = 0 ] && [ ! -e "$W/state/activate" ]'

# --- boot ---------------------------------------------------------------------------------------------------
reset; applied b1; ( cmd_boot ) > /dev/null 2>&1
check "a service restart during this boot's trial leaves it alone" '[ -e "$W/state/pending" ] && [ -e "$W/state/applied" ] && [ ! -e "$W/state/history" ]'
reset; printf 'id=b2\nboot=earlier-boot\n' > "$W/state/pending"
( cmd_boot ) > /dev/null 2>&1
check "a trial from an earlier boot is recorded as rolled back" '[ ! -e "$W/state/pending" ] && grep -q "rolled back b2" "$W/state/history" && grep -q result=undone "$W/state/last" && [ ! -e "$W/os-update/offline" ]'
reset; printf 'id=b3\nboot=earlier-boot\n' > "$W/state/pending"
( flock -n 8; cmd_boot ) 8>> "$W/os-update/lock" > /dev/null 2>&1
check "an upload that already runs keeps its files" '[ ! -e "$W/state/pending" ] && [ -d "$W/os-update/offline" ]'
reset; printf 'id=b4\nboot=earlier-boot\n' > "$W/state/pending"; echo id=b4 > "$W/state/applied"; echo " kernel" > "$W/state/activate"
( cmd_boot ) > /dev/null 2>&1
check "a reset between the commit and the boot files: kept, and they are installed" 'grep -q result=kept "$W/state/last" && [ "$(calls activate)" = 1 ] && [ ! -e "$W/state/activate" ]'

# --- a new kernel: tried by one boot, then installed or given up -------------------------------------------
# $1: the boot that armed the attempt, if any. 1.0-old runs.
kernel() {
	reset; echo fip > "$W/fip.bin"; echo fip > "$W/boot/fip.bin"; echo 2.0-new > "$W/payload/kernel.release"
	echo " kernel" > "$W/state/activate"
	[ -z "${1:-}" ] || printf 'boot=%s\nroute=1\narmed=1\n' "$1" > "$W/state/kernel-tried"
}
ran() { [ "$(cat "$W/activate.calls" 2> /dev/null)" = "$1" ]; }
kernel; ( activate ) > /dev/null 2>&1; r=$?
check "a new kernel is armed for one boot, not installed" '[ "$r" = 0 ] && ran kernelonce && [ "$(get boot "$W/state/kernel-tried")" = test-boot ] && [ "$(cat "$W/state/activate")" = " kernel" ]'
( cmd_boot ) > /dev/null 2>&1
check "a service restart before that boot changes nothing" 'ran kernelonce && [ ! -e "$W/state/kernel-failed" ]'
kernel earlier-boot; ( cmd_boot ) > /dev/null 2>&1
check "the previous kernel runs after the attempt: given up, not tried again" '[ "$(calls activate)" = 0 ] && [ "$(cat "$W/state/kernel-failed")" = 2.0-new ] && [ ! -e "$W/state/activate" ] && [ ! -e "$W/state/kernel-tried" ]'
kernel earlier-boot; echo result=started >> "$W/state/kernel-tried"; ( cmd_boot ) > /dev/null 2>&1
check "an attempt cut short while the kernel was being checked: one more" 'ran kernelonce && [ "$(get again "$W/state/kernel-tried")" = 1 ]'
kernel earlier-boot; printf 'again=1\nresult=started\n' >> "$W/state/kernel-tried"; ( cmd_boot ) > /dev/null 2>&1
check "cut short twice: given up" '[ "$(calls activate)" = 0 ] && [ -e "$W/state/kernel-failed" ]'
waits() { ! grep -qx kernel "$W/activate.calls" 2> /dev/null && [ ! -e "$W/state/kernel-failed" ] && [ "$(cat "$W/state/activate")" = " kernel" ]; }
kernel earlier-boot; touch "$W/boot/boot.arm"; ( cmd_boot ) > /dev/null 2>&1; r=$?
check "a request the bootloader left: reported, the next boot tries it" '[ "$r" != 0 ] && waits && [ "$(calls activate)" = 0 ] && [ -e "$W/state/activate-failed" ]'
kernel; touch "$W/activate.kernelonce.fails"; ( activate ) > /dev/null 2>&1; r=$?
check "the attempt cannot be written: reported, not installed" '[ "$r" != 0 ] && waits && [ "$(cat "$W/state/activate-failed")" = " kernel" ]'
rm "$W/activate.kernelonce.fails" "$W/activate.calls"; boot_id() { echo next-boot; }; ( cmd_boot ) > /dev/null 2>&1; r=$?
check "the next boot prepares it again" '[ "$r" = 0 ] && ran kernelonce && waits && [ "$(get again "$W/state/kernel-tried")" = 0 ]'
boot_id() { echo test-boot; }
kernel; mkdir "$W/state/kernel-tried.new"; ( activate ) > /dev/null 2>&1; r=$?
check "no record, no attempt" '[ "$r" != 0 ] && waits && [ "$(calls activate)" = 0 ]'
kernel; echo 1.0-old > "$W/payload/kernel.release"; touch "$W/boot/boot.once"; ( cmd_boot ) > /dev/null 2>&1
check "the new kernel runs without a record: checked first" 'waits && [ "$(calls activate)" = 0 ]'
kernel; rm "$W/fip.bin" "$W/boot/fip.bin"; touch "$W/payload/boot.once"; ( activate ) > /dev/null 2>&1; r=$?
check "a chip whose every bootloader knows boot.once needs none to compare" '[ "$r" = 0 ] && ran kernelonce'
rm "$W/payload/boot.once"
kernel; rm "$W/boot/fip.bin"; ( activate ) > /dev/null 2>&1; r=$?
check "the bootloader on the card cannot be read: nothing written" '[ "$r" != 0 ] && waits && [ "$(calls activate)" = 0 ]'
kernel; echo other > "$W/boot/fip.bin"; ( activate ) > /dev/null 2>&1
check "another bootloader on the card: installed as before" 'ran kernel && [ ! -e "$W/state/kernel-tried" ]'
keep_ko() { mkdir -p "$W/modules/$1"; : > "$W/modules/$1/a.ko"; }
kernel; keep_ko 2.0-new; keep_ko "$KEPT/1.0-old"
( uname() { echo 2.0-new; }; mv() { return 1; }; ! keep_modules && [ -e "$W/modules/$KEPT/1.0-old/a.ko" ] && unset -f mv && keep_modules &&
	 [ -e "$W/modules/1.0-old/a.ko" ] && [ -e "$W/modules/$KEPT/2.0-new/a.ko" ] ) > /dev/null 2>&1; kept=$?
check "the only copy of another kernel's modules is put back before it is replaced" '[ "$kept" = 0 ]'
depmod() { : > "$W/modules/$1/modules.dep"; }
both() { [ -e "$W/modules/1.0-old/a.ko" ] && [ -e "$W/modules/1.0-old/b.ko" ]; }
part() { kernel; keep_ko 1.0-old; echo > "$W/modules/1.0-old/b.ko"; keep_modules; rm "$W/modules/1.0-old/b.ko"; }
part; ( cmd_kernel ) > /dev/null 2>&1
check "one module of the previous kernel left: the others come back" 'both'
part; echo 1.0-old > "$W/payload/kernel.release"; printf 'P:nanokvm-kmod\nF:lib/modules/1.0-old\nR:a.ko\nR:b.ko\n' > "$W/apkdb"
( cp() { return 1; }; ! keep_modules && [ -e "$W/modules/$KEPT/1.0-old/b.ko" ] ) > /dev/null 2>&1; r=$?; keep_modules
check "an interrupted update: the copy stays until every module is back" '[ "$r" = 0 ] && both'
sed -i '$d' "$W/apkdb"; rm "$W/modules/1.0-old/b.ko"; keep_modules
check "a rebuilt package without a module: it does not come back" '! both && [ ! -e "$W/modules/$KEPT/1.0-old/b.ko" ]'
kernel; rm "$W/state/activate"; echo 1.0-old > "$W/state/kernel-failed"; keep_ko "$KEPT-1.0-old"
( cmd_kernel ) > /dev/null 2>&1; r=$?
check "installed without a trial: the bootloader first, the kernel is tried all the same, modules back" '[ "$r" = 0 ] && [ "$(tr "\n" " " < "$W/activate.calls")" = "bootloader kernelonce " ] && waits && [ -e "$W/modules/1.0-old/a.ko" ]'
kernel; ( sync() { [ -e "$W/activate.calls" ] || : > "$W/synced"; }; cmd_kernel ) > /dev/null 2>&1
check "the update is on the card before /boot changes" '[ -e "$W/synced" ] && waits'
kernel; echo old > "$W/boot/fip.bin"; touch "$W/activate.bootloader.fails"; keep_ko "$KEPT/1.0-old"; ( cmd_kernel ) > /dev/null 2>&1; r=$?
check "a bootloader that cannot be installed: the kernel waits for it" '[ "$r" != 0 ] && ran bootloader && [ "$(cat "$W/state/activate")" = " bootloader kernel" ]'
kernel; ( cmd_kernel ) > /dev/null 2>&1; r=$?
check "the running kernel's modules are gone: tried, but not reported as a success" '[ "$r" != 0 ] && [ "$(tail -1 "$W/activate.calls")" = kernelonce ]'
kernel; trial k1; ( cmd_kernel ) > /dev/null 2>&1
check "installed on trial: left to the activator" 'ran kernel && [ ! -e "$W/state/kernel-tried" ]'
sleep() { NOW=$((NOW + ${1%.*})); }
kernel earlier-boot; echo 1.0-old > "$W/payload/kernel.release"; touch "$W/server.up"
( check_kernel ) 9>> "$W/os-update/lock" > /dev/null 2>&1; r=$?
check "the new kernel runs and the server is up: installed" '[ "$r" = 0 ] && ran kernel && [ ! -e "$W/state/activate" ] && [ "$(calls reboot)" = 0 ]'
kernel earlier-boot; echo 1.0-old > "$W/payload/kernel.release"; touch "$W/boot/boot.sd" "$W/boot/boot.once"
( check_kernel ) 9>> "$W/os-update/lock" > /dev/null 2>&1; r=$?
check "the server does not come up on it: reboot, nothing installed" '[ "$r" != 0 ] && [ "$(calls activate)" = 0 ] && [ "$(calls reboot)" = 1 ] && [ "$(get result "$W/state/kernel-tried")" = failed ]'
kernel earlier-boot; echo 1.0-old > "$W/payload/kernel.release"; touch "$W/boot/boot.sd"
( check_kernel ) 9>> "$W/os-update/lock" > /dev/null 2>&1; r=$?
check "it was started from boot.sd, no server: the installation is finished, no reboot" '[ "$r" = 0 ] && ran kernel && [ ! -e "$W/state/activate" ] && [ ! -e "$W/state/kernel-tried" ] && [ "$(calls reboot)" = 0 ]'
unset -f sleep

echo
if [ "$fails" = 0 ]; then echo "all host tests passed"; else echo "$fails host test(s) failed"; exit 1; fi
