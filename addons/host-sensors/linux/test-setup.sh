#!/bin/sh
# The assembled Linux setup on a computer with systemd and no NanoKVM, as a
# user who may use sudo without a password: installs the desktop agent and the
# sensors service, looks that both run, installs again over the running ones,
# and removes them.
#   test-setup.sh SETUP.SH
set -eu
setup=$1
version=$(sh "$setup" --version)
sudo loginctl enable-linger "$(id -un)"
XDG_RUNTIME_DIR=/run/user/$(id -u)
DBUS_SESSION_BUS_ADDRESS=unix:path=$XDG_RUNTIME_DIR/bus
export XDG_RUNTIME_DIR DBUS_SESSION_BUS_ADDRESS

fail() {
    echo "test-setup: $*" >&2
    systemctl --user status nanokvm-agent --no-pager >&2 || true
    systemctl status nanokvm-sensors --no-pager >&2 || true
    exit 1
}
# runs COMMAND...: whether it is active and still is after a few seconds.
runs() {
    for _ in 1 2 3 4 5; do
        "$@" is-active --quiet "$unit" && sleep 1 || fail "$unit does not run"
    done
}

for round in first again; do
    sh "$setup" install
    unit=nanokvm-agent runs systemctl --user
    sh "$setup" sensors install
    unit=nanokvm-sensors runs systemctl
    sh "$setup" status
    [ "$(sh "$setup" status | grep -c "\[.*$version")" = 2 ] || fail "$round: status does not show both parts"
done
[ -s /etc/udev/rules.d/70-nanokvm-agent.rules ] || fail 'no USB access rule'
sh "$setup" console status

sh "$setup" uninstall
sh "$setup" sensors uninstall
! systemctl --user is-active --quiet nanokvm-agent || fail 'the agent stayed'
! systemctl is-active --quiet nanokvm-sensors || fail 'the sensors stayed'
[ ! -e "$HOME/.local/share/nanokvm-agent" ] && [ ! -e /usr/local/sbin/nanokvm-sensors ] || fail 'a program stayed'
sudo rm -f /etc/udev/rules.d/70-nanokvm-agent.rules
echo 'setup: ok'
