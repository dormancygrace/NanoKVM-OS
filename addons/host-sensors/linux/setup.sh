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
# On macOS it is the setup too, with the first part alone.
#
# On the NanoKVM's helper disk this file is NanoKVM-OS-Agent-Setup-Linux.sh and
# NanoKVM-OS-Agent-Setup-macOS.command, which Terminal runs at a double click.
# scripts/build-addon.py makes both from addons/host-sensors/linux/setup.sh and
# puts the programs of each system at the end. POSIX sh, with base64, gzip, awk
# and od.
set -u
VERSION=0.0.0
# The system this file is for, as uname names it.
SYSTEM=Linux
case "$0" in /*) SELF=$0 ;; *) SELF=$PWD/$0 ;; esac

mac() {
    [ "$SYSTEM" = Darwin ]
}

usage() {
    if mac; then
        cat <<EOF
NanoKVM OS Agent $VERSION: the setup for macOS.

  sh $0              ask what to install or remove, with a menu
  sh $0 status       what is installed

  sh $0 install      the agent of this user: clipboard, files, a terminal
                     and the sensors. Run it as that user, not as root
  sh $0 uninstall    remove it

What the NanoKVM may use is chosen in its settings: Settings > Computer >
NanoKVM OS Agent.
EOF
        return
    fi
    cat <<EOF
NanoKVM OS Agent $VERSION: the setup for Linux.

  sh $0                      ask what to install or remove: in a window on
                             a desktop, else with a menu in the terminal
  sh $0 menu                 with the menu, on a desktop too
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
TTY=
# shellcheck disable=SC2329 # the trap calls it
clean() {
    [ -z "$TTY" ] || plain
    [ -z "$WORK" ] || rm -rf "$WORK"
}
trap clean EXIT
trap 'exit 1' INT TERM HUP

# part NAME FILE: one of the programs at the end of this file.
part() {
    # The base64 of older versions of macOS has only -D.
    if mac; then _decode=-D; else _decode=-d; fi
    sed -n "/^#BEGIN $1\$/,/^#END $1\$/p" "$0" | sed '1d;$d' | base64 "$_decode" | gzip -dc > "$2" && [ -s "$2" ] ||
        die "$1 is not in this file, or base64 or gzip is missing"
}

# work: a directory of our own for the parts.
work() {
    [ -n "$WORK" ] || WORK=$(mktemp -d) || die "no temporary directory"
}

# as_root COMMAND...: through sudo, doas or pkexec when this is not root.
# Behind the window there is no terminal for a password: pkexec asks in a
# window of its own.
as_root() {
    if [ "$(id -u)" = 0 ]; then
        "$@"
    elif [ -n "${NANOKVM_WINDOW:-}" ]; then
        pkexec "$@"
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

if mac; then
    DATA="${HOME:-/var/root}/Library/Application Support/nanokvm-agent"
else
    DATA=${XDG_DATA_HOME:-${HOME:-/root}/.local/share}/nanokvm-agent
fi
AGENT=$DATA/nanokvm-agent

desktop_user() {
    [ "$(id -u)" != 0 ] || die "$1 the desktop agent as the user of the desktop, not as root"
}

# usb_access: whether users may open the USB device. macOS needs no rule for it.
usb_access() {
    mac || grep -qs 'ff4a01' /etc/udev/rules.d/70-nanokvm-agent.rules
}

# desktop_files: the agent for this user, running.
desktop_files() {
    desktop_user install
    case "$SYSTEM $(uname -m)" in
        Darwin*) _part=agent-macos ;;
        *\ x86_64 | *\ amd64) _part=agent-x86_64 ;;
        *\ aarch64 | *\ arm64) _part=agent-aarch64 ;;
        *) die "there is no desktop agent for this processor ($(uname -m)); the sensors service runs on any" ;;
    esac
    # Not in the temporary directory, which may refuse to start programs.
    mkdir -p "$DATA" || die "cannot write $DATA"
    part "$_part" "$DATA/setup.new"
    chmod 0755 "$DATA/setup.new"
    # Its question whether to allow a NanoKVM, where the desktop has GTK 4.
    mac || part window "$DATA/window.py"
    # The program copies itself to its place and registers the service.
    "$DATA/setup.new" --install
    _status=$?
    rm -f "$DATA/setup.new"
    [ "$_status" = 0 ] || exit "$_status"
}

desktop_install() {
    desktop_files
    if ! usb_access; then
        echo "Allowing this desktop's users to open the NanoKVM's USB device (administrator's password):"
        as_root "$AGENT" --install-usb-access ||
            echo "Not allowed yet. The agent asks again on the desktop when a NanoKVM is connected."
    fi
    echo "NanoKVM OS Agent $VERSION is installed and running."
    echo "$T_allow"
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
    if mac; then
        echo "NanoKVM OS Agent $VERSION, setup for macOS"
        echo
        echo "  Agent of $(id -un): clipboard, files, terminal, sensors   [${_d:-not installed}]"
        return
    fi
    echo "NanoKVM OS Agent $VERSION, setup for Linux"
    echo
    echo "  1  Desktop agent of $(id -un): clipboard, files, terminal, sensors   [${_d:-not installed}]"
    echo "  2  Sensors alone, a service for a computer without a desktop   [${_s:-not installed}]"
    echo "  3  Login console on the NanoKVM's USB serial port   [${_c:-not installed}]"
}

# choose PART...: these parts and no others. What is not installed is
# installed, an older one updated, the others removed. The steps that need root
# come last and together, so that the password is asked once.
choose() {
    _root=
    case " $* " in
        *' desktop '*)
            desktop_files
            usb_access || _root="$_root access"
            ;;
        *) [ -z "$(desktop_version)" ] || desktop_uninstall ;;
    esac
    _have=$(sensors_version)
    case " $* " in
        *' sensors '*) [ "$_have" = "$VERSION" ] || _root="$_root sensors-install" ;;
        *) [ -z "$_have" ] || _root="$_root sensors-remove" ;;
    esac
    _have=$(console_state)
    case " $* " in
        *' console '*) [ -n "$_have" ] || _root="$_root console-install" ;;
        *) [ -z "$_have" ] || _root="$_root console-remove" ;;
    esac
    [ -n "$_root" ] || return 0
    # shellcheck disable=SC2086 # the steps are words
    as_root sh "$SELF" as-root "$AGENT" $_root
    case $? in
        0) ;;
        3) echo "$T_failed" >&2; exit 1 ;;
        *) die "$T_root" ;;
    esac
}

# as_root_steps AGENT STEP...: what choose does as root. A step that fails
# does not keep the others from being done; its reason comes last, where the
# window shows it. Exit code 3: a step failed.
as_root_steps() {
    [ "$(id -u)" = 0 ] || die "$T_root"
    _agent=$1
    shift
    work
    _failed=0
    : > "$WORK/failed"
    for _step; do
        (
            case "$_step" in
                access) "$_agent" --install-usb-access ;;
                sensors-install) sensors install --drivers ;;
                sensors-remove) sensors uninstall ;;
                console-install) console apply --yes ;;
                console-remove) console undo --yes ;;
                *) die "unknown step $_step" ;;
            esac
        ) > "$WORK/step" 2>&1
        _status=$?
        cat "$WORK/step"
        [ "$_status" = 0 ] || {
            _failed=1
            # The console script says why in lines of their own. A step may also fail silently.
            _reason=$(grep '^refuse:' "$WORK/step" || awk 'NF { last = $0 } END { print last }' "$WORK/step")
            printf '%s\n' "${_reason:-$_step ($_status)}" >> "$WORK/failed"
        }
    done
    [ "$_failed" = 1 ] || return 0
    echo
    cat "$WORK/failed"
    exit 3
}

# has_desktop: whether somebody can sign in to a desktop here.
has_desktop() {
    mac && return 0
    [ -n "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ] && return 0
    for _session in /usr/share/xsessions/*.desktop /usr/share/wayland-sessions/*.desktop; do
        [ -e "$_session" ] && return 0
    done
    return 1
}

# ---- the texts ------------------------------------------------------------

# In the language of the terminal, where it shows UTF-8. The window
# (window.py) has its own.
# shellcheck disable=SC2034 # the menu takes the buttons' names with eval
texts() {
    T_root='The steps that need root were not done.'
    T_failed='Not everything was done; the reason is above.'
    T_have=installed
    T_about='Connects this computer with the NanoKVM plugged into it over USB. Choose what to install:'
    T_desktop='Clipboard, files, terminal and sensors'
    T_desktop_text='Starts when you sign in to the desktop. Each NanoKVM has to be allowed once on this computer.'
    T_sensors='Sensors as a service'
    T_sensors_text='Temperatures, voltages, fans and load, from the start of the computer. Needs no desktop.'
    T_console='Login over USB serial'
    T_console_text='A login console in the NanoKVM that works without a desktop and without a network.'
    T_as_root='The clipboard, files and terminal are for the user of the desktop: start this without root to install them.'
    T_install=Install T_apply=Apply T_remove=Remove T_close=Close
    T_keys='Arrows: move   Space: on or off   Enter: choose   q: close'
    T_done='Done. In the NanoKVM, open Settings > Computer > NanoKVM OS Agent.'
    T_allow='When the NanoKVM connects, a window on the desktop asks whether to allow it.'
    T_removed='Removed.'
    case "${LC_ALL:-${LC_CTYPE:-${LANG:-}}}" in *[Uu][Tt][Ff]*8*) ;; *) return 0 ;; esac
    case "${LC_ALL:-${LC_MESSAGES:-${LANG:-}}}" in
        ru*)
            T_root='Шаги, которым нужны права root, не выполнены.'
            T_failed='Выполнено не всё, причина указана выше.'
            T_have=установлено
            T_about='Связывает этот компьютер с NanoKVM, подключённым к нему по USB. Выберите, что установить:'
            T_desktop='Буфер обмена, файлы, терминал и датчики'
            T_desktop_text='Запускается при вашем входе на рабочий стол. Каждый NanoKVM нужно один раз разрешить на этом компьютере.'
            T_sensors='Датчики как служба'
            T_sensors_text='Температуры, напряжения, вентиляторы и загрузка, с запуска компьютера. Рабочий стол не нужен.'
            T_console='Вход через последовательный порт USB'
            T_console_text='Консоль входа в NanoKVM, которая работает без рабочего стола и без сети.'
            T_as_root='Буфер обмена, файлы и терминал ставятся пользователю рабочего стола: для них запустите установщик без root.'
            T_install=Установить T_apply=Применить T_remove=Удалить T_close=Закрыть
            T_keys='Стрелки: переход   Пробел: вкл/выкл   Enter: выбрать   q: закрыть'
            T_done='Готово. На странице NanoKVM откройте Настройки > Компьютер > NanoKVM OS Agent.'
            T_allow='Когда NanoKVM подключится, окно на рабочем столе спросит, разрешить ли ему доступ.'
            T_removed='Удалено.'
            ;;
        cs*)
            T_root='Kroky, které potřebují práva root, nebyly provedeny.'
            T_failed='Neprovedlo se všechno; důvod je uveden výše.'
            T_have=nainstalováno
            T_about='Propojí tento počítač s NanoKVM, který je k němu připojen přes USB. Zvolte, co nainstalovat:'
            T_desktop='Schránka, soubory, terminál a senzory'
            T_desktop_text='Spouští se při vašem přihlášení na plochu. Každý NanoKVM je třeba na tomto počítači jednou povolit.'
            T_sensors='Senzory jako služba'
            T_sensors_text='Teploty, napětí, ventilátory a zatížení, od startu počítače. Plochu nepotřebuje.'
            T_console='Přihlášení přes sériový port USB'
            T_console_text='Přihlašovací konzole v NanoKVM, která funguje bez plochy i bez sítě.'
            T_as_root='Schránka, soubory a terminál patří uživateli plochy: pro ně spusťte instalátor bez práv root.'
            T_install=Nainstalovat T_apply=Použít T_remove=Odebrat T_close=Zavřít
            T_keys='Šipky: pohyb   Mezerník: zap/vyp   Enter: vybrat   q: zavřít'
            T_done='Hotovo. Na stránce NanoKVM otevřete Nastavení > Počítač > NanoKVM OS Agent.'
            T_allow='Až se NanoKVM připojí, okno na ploše se zeptá, zda mu povolit přístup.'
            T_removed='Odebráno.'
            ;;
    esac
}

# ---- the menu in the terminal ---------------------------------------------

# raw, plain: the terminal for single keys and the menu's own screen, and back.
raw() {
    TTY=$(stty -g) || return 1
    stty -icanon -echo min 1 time 0
    printf '\033[?1049h\033[?25l'
}
plain() {
    stty "$TTY"
    printf '\033[?25h\033[?1049l'
    TTY=
}

# key: the next key as a word.
key() {
    _hex=$(dd bs=1 count=1 2>/dev/null | od -An -tx1 | tr -d ' \n')
    if [ "$_hex" = 1b ]; then
        # The rest of an arrow comes at once; after the key Esc nothing does.
        # Two bytes and no more: behind them are the keys pressed meanwhile.
        stty min 0 time 1
        _hex=$_hex$(dd bs=1 count=2 2>/dev/null | od -An -tx1 | tr -d ' \n')
        stty min 1 time 0
    fi
    case "$_hex" in
        1b5b41 | 1b4f41 | 1b5b44 | 1b4f44 | 1b5b5a | 6b) echo up ;;
        1b5b42 | 1b4f42 | 1b5b43 | 1b4f43 | 09 | 6a) echo down ;;
        20) echo space ;;
        0a | 0d) echo enter ;;
        '' | 1b | 71 | 51 | 03 | 04) echo quit ;;
        *) echo other ;;
    esac
}

# wrap INDENT TEXT: in lines of the terminal's width, at most 76 characters.
# Bytes that continue a UTF-8 character are not counted.
wrap() {
    printf '%s\n' "$2" | LC_ALL=C awk -v indent="$1" -v width="$WIDTH" '
        function size(s) { gsub(/[\200-\277]/, "", s); return length(s) }
        {
            pad = sprintf("%" indent "s", ""); line = ""
            for (i = 1; i <= NF; i++) {
                if (line != "" && indent + size(line) + 1 + size($i) > width) { print pad line; line = "" }
                line = line (line == "" ? "" : " ") $i
            }
            print pad line
        }'
}

# line TEXT: one line of the screen, over what was there.
line() {
    printf '%s\033[K\r\n' "$1"
}
block() {
    printf '%s\n' "$1" | while IFS= read -r _line; do line "$_line"; done
}

menu() {
    [ -t 0 ] && [ -t 1 ] || { usage; exit 0; }
    # shellcheck disable=SC2046 # rows and columns
    set -- $(stty size 2>/dev/null)
    ROWS=${1:-24} WIDTH=${2:-80}
    [ "$ROWS" -gt 0 ] || ROWS=24
    [ "$WIDTH" -gt 0 ] || WIDTH=80
    WIDTH=$((WIDTH - 2))
    [ "$WIDTH" -le 76 ] || WIDTH=76

    _d=$(desktop_version)
    _s=$(sensors_version)
    _c=$(console_state)
    [ -z "$_c" ] || _c=$T_have
    PARTS='sensors console' _note=
    if mac; then
        desktop_user install
        PARTS=
    fi
    if [ "$(id -u)" != 0 ] && { [ -n "$_d" ] || has_desktop; }; then
        PARTS="desktop $PARTS"
    elif has_desktop; then
        _note=$(wrap 2 "$T_as_root")
    fi
    ON=
    [ -z "$_d" ] || ON="$ON desktop"
    [ -z "$_s" ] || ON="$ON sensors"
    [ -z "$_c" ] || ON="$ON console"
    if [ -n "$ON" ]; then
        ENTRIES="$PARTS apply remove close"
    else
        ENTRIES="$PARTS install close"
        ON=" ${PARTS%% *}"
    fi
    _about=$(wrap 2 "$T_about")
    _desktop=$(wrap 6 "$T_desktop_text") _sensors=$(wrap 6 "$T_sensors_text") _console=$(wrap 6 "$T_console_text")
    _short=
    [ "$ROWS" -ge 24 ] || _short=1

    # shellcheck disable=SC2086 # the entries are words
    set -- $ENTRIES
    _count=$# _at=1 _entry=
    raw || die 'this terminal has no single keys: see --help for the commands'
    while :; do
        # (pattern) with both parentheses: macOS's sh, bash 3.2, takes a single one
        # for the end of the $( ).
        _screen=$(
            line ''
            line "$(printf '  \033[1;32mNanoKVM OS Agent\033[0m  %s' "$VERSION")"
            line ''
            block "$_about"
            line ''
            _i=0 _buttons='  '
            for _row in $ENTRIES; do
                _i=$((_i + 1)) _mark='  ' _look=
                [ "$_i" != "$_at" ] || _mark='> ' _look='\033[7m'
                case "$_row" in
                    (desktop) _name=$T_desktop _state=$_d _text=$_desktop ;;
                    (sensors) _name=$T_sensors _state=$_s _text=$_sensors ;;
                    (console) _name=$T_console _state=$_c _text=$_console ;;
                    (*)
                        eval "_name=\$T_$_row"
                        _buttons="$_buttons$(printf '%b[ %s ]\033[0m' "$_look" "$_name")  "
                        continue
                        ;;
                esac
                case "$ON " in (*" $_row "*) _box='[x]' ;; (*) _box='[ ]' ;; esac
                line "$(printf '%s%s \033[1m%s\033[0m%s' "$_mark" "$_box" "$_name" "${_state:+  ($_state)}")"
                [ -z "$_short" ] || continue
                printf '\033[2m'
                block "$_text"
                printf '\033[0m'
                line ''
            done
            [ -z "$_short" ] || line ''
            [ -z "$_note" ] || { block "$_note"; line ''; }
            line "$_buttons"
            line ''
            printf '  %s\033[K' "$T_keys"
        )
        printf '\033[H%s\033[J' "$_screen"
        _pressed=$(key)
        eval "_entry=\${$_at}"
        case "$_pressed" in
            up) _at=$((_at > 1 ? _at - 1 : _count)) ;;
            down) _at=$((_at < _count ? _at + 1 : 1)) ;;
            quit) plain; exit 0 ;;
            space | enter)
                case "$_entry" in
                    remove | close) break ;;
                    install | apply) [ -z "$(printf %s "$ON" | tr -d ' ')" ] || break ;;
                    *)
                        case "$ON " in
                            *" $_entry "*) ON=$(printf '%s ' "$ON" | sed "s/ $_entry / /; s/ \$//") ;;
                            *) ON="$ON $_entry" ;;
                        esac
                        ;;
                esac
                ;;
        esac
    done
    plain
    case "$_entry" in
        close) exit 0 ;;
        remove)
            choose
            echo
            echo "$T_removed"
            ;;
        *)
            # shellcheck disable=SC2086 # the parts are words
            choose $ON
            echo
            echo "$T_done"
            case " $ON " in *' desktop '*) echo "$T_allow" ;; esac
            ;;
    esac
}

# window: the same questions in a window. Returns where there is no desktop,
# or not what the window needs (python3 with GTK 4, pkexec).
window() {
    # Not even a look for python3, for which macOS offers to install tools.
    mac && return 0
    [ "$(id -u)" != 0 ] && [ -n "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ] && [ -x /usr/bin/python3 ] &&
        command -v pkexec > /dev/null 2>&1 || return 0
    work
    part window "$WORK/window.py"
    NANOKVM_WINDOW=1 NANOKVM_SETUP_VERSION=$VERSION NANOKVM_HAVE_DESKTOP=$(desktop_version) \
        NANOKVM_HAVE_SENSORS=$(sensors_version) NANOKVM_HAVE_CONSOLE=$(console_state) \
        /usr/bin/python3 "$WORK/window.py" setup "$SELF" 2> "$WORK/window.log"
    _status=$?
    # 3: it cannot be shown here.
    [ "$_status" = 3 ] || exit "$_status"
}

texts
case "${1:-}" in
    --version | -h | --help) ;;
    *)
        [ "$(uname -s)" = "$SYSTEM" ] || {
            if mac; then die 'this is the setup for macOS'; else die 'this is the setup for Linux'; fi
        }
        ;;
esac
case "${1:-}" in
    sensors | console | set | as-root) mac && die "there is no $1 on macOS" ;;
esac
case "${1:-}" in
    '') window; menu ;;
    menu) menu ;;
    set) shift; choose "$@" ;;
    as-root) shift; as_root_steps "$@" ;;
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
