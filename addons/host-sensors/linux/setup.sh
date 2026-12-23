#!/bin/sh
# NanoKVM OS Agent for Linux: the setup, in one file. It connects this computer
# with the NanoKVM plugged into it. It has three parts, each installed on its
# own:
#
#   desktop   the agent of the user who runs this: the clipboard, files, a
#             terminal and the sensors, over the NanoKVM's USB link. It runs in
#             that user's session, with that user's rights.
#   sensors   a service of the system that sends the sensors alone, for a
#             computer without a desktop.
#   console   a login console on the NanoKVM's USB serial port.
#
# On the NanoKVM's helper disk this file is NanoKVM-OS-Agent-Setup-Linux.sh.
# scripts/build-addon.py makes it from addons/host-sensors/linux/setup.sh and
# puts the programs at its end. POSIX sh, with base64 and gzip.
set -u
VERSION=0.0.0

usage() {
    cat <<EOF
NanoKVM OS Agent $VERSION: the setup for Linux.

  sh $0                      ask what to install or remove (in a terminal)
  sh $0 status               what is installed

  sh $0 install              the agent of this desktop user: clipboard, files,
                             a terminal and the sensors. Run it as that user,
                             not as root; it asks for the administrator's
                             password once, to allow access to the USB device
  sh $0 uninstall            remove it

  sh $0 sensors install      the sensors alone, as a service of the system,
                             for a computer without a desktop (root)
  sh $0 sensors uninstall    remove it
  sh $0 sensors --help       its options

  sh $0 console              report what a login console on the NanoKVM's USB
                             serial port needs here; changes nothing
  sh $0 console apply        set it up (root)
  sh $0 console undo         remove it (root)
  sh $0 console --help       its options

What the NanoKVM may use is chosen in its settings: Settings > Computer >
NanoKVM OS Agent.
EOF
}

die() {
    echo "NanoKVM OS Agent: $*" >&2
    exit 1
}

WORK=
# shellcheck disable=SC2329 # the trap calls it
clean() {
    [ -z "$WORK" ] || rm -rf "$WORK"
}
trap clean EXIT
trap 'exit 1' INT TERM HUP

# part NAME FILE: one of the programs at the end of this file.
part() {
    sed -n "/^#BEGIN $1\$/,/^#END $1\$/p" "$0" | sed '1d;$d' | base64 -d | gzip -dc > "$2" && [ -s "$2" ] ||
        die "$1 is not in this file, or base64 or gzip is missing"
}

# work: a directory of our own for the parts.
work() {
    [ -n "$WORK" ] || WORK=$(mktemp -d) || die "no temporary directory"
}

# as_root COMMAND...: through sudo, doas or su when this is not root.
as_root() {
    if [ "$(id -u)" = 0 ]; then
        "$@"
    elif command -v sudo > /dev/null 2>&1; then
        sudo "$@"
    elif command -v doas > /dev/null 2>&1; then
        doas "$@"
    elif command -v pkexec > /dev/null 2>&1; then
        pkexec "$@"
    else
        die "this step needs root: run it as root"
    fi
}

# ---- desktop --------------------------------------------------------------

DATA=${XDG_DATA_HOME:-${HOME:-/root}/.local/share}/nanokvm-agent
AGENT=$DATA/nanokvm-agent

desktop_user() {
    [ "$(id -u)" != 0 ] || die "$1 the desktop agent as the user of the desktop, not as root"
}

desktop_install() {
    desktop_user install
    case "$(uname -m)" in
        x86_64 | amd64) _part=agent-x86_64 ;;
        aarch64 | arm64) _part=agent-aarch64 ;;
        *) die "there is no desktop agent for this processor ($(uname -m)); the sensors service runs on any" ;;
    esac
    # Not in the temporary directory, which may refuse to start programs.
    mkdir -p "$DATA" || die "cannot write $DATA"
    part "$_part" "$DATA/setup.new"
    chmod 0755 "$DATA/setup.new"
    # The program copies itself to its place and registers the service.
    "$DATA/setup.new" --install
    _status=$?
    rm -f "$DATA/setup.new"
    [ "$_status" = 0 ] || exit "$_status"
    if ! grep -qs 'ff4a01' /etc/udev/rules.d/70-nanokvm-agent.rules; then
        echo "Allowing this desktop's users to open the NanoKVM's USB device (administrator's password):"
        as_root "$AGENT" --install-usb-access ||
            echo "Not allowed yet. The agent asks again on the desktop when a NanoKVM is connected."
    fi
    echo "NanoKVM OS Agent $VERSION is installed and running."
    echo "When the NanoKVM connects, a window on this desktop asks whether to allow it."
}

desktop_uninstall() {
    desktop_user remove
    [ -x "$AGENT" ] || die "the desktop agent is not installed for $(id -un)"
    "$AGENT" --uninstall || exit 1
    echo "NanoKVM OS Agent is removed for $(id -un)."
    if [ -e /etc/udev/rules.d/70-nanokvm-agent.rules ]; then
        echo "The USB access rule stays, other users may need it: /etc/udev/rules.d/70-nanokvm-agent.rules"
    fi
}

desktop_version() {
    [ -x "$AGENT" ] && "$AGENT" --version 2>/dev/null
}

# ---- sensors and console: scripts of their own ----------------------------

sensors() {
    work
    part sensors "$WORK/nanokvm-sensors.sh"
    case "${1:-}" in install | uninstall | setup) as_root sh "$WORK/nanokvm-sensors.sh" "$@" ;; *) sh "$WORK/nanokvm-sensors.sh" "$@" ;; esac
}

console() {
    work
    part console "$WORK/nanokvm-serial-console.sh"
    case "${1:-}" in apply | undo) as_root sh "$WORK/nanokvm-serial-console.sh" "$@" ;; *) sh "$WORK/nanokvm-serial-console.sh" "$@" ;; esac
}

sensors_version() {
    sed -n 's/^VERSION=//p' /usr/local/sbin/nanokvm-sensors 2>/dev/null | head -n 1
}

console_state() {
    if [ -e /etc/udev/rules.d/90-nanokvm-serial-console.rules ] || grep -qs '# nanokvm-serial-console' /etc/inittab; then
        echo installed
    fi
}

# ---- the questions --------------------------------------------------------

status() {
    _d=$(desktop_version)
    _s=$(sensors_version)
    _c=$(console_state)
    echo "NanoKVM OS Agent $VERSION, setup for Linux"
    echo
    echo "  1  Desktop agent of $(id -un): clipboard, files, terminal, sensors   [${_d:-not installed}]"
    echo "  2  Sensors alone, a service for a computer without a desktop   [${_s:-not installed}]"
    echo "  3  Login console on the NanoKVM's USB serial port   [${_c:-not installed}]"
}

menu() {
    status
    echo
    printf 'Which one? 1, 2 or 3, q to leave: '
    read -r _which || exit 0
    case "$_which" in 1 | 2 | 3) ;; *) exit 0 ;; esac
    printf '[I]nstall or update, or [r]emove? '
    read -r _what || exit 0
    case "$_what" in
        '' | i | I) _what=install ;;
        r | R) _what=remove ;;
        *) exit 0 ;;
    esac
    case "$_which-$_what" in
        1-install) desktop_install ;;
        1-remove) desktop_uninstall ;;
        2-install) sensors install --drivers ;;
        2-remove) sensors uninstall ;;
        3-install) console apply ;;
        3-remove) console undo ;;
    esac
}

case "${1:-}" in
    '') if [ -t 0 ]; then menu; else usage; fi ;;
    install) desktop_install ;;
    uninstall) desktop_uninstall ;;
    status) status ;;
    sensors) shift; sensors "$@" ;;
    console) shift; console "$@" ;;
    --version) echo "$VERSION" ;;
    -h | --help) usage ;;
    *) die "unknown argument $1 (see --help)" ;;
esac
exit
