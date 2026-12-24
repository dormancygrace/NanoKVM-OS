#!/bin/sh
# The assembled macOS setup on a Mac without a NanoKVM, as the user of its
# desktop: installs the agent, looks that launchd keeps it running, installs
# again over the running one, and removes it.
#   test-setup.sh SETUP.COMMAND
set -eu
setup=$1
version=$(sh "$setup" --version)
service=gui/$(id -u)/io.github.dormancygrace.nanokvm-agent
data="$HOME/Library/Application Support/nanokvm-agent"
log="$HOME/Library/Logs/NanoKVM OS Agent/service.log"

fail() {
    echo "test-setup: $*" >&2
    launchctl print "$service" >&2 || true
    cat "$log" >&2 || true
    exit 1
}
pid() {
    launchctl print "$service" 2>/dev/null | sed -n 's/^[[:space:]]*pid = //p'
}

for round in first again; do
    before=$(pid)
    sh "$setup" install
    first=$(pid)
    [ -n "$first" ] && [ "$first" != "$before" ] || fail "$round: the agent did not start"
    sleep 5
    [ "$(pid)" = "$first" ] || fail "$round: the agent does not stay"
    sh "$setup" status
    [ "$(sh "$setup" status | grep -c "\[$version\]")" = 1 ] || fail "$round: status does not show the agent"
done
grep -q "nanokvm-agent $version running" "$log" || fail 'nothing in the log'
# It looked at the USB devices, and there is no NanoKVM.
grep -q 'no KVM with the agent' "$log" || fail 'it did not look for the NanoKVM'

# launchd starts it again after a failure.
kill -KILL "$(pid)"
for _ in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20; do
    sleep 1
    now=$(pid)
    [ -z "$now" ] || [ "$now" = "$first" ] || break
done
[ -n "$now" ] && [ "$now" != "$first" ] || fail 'the agent did not start again'

"$data/nanokvm-agent" --approve-kvm 34:75:0F:98:BD:59:FC:FC
sh "$setup" uninstall
[ -z "$(pid)" ] || fail 'the agent stayed'
[ ! -e "$data/nanokvm-agent" ] && [ ! -e "$HOME/Library/LaunchAgents/${service##*/}.plist" ] || fail 'a file stayed'
[ -s "$data/approved-kvms" ] || fail 'the allowed NanoKVMs are gone'
rm "$data/approved-kvms"
echo 'setup: ok'
