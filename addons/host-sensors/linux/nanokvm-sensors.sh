#!/bin/sh
# nanokvm-sensors for Linux: reads this computer's sensors (temperatures,
# voltages, fan speeds and the like) from the kernel (/sys/class/hwmon), its
# load, memory, disks and network, and what the computer is (model, firmware,
# processor, addresses), and sends a report every few seconds to the NanoKVM
# plugged into it, over the NanoKVM's USB serial port or its USB network. The
# NanoKVM shows the last report on its overview and in Settings > Computer >
# Computer sensors. Over the USB network it also sends this computer's log (the
# systemd journal) while the NanoKVM asks for it (Settings > Computer log). The report format is in
# server-cpp/src/usb/host_sensors_core.cpp of NanoKVM OS.
#
# On the NanoKVM's helper disk this file is NanoKVM-Sensors-Setup-Linux.sh.
# POSIX sh (dash, busybox ash); no other program than the usual tools of a
# Linux system (stty, dd, ip, and curl or wget for the USB network).
VERSION=1.4.0

SYS=${NANOKVM_SENSORS_SYS:-/sys}
PROC=${NANOKVM_SENSORS_PROC:-/proc}
# The tools that say what /sys and /proc do not: the disks' space and the
# addresses (the test gives its own).
DF=${NANOKVM_SENSORS_DF:-df}
IP=${NANOKVM_SENSORS_IP:-ip}
BIN=/usr/local/sbin/nanokvm-sensors
UNIT=/etc/systemd/system/nanokvm-sensors.service
# The sensor drivers the setup loaded, for the next boots.
MODULES_CONF=/etc/modules-load.d/nanokvm-sensors.conf
# The kernel's drivers for the sensor chips of boards (fans, voltages,
# board temperatures) and for the temperature of SATA drives. Each one looks
# for its chip at the standard place and does not load when there is none.
SENSOR_MODULES="it87 nct6775 w83627ehf f71882fg drivetemp"
# The report format's bounds.
MAX_SENSORS=1024
# Of the many a computer can have, the report takes the first ones.
MAX_FILESYSTEMS=16
MAX_ADDRESSES=8
# The file systems of this computer's own disks; network mounts are left out
# (asking a server that does not answer would stop the agent), ZFS too (a
# dataset's size is not its pool's).
LOCAL_FILESYSTEMS=" ext2 ext3 ext4 xfs btrfs f2fs jfs reiserfs bcachefs nilfs2 ntfs ntfs3 fuseblk exfat vfat "

usage() {
    cat <<EOF
nanokvm-sensors $VERSION: send this computer's sensors to the NanoKVM plugged into it.

  sh $0             (as root, in a terminal) ask: install, update or remove
  sh $0 install     copy this script to $BIN and start it with the
                    system (a systemd service); the options below become
                    the installed agent's
                    --drivers: also load the kernel's sensor drivers for
                    the board and the drives ($SENSOR_MODULES),
                    keep those that find their chip and load them at boot
  sh $0 uninstall   stop and remove it
  sh $0 status      what is installed and whether it runs
  sh $0 run         the agent itself, until stopped
  sh $0 print       print a report every few seconds instead of sending it
                    (the NanoKVM OS Agent of a desktop reads them; no root)
  sh $0 --once      print one report and exit
  sh $0 --version   print the version

Options:
  --serial [TTY]      USB serial only; the port is found by the USB IDs
  --network [URL]     USB network only; URL such as https://10.1.2.1
  --usb-id VID:PID    the NanoKVM's USB IDs when changed (default 3346:1009)
  --interval SECONDS  period, 1 to 3600 (default 5)

Without --serial or --network each report goes to the serial port when the
NanoKVM has one that no login console uses, and to the USB network otherwise.
The NanoKVM takes one of the two: Settings > Computer > Computer sensors.
EOF
}

die() {
    echo "nanokvm-sensors: $*" >&2
    exit 1
}

# say: a state change, once.
STATE=
say() {
    [ "$1" = "$STATE" ] && return
    STATE=$1
    echo "$(date '+%Y-%m-%d %H:%M:%S') $1" >&2
}

# ---- the report -----------------------------------------------------------

# json TEXT: a JSON string the NanoKVM accepts: printable ASCII, at most 96
# characters.
json() {
    printf '"%s"' "$(printf '%s' "$1" | tr -cd ' -~' | cut -c1-96 | sed 's/[\\"]/\\&/g; s/^ *//; s/ *$//')"
}

# first FILE: its first line, without a fork; empty when unreadable. Also
# left in _v, for a caller that reads many files: "first FILE > /dev/null"
# starts no subshell.
first() {
    _v=
    [ -r "$1" ] && IFS= read -r _v < "$1" 2>/dev/null
    printf '%s' "$_v"
}

# virtual_net NAME: an interface of containers and virtual machines, not one
# of the computer's own networks.
virtual_net() {
    case "$1" in
        lo|docker*|veth*|virbr*|vnet*|cni*|flannel*|cali*|lxc*|lxd*|podman*|tap*|fwbr*|fwpr*|fwln*) return 0 ;;
    esac
    return 1
}

# own_net NAME: an adapter of the computer's hardware, or one built over
# such (a bridge, a bond, a VLAN: the kernel links what each stands on). A
# tunnel's or a VPN's adapter stands on nothing and is neither.
own_net() {
    # A bridge can have another MAC than the NanoKVM link below it.
    nanokvm_net "$SYS/class/net/$1" && return 1
    [ -e "$SYS/class/net/$1/device" ] && return 0
    [ "${2:-0}" -lt 3 ] || return 1
    for _l in "$SYS/class/net/$1"/lower_*; do
        [ -e "$_l" ] || continue
        own_net "${_l##*/lower_}" $((${2:-0} + 1)) && return 0
    done
    return 1
}

# nanokvm_net DIR: the NanoKVM's own USB network adapter (/sys/class/net/X).
nanokvm_net() {
    first "$1/address" > /dev/null
    case "$_v" in 48:da:35:6d:*) return 0 ;; esac
    return 1
}

# The class of a part by its kernel driver.
class_of() {
    case "$1" in
        coretemp|k10temp|k8temp|zenpower|zenergy|cpu_thermal|via_cputemp|fam15h_power|amd_energy) echo cpu ;;
        nvme|drivetemp|sata*) echo storage ;;
        amdgpu|radeon|nouveau|nvidia*|i915|xe) echo gpu ;;
        acpitz|it8*|nct*|w83*|f718*|asus*|gigabyte*|dell_smm|thinkpad|hp_wmi*|applesmc|sch5*|fintek*|pc87*|smsc*|system76*) echo motherboard ;;
        BAT*|*battery*) echo battery ;;
        *psu*) echo psu ;;
        corsair*|nzxt*|aquacomputer*|gpd_fan|pwm_fan|pwmfan) echo cooler ;;
        r8169*|iwlwifi*|ath*|mt7*|rtw*|igb*|igc*|ixgbe*|mlx*|bnx*|e1000*|enp*|eth*|phy*|tg3|nfp|qed*|sfp*) echo network ;;
        spd5118|jc42|ee1004) echo memory ;;
        *) echo other ;;
    esac
}

# plan: every reading the kernel offers, one line each:
#   file|unit|{"hw":...,"type":...,"name":...,"kind":"..."
# unit says how the file's number becomes the report's: milli (1/1000),
# micro (1/1000000), one (as is), pwm (0..255 to percent). Made at the start
# and again every minute (a drive or a card may come and go); the names take
# a few forks each, the values none.
plan() {
    PLAN=
    _seen=
    CPU_MODEL=$(sed -n 's/^model name[^:]*: *//p' "$PROC/cpuinfo" 2>/dev/null | head -n 1)
    for _h in "$SYS"/class/hwmon/hwmon*; do
        [ -d "$_h" ] || continue
        _driver=$(first "$_h/name")
        [ -n "$_driver" ] || continue
        _hw=$_driver
        # A drive names its model (padded with spaces in sysfs), the
        # processor's sensor the processor.
        for _m in "$_h/device/model" "$_h/device/device/model"; do
            _model=$(first "$_m")
            # shellcheck disable=SC2086 # the splitting drops the padding
            [ -n "$_model" ] && { set -- $_model; _hw="$* ($_driver)"; break; }
        done
        if [ "$(class_of "$_driver")" = cpu ] && [ -n "$CPU_MODEL" ]; then
            _hw="$CPU_MODEL ($_driver)"
        fi
        # Two parts of one name (two drives of a model) are told apart.
        case "|$_seen" in *"|$_hw|"*) _hw="$_hw ${_h##*hwmon}" ;; esac
        _seen="$_seen$_hw|"
        _head="{\"hw\":$(json "$_hw"),\"type\":\"$(class_of "$_driver")\""
        for _f in "$_h"/temp*_input "$_h"/fan*_input "$_h"/in*_input "$_h"/curr*_input \
                  "$_h"/power*_input "$_h"/power*_average "$_h"/humidity*_input "$_h"/pwm[0-9] "$_h"/pwm[0-9][0-9]; do
            [ -r "$_f" ] || continue
            _base=${_f##*/}
            _n=${_base%%_*}
            case "$_base" in
                temp*) _kind=temperature; _unit=milli; _name="Temperature ${_n#temp}" ;;
                fan*) _kind=fan; _unit=one; _name="Fan ${_n#fan}" ;;
                in*) _kind=voltage; _unit=milli; _name="Voltage ${_n#in}" ;;
                curr*) _kind=current; _unit=milli; _name="Current ${_n#curr}" ;;
                power*) _kind=power; _unit=micro; _name="Power ${_n#power}" ;;
                humidity*) _kind=humidity; _unit=milli; _name="Humidity ${_n#humidity}" ;;
                pwm*) _kind=control; _unit=pwm; _name="Fan control ${_base#pwm}"; _n=$_base ;;
            esac
            _label=$(first "$_h/${_n}_label")
            [ -n "$_label" ] && _name=$_label
            PLAN="$PLAN$_f|$_unit|$_head,\"name\":$(json "$_name"),\"kind\":\"$_kind\"
"
        done
    done
    # A battery's charge; the batteries of mice and keyboards are not the
    # computer's.
    for _b in "$SYS"/class/power_supply/*; do
        [ -r "$_b/capacity" ] || continue
        [ "$(first "$_b/type")" = Battery ] || continue
        [ "$(first "$_b/scope")" = Device ] && continue
        _model=$(first "$_b/model_name")
        PLAN="$PLAN$_b/capacity|one|{\"hw\":$(json "${_model:+$_model }(${_b##*/})"),\"type\":\"battery\",\"name\":\"Charge Level\",\"kind\":\"level\"
"
    done
    CPU_JSON=$(json "${CPU_MODEL:-Processor}")
    filesystems
    networks
    describe
}

# filesystems: the mounted file systems of this computer's disks, each disk
# once (a second mount of it shows the same space): the paths in FS_MOUNTS,
# one a line, and path|the reading's start in FS_PLAN. A path with a space
# in it is left out.
filesystems() {
    FS_MOUNTS=
    FS_PLAN='
'
    _seen=
    _count=0
    [ -r "$PROC/mounts" ] || return 0
    while read -r _dev _mp _type _rest; do
        case "$LOCAL_FILESYSTEMS" in *" $_type "*) ;; *) continue ;; esac
        case "$_dev" in /dev/loop*|/dev/ram*|/dev/zram*) continue ;; /dev/*) ;; *) continue ;; esac
        case "$_mp" in *\\*|*'|'*|/boot/efi*|/efi*|/snap/*|/var/lib/docker/*|/var/lib/containers/*|/var/lib/kubelet/*) continue ;; esac
        case "|$_seen" in *"|$_dev|"*) continue ;; esac
        _seen="$_seen$_dev|"
        [ "$_count" -lt "$MAX_FILESYSTEMS" ] || break
        FS_MOUNTS="$FS_MOUNTS$_mp
"
        FS_PLAN="$FS_PLAN$_mp|{\"hw\":$(json "$_mp (${_dev##*/})"),\"type\":\"storage\"
"
        _count=$((_count + 1))
    done < "$PROC/mounts"
}

# networks: the computer's own network adapters (those of a device, not
# bridges and tunnels, and not the NanoKVM's), in NET_PLAN, one a line:
# name|number|the reading's start; the number names the variables that hold
# the adapter's counters between reports.
networks() {
    _before=$NET_PLAN
    NET_PLAN=
    _i=0
    for _n in "$SYS"/class/net/*; do
        [ -e "$_n/device" ] || continue
        _if=${_n##*/}
        virtual_net "$_if" && continue
        nanokvm_net "$_n" && continue
        NET_PLAN="$NET_PLAN$_if|$_i|{\"hw\":$(json "$_if"),\"type\":\"network\"
"
        _i=$((_i + 1))
    done
    # Other adapters: the counters kept are not theirs.
    [ "$NET_PLAN" = "$_before" ] || NET_TIME=
}

# dmi NAME: what the firmware says of the computer (/sys/class/dmi/id), in
# _d; empty for the placeholders a board maker left in.
dmi() {
    first "$SYS/class/dmi/id/$1" > /dev/null
    # shellcheck disable=SC2086 # the splitting drops the padding
    set -- $_v
    _d=$*
    case "$_d" in
        'To Be Filled By O.E.M.'|'To be filled by O.E.M.'|'System Product Name'|'System manufacturer'|\
        'System Version'|'System Serial Number'|'Default string'|'Not Specified'|'Not Applicable'|'Not Available'|\
        None|N/A|Unknown|OEM|O.E.M.|0|00000000|0123456789|123456789|1234567890|Type1ProductConfigId|INVALID|empty)
            _d= ;;
    esac
}

# describe: what this computer is, in SYSTEM (the members of the report's
# "system" that do not change between reports), and the addresses of its
# hardware adapters (and of what is built over them) in ADDRESSES. Made with
# the plan: an address may change.
describe() {
    dmi sys_vendor; _vendor=$_d
    dmi product_name; _model=$_d
    dmi board_vendor; _bvendor=$_d
    dmi board_name; _bname=$_d
    _board=
    if [ -z "$_model" ]; then
        # A computer put together from parts names only its board.
        _vendor=$_bvendor
        _model=$_bname
    elif [ -n "$_bname" ] && [ "$_bname" != "$_model" ]; then
        _board="${_bvendor:+$_bvendor }$_bname"
    fi
    # Without that firmware (ARM boards) the device tree names the board.
    if [ -z "$_model" ] && [ -r "$SYS/firmware/devicetree/base/model" ]; then
        _model=$(tr -d '\000' < "$SYS/firmware/devicetree/base/model" 2>/dev/null)
    fi
    dmi product_serial; _serial=$_d
    dmi bios_version; _bios=$_d
    dmi bios_date
    [ -n "$_bios" ] && [ -n "$_d" ] && _bios="$_bios ($_d)"
    # Processors the system runs on, and their cores: the threads of one
    # core name the same siblings.
    _threads=0
    _cores=0
    _seen='|'
    for _c in "$SYS"/devices/system/cpu/cpu[0-9]*; do
        [ -d "$_c" ] || continue
        _threads=$((_threads + 1))
        first "$_c/topology/core_cpus_list" > /dev/null
        [ -n "$_v" ] || first "$_c/topology/thread_siblings_list" > /dev/null
        [ -n "$_v" ] || continue
        case "$_seen" in *"|$_v|"*) ;; *) _seen="$_seen$_v|"; _cores=$((_cores + 1)) ;; esac
    done
    SYSTEM=
    for _pair in "vendor|$_vendor" "model|$_model" "board|$_board" "serial|$_serial" "bios|$_bios" \
                 "cpu|$CPU_MODEL" "arch|$ARCH"; do
        [ -n "${_pair#*|}" ] && SYSTEM="$SYSTEM,\"${_pair%%|*}\":$(json "${_pair#*|}")"
    done
    [ "$_cores" -gt 0 ] && SYSTEM="$SYSTEM,\"cores\":$_cores"
    [ "$_threads" -gt 0 ] && SYSTEM="$SYSTEM,\"threads\":$_threads"

    ADDRESSES=
    command -v "$IP" > /dev/null 2>&1 || return 0
    _count=0
    _old_ifs=$IFS
    IFS='
'
    for _line in $("$IP" -o addr show scope global 2>/dev/null |
                   sed -n 's/^[0-9]*: *\([^ ]*\) *inet6\{0,1\} \([0-9a-fA-F.:]*\)[/ ].*/\1 \2/p'); do
        _if=${_line%% *}
        # ip may show a VLAN as name@parent. sysfs uses just the name.
        [ -e "$SYS/class/net/$_if" ] || _if=${_if%%@*}
        virtual_net "$_if" && continue
        own_net "$_if" || continue
        [ "$_count" -lt "$MAX_ADDRESSES" ] || break
        ADDRESSES="$ADDRESSES,\"${_line#* }\""
        _count=$((_count + 1))
    done
    IFS=$_old_ifs
}

# number VALUE UNIT: the file's integer as the report's decimal number.
number() {
    _v=$1
    case "$_v" in ''|*[!0-9-]*|-) return 1 ;; esac
    _s=
    [ "$_v" -lt 0 ] && { _s=-; _v=$((0 - _v)); }
    case "$2" in
        milli) printf '%s%d.%03d' "$_s" $((_v / 1000)) $((_v % 1000)) ;;
        micro) printf '%s%d.%03d' "$_s" $((_v / 1000000)) $((_v % 1000000 / 1000)) ;;
        pwm) printf '%d' $((_v * 100 / 255)) ;;
        *) printf '%s%d' "$_s" "$_v" ;;
    esac
}

SENSORS=
COUNT=0
# add JSON: one more reading, within the report's bound.
add() {
    [ "$COUNT" -lt "$MAX_SENSORS" ] || return 0
    SENSORS="$SENSORS,$1"
    COUNT=$((COUNT + 1))
}

# dec3 N: N thousandths as a decimal number, in _m, without a fork.
dec3() {
    _m="$(($1 / 1000)).$(($1 % 1000 / 100))$(($1 % 100 / 10))$(($1 % 10))"
}

# What every Linux has, also where no sensor driver is loaded: the
# processor's load since the last report (whole and by core) and its clock,
# the load average, the memory and swap in use, the space of the disks and
# the traffic of the network adapters since the last report.
NET_TIME=
NET_PLAN=
MEM_TOTAL=
UPTIME=
system_readings() {
    _head="{\"hw\":$HOST_JSON,\"type\":\"other\""
    _core="{\"hw\":$CPU_JSON,\"type\":\"cpu\""
    if [ -r "$PROC/stat" ]; then
        # The first line is all processors together, then one a processor.
        while read -r _cpu _u _n _sy _i _io _irq _sirq _st _rest; do
            case "$_cpu" in cpu*) ;; *) break ;; esac
            _id=${_cpu#cpu}
            case "$_id" in *[!0-9]*) continue ;; esac
            [ "${_id:-0}" -lt 256 ] || continue
            _total=$((_u + _n + _sy + _i + ${_io:-0} + ${_irq:-0} + ${_sirq:-0} + ${_st:-0}))
            _idle=$((_i + ${_io:-0}))
            _pt=
            _pi=
            eval "_pt=\${CPU_TOTAL_$_id:-} _pi=\${CPU_IDLE_$_id:-}"
            if [ -n "$_pt" ] && [ "$_total" -gt "$_pt" ]; then
                _busy=$(( ((_total - _pt) - (_idle - _pi)) * 1000 / (_total - _pt) ))
                [ "$_busy" -ge 0 ] || _busy=0
                if [ -z "$_id" ]; then
                    add "$_head,\"name\":\"Processor load\",\"kind\":\"load\",\"value\":$((_busy / 10)).$((_busy % 10))}"
                else
                    add "$_core,\"name\":\"CPU Core #$((_id + 1))\",\"kind\":\"load\",\"value\":$((_busy / 10)).$((_busy % 10))}"
                fi
            fi
            eval "CPU_TOTAL_$_id=\$_total CPU_IDLE_$_id=\$_idle"
        done < "$PROC/stat"
    fi
    _sum=0
    _k=0
    for _f in "$SYS"/devices/system/cpu/cpu[0-9]*/cpufreq/scaling_cur_freq; do
        first "$_f" > /dev/null
        case "$_v" in ''|*[!0-9]*) continue ;; esac
        _sum=$((_sum + _v))
        _k=$((_k + 1))
    done
    [ "$_k" -gt 0 ] && add "$_core,\"name\":\"Processor frequency\",\"kind\":\"clock\",\"value\":$((_sum / _k / 1000))}"
    if [ -r "$PROC/loadavg" ] && read -r _l1 _l5 _l15 _rest < "$PROC/loadavg"; then
        for _pair in "1 min|$_l1" "5 min|$_l5" "15 min|$_l15"; do
            case "${_pair#*|}" in ''|*[!0-9.]*|*.*.*|.*|*.) continue ;; esac
            add "$_head,\"name\":\"Load average, ${_pair%%|*}\",\"kind\":\"factor\",\"value\":${_pair#*|}}"
        done
    fi
    _mt=
    _ma=
    _swt=
    _swf=
    if [ -r "$PROC/meminfo" ]; then
        while IFS=': ' read -r _key _val _unit; do
            case "$_key" in
                MemTotal) _mt=$_val ;;
                MemAvailable) _ma=$_val ;;
                SwapTotal) _swt=$_val ;;
                SwapFree) _swf=$_val; break ;;
            esac
        done < "$PROC/meminfo"
    fi
    case "$_mt$_ma$_swt$_swf" in *[!0-9]*) _mt= ; _swt= ;; esac
    MEM_TOTAL=$_mt
    if [ -n "$_mt" ] && [ -n "$_ma" ] && [ "$_mt" -gt 0 ]; then
        _used=$((_mt - _ma))
        add "$_head,\"name\":\"Memory used\",\"kind\":\"load\",\"value\":$((_used * 100 / _mt))}"
        dec3 $((_used * 1000 / 1048576))
        add "$_head,\"name\":\"Memory used\",\"kind\":\"data\",\"value\":$_m}"
        dec3 $((_ma * 1000 / 1048576))
        add "$_head,\"name\":\"Memory available\",\"kind\":\"data\",\"value\":$_m}"
    fi
    if [ -n "$_swt" ] && [ -n "$_swf" ] && [ "$_swt" -gt 0 ]; then
        _used=$((_swt - _swf))
        add "$_head,\"name\":\"Swap used\",\"kind\":\"load\",\"value\":$((_used * 100 / _swt))}"
        dec3 $((_used * 1000 / 1048576))
        add "$_head,\"name\":\"Swap used\",\"kind\":\"data\",\"value\":$_m}"
    fi
    _old_ifs=$IFS
    if [ -n "$FS_MOUNTS" ]; then
        IFS='
'
        # shellcheck disable=SC2086 # one path a line
        for _line in $("$DF" -P -k -- $FS_MOUNTS 2>/dev/null); do
            IFS=$_old_ifs
            # shellcheck disable=SC2086 # device, size, used, free, percent, path
            set -- $_line
            case "$1" in /dev/*) ;; *) continue ;; esac
            case "$2$3$4" in ''|*[!0-9]*) continue ;; esac
            [ $(($3 + $4)) -gt 0 ] || continue
            # The part's name was made with the plan.
            case "$FS_PLAN" in
                *"
$6|"*) ;;
                *) continue ;;
            esac
            _fs=${FS_PLAN#*"
$6|"}
            _fs=${_fs%%"
"*}
            _busy=$(($3 * 1000 / ($3 + $4)))
            add "$_fs,\"name\":\"Used Space\",\"kind\":\"load\",\"value\":$((_busy / 10)).$((_busy % 10))}"
            dec3 $(($4 * 1000 / 1048576))
            add "$_fs,\"name\":\"Free Space\",\"kind\":\"data\",\"value\":$_m}"
            # df excludes reserved blocks from available space but includes them in the total.
            dec3 $(($2 * 1000 / 1048576))
            add "$_fs,\"name\":\"Total Space\",\"kind\":\"data\",\"value\":$_m}"
        done
        IFS=$_old_ifs
    fi
    UPTIME=
    _now=
    if [ -r "$PROC/uptime" ] && IFS=' .' read -r _us _uc _rest < "$PROC/uptime"; then
        case "$_us$_uc" in
            ''|*[!0-9]*) ;;
            *)
                UPTIME=$_us
                _uc=${_uc#0}
                _now=$((_us * 100 + ${_uc:-0}))
                ;;
        esac
    fi
    if [ -n "$NET_PLAN" ] && [ -n "$_now" ]; then
        IFS='
'
        for _line in $NET_PLAN; do
            _if=${_line%%|*}
            _tail=${_line#*|}
            _var=${_tail%%|*}
            first "$SYS/class/net/$_if/statistics/rx_bytes" > /dev/null
            _rx=$_v
            first "$SYS/class/net/$_if/statistics/tx_bytes" > /dev/null
            _tx=$_v
            case "$_rx" in ''|*[!0-9]*) continue ;; esac
            case "$_tx" in ''|*[!0-9]*) continue ;; esac
            _prx=
            _ptx=
            eval "_prx=\${NET_RX_$_var:-} _ptx=\${NET_TX_$_var:-}"
            if [ -n "$NET_TIME" ] && [ -n "$_prx" ] && [ "$_now" -gt "$NET_TIME" ] && [ "$_rx" -ge "$_prx" ] && [ "$_tx" -ge "$_ptx" ]; then
                _dt=$((_now - NET_TIME))
                add "${_tail#*|},\"name\":\"Download Speed\",\"kind\":\"throughput\",\"value\":$(((_rx - _prx) * 100 / _dt))}"
                add "${_tail#*|},\"name\":\"Upload Speed\",\"kind\":\"throughput\",\"value\":$(((_tx - _ptx) * 100 / _dt))}"
            fi
            eval "NET_RX_$_var=\$_rx NET_TX_$_var=\$_tx"
        done
        IFS=$_old_ifs
        NET_TIME=$_now
    fi
}

# report leaves the report in REPORT. It is not printed for a $(...): that
# runs in a subshell, where the counters kept for the next report (the
# processor's, the network's) would be lost, and no report after the first
# would have the load.
report() {
    SENSORS=
    COUNT=0
    _old_ifs=$IFS
    IFS='
'
    for _line in $PLAN; do
        [ "$COUNT" -lt "$MAX_SENSORS" ] || break
        _file=${_line%%|*}
        _tail=${_line#*|}
        _unit=${_tail%%|*}
        _json=${_tail#*|}
        _raw=
        IFS= read -r _raw < "$_file" 2>/dev/null || continue
        # A temperature input with nothing connected reads far below zero.
        case "$_json" in *'"kind":"temperature"') [ "${_raw:-0}" -le -40000 ] 2>/dev/null && continue ;; esac
        _value=$(number "$_raw" "$_unit") || continue
        add "$_json,\"value\":$_value}"
    done
    IFS=$_old_ifs
    system_readings
    # What the computer is: the parts that do not change, and those of now.
    _system=$SYSTEM
    [ -n "$MEM_TOTAL" ] && _system="$_system,\"memory\":$((MEM_TOTAL * 1024))"
    [ -n "$UPTIME" ] && _system="$_system,\"uptime\":$UPTIME"
    [ -n "$ADDRESSES" ] && _system="$_system,\"addresses\":[${ADDRESSES#,}]"
    REPORT="{\"v\":1,\"host\":$HOST_JSON,\"os\":$OS_JSON,\"agent\":\"nanokvm-sensors/$VERSION linux\",\"interval\":$INTERVAL"
    [ -n "$_system" ] && REPORT="$REPORT,\"system\":{${_system#,}}"
    REPORT="$REPORT,\"sensors\":[${SENSORS#,}]}"
}

# ---- the transports -------------------------------------------------------

# limit SECONDS COMMAND...: end a command that does not finish (a write to a
# port nobody reads). timeout(1) when there is one, a watchdog otherwise.
limit() {
    _t=$1
    shift
    if command -v timeout > /dev/null 2>&1; then
        timeout "$_t" "$@"
        return
    fi
    # A background command in non-interactive sh otherwise reads /dev/null.
    if [ -e /proc/self/fd/0 ]; then
        { "$@" <&3 3<&- & } 3<&0
    else
        "$@" </dev/null &
    fi
    _pid=$!
    (sleep "$_t"; kill "$_pid" 2>/dev/null) </dev/null >/dev/null 2>&1 &
    _dog=$!
    wait "$_pid"
    _r=$?
    kill "$_dog" 2>/dev/null
    return $_r
}

# find_tty: the NanoKVM's serial port (a ttyACM of the USB device with its
# IDs), in TTY.
find_tty() {
    TTY=
    [ -n "$PORT" ] && { TTY=$PORT; return 0; }
    for _t in "$SYS"/class/tty/ttyACM*; do
        [ -e "$_t/device" ] || continue
        # The interface's parent is the USB device.
        _d=$(cd -P "$_t/device" 2>/dev/null && cd .. && pwd -P) || continue
        [ "$(first "$_d/idVendor"):$(first "$_d/idProduct")" = "$USB_ID" ] || continue
        TTY=/dev/${_t##*/}
        return 0
    done
    return 1
}

# console_on TTY: a login console has the port (the serial console helper
# set one up): the reports would be typed into its prompt.
console_on() {
    _name=${1##*/}
    if command -v systemctl > /dev/null 2>&1 && systemctl is-active --quiet "serial-getty@$_name.service" 2>/dev/null; then
        return 0
    fi
    grep -qs "^[^#].*$_name" /etc/inittab
}

# send_serial REPORT. Nothing is written to a port nobody reads: the NanoKVM
# says "nanokvm-ready" on the port every second while it reads reports
# (Computer sensors set to USB serial), and a report is written only after
# hearing that. What had arrived before is dropped first, so an old "ready"
# does not count.
send_serial() {
    find_tty || { REASON="no NanoKVM serial port (USB serial is not in its USB composition)"; return 1; }
    [ -c "$TTY" ] || { REASON="$TTY is not a serial port"; return 1; }
    if console_on "$TTY"; then
        REASON="$TTY is this computer's login console"
        return 1
    fi
    # Raw, without waiting for a carrier and without dropping the lines at
    # every close; reads return at once (min 0 time 0).
    limit 5 stty -F "$TTY" raw -echo clocal -hupcl min 0 time 0 2>/dev/null ||
        { REASON="$TTY cannot be set up (not root, or output is stuck on it)"; return 1; }
    dd if="$TTY" bs=4096 count=16 > /dev/null 2>&1
    # Now wait up to 2.5 s for the next "ready".
    stty -F "$TTY" min 0 time 25 2>/dev/null
    case "$(dd if="$TTY" bs=64 count=1 2>/dev/null | tr -cd 'a-z-')" in
        *nanokvm-ready*) ;;
        *)
            REASON="$TTY: the NanoKVM is not reading the port (Computer sensors is not set to USB serial)"
            return 1
            ;;
    esac
    # An empty line first: what a write that was cut left on the wire ends
    # there, and the NanoKVM skips empty lines.
    if printf '\n%s\n' "$1" | limit 5 dd of="$TTY" bs=65536 2>/dev/null; then
        say "sending to $TTY"
        return 0
    fi
    REASON="$TTY: the NanoKVM did not take the report in time"
    return 1
}

# find_url: the NanoKVM on its USB network, in URL. The adapter is known by
# the first four bytes of its address (the NanoKVM gives the computer's side
# 48:da:35:6d). With an IPv4 address on it (DHCP), the NanoKVM is .1 of that
# network. Without one, which is usual on a server that configures no new
# adapter by itself, the agent gives the adapter an address itself: the
# NanoKVM's network is 10.X.Y.0/24 with X and Y the adapter address's last
# two bytes (both come from the same bytes of the chip's id), the NanoKVM is
# .1, its DHCP hands out .100 to .200, and the agent takes .2. That is an
# address on the NanoKVM's own link and nothing else: no route, no DNS, and
# gone with the adapter. A NanoKVM whose USB network prefix was changed
# needs DHCP on the adapter, or --network URL.
find_url() {
    [ -n "$URL_OPTION" ] && { URL=$URL_OPTION; return 0; }
    for _n in "$SYS"/class/net/*; do
        [ -d "$_n" ] || continue
        _mac=$(first "$_n/address")
        case "$_mac" in 48:da:35:6d:*) ;; *) continue ;; esac
        _if=${_n##*/}
        _ip=$(ip -4 -o addr show dev "$_if" 2>/dev/null | sed -n 's/.* inet \([0-9]*\.[0-9]*\.[0-9]*\)\.[0-9]*\/.*/\1/p' | head -n 1)
        if [ -z "$_ip" ]; then
            _a=${_mac#48:da:35:6d:}
            _x=$(printf '%d' "0x${_a%:*}")
            _y=$(printf '%d' "0x${_a#*:}")
            # As usb-network does.
            [ "$_x" -ne "$_y" ] || _x=$((_x + 1))
            [ "$_x" -lt 255 ] || _x=253
            [ "$_y" -lt 255 ] || _y=254
            _ip=10.$_x.$_y
            # Not when the computer already has that network elsewhere.
            if ip -4 route show "$_ip.0/24" 2>/dev/null | grep -q .; then
                REASON="the NanoKVM's network $_ip.0/24 is in use on this computer: configure DHCP on $_if"
                return 1
            fi
            ip addr add "$_ip.2/24" dev "$_if" 2>/dev/null && ip link set dev "$_if" up 2>/dev/null ||
                { REASON="$_if has no address and cannot be given one (not root?)"; return 1; }
        fi
        URL="https://$_ip.1"
        return 0
    done
    REASON="no NanoKVM USB network (it is not in its USB composition)"
    return 1
}

# post PATH TYPE: sends stdin to the NanoKVM at URL. _code is the HTTP status
# ("000" without an answer) and ANSWER the answer's text.
post() {
    # The NanoKVM's certificate is its own; on the USB link the peer is the
    # device at the other end of the cable, so for an address found on that
    # adapter it is not checked. A URL given with --network is checked as
    # usual.
    _insecure=-k
    _nocheck=--no-check-certificate
    [ -n "$URL_OPTION" ] && { _insecure=; _nocheck=; }
    ANSWER=
    if command -v curl > /dev/null 2>&1; then
        _code=$(curl -sS $_insecure -m 5 -w '\n%{http_code}' -H "Content-Type: $2" --data-binary @- "$URL$1" 2>/dev/null)
        ANSWER=${_code%
*}
        _code=${_code##*
}
    elif command -v wget > /dev/null 2>&1; then
        _tmp=$(mktemp) || { REASON="no temporary file"; return 1; }
        cat > "$_tmp"
        if ANSWER=$(wget -q -T 5 $_nocheck --header="Content-Type: $2" --post-file="$_tmp" -O - "$URL$1" 2>/dev/null); then
            _code=204
        else
            _code=000
        fi
        rm -f "$_tmp"
    else
        REASON="neither curl nor wget for the USB network"
        return 1
    fi
}

send_network() {
    find_url || return 1
    post /api/host-sensors application/json <<EOF || return 1
$1
EOF
    case "$_code" in
        2*) say "sending to $URL"; wanted_logs; return 0 ;;
        403) REASON="$URL: refused (Computer sensors is not set to USB network)" ;;
        000) REASON="$URL: no answer" ;;
        *) REASON="$URL: HTTP $_code" ;;
    esac
    return 1
}

# ---- the computer's log ----------------------------------------------------

# The NanoKVM says in its answers over the USB network whether it wants this
# computer's log: "logs LEVEL CURSOR", with the least important level (0 to 7)
# and the place in the journal after which to go on, empty at first. Without
# that nothing is read.
LOG_LEVEL=
LOG_CURSOR=
LOG_STATE=
LOG_SENT=0
# What one request takes, and what the journal may be ahead before the oldest
# is left out.
LOG_LINES=200
LOG_NEWEST=500
LOG_BACKLOG=2000

# wanted_logs: takes what the last answer asks for.
wanted_logs() {
    LOG_LEVEL=
    LOG_CURSOR=
    case "$ANSWER" in 'logs '[0-7]' '*) ;; *) return 1 ;; esac
    LOG_LEVEL=${ANSWER#logs }
    LOG_LEVEL=${LOG_LEVEL%%
*}
    LOG_CURSOR=${LOG_LEVEL#* }
    LOG_LEVEL=${LOG_LEVEL%% *}
    # Echo the requested place even after a change of OS. Only a journal
    # cursor can tell journalctl where to start.
    case "$LOG_CURSOR" in *[![:graph:]]*|*'"'*|*'\'*) LOG_LEVEL=; return 1 ;; esac
    LOG_AFTER=$LOG_CURSOR
    case "$LOG_CURSOR" in *[!0-9a-z=\;]*) LOG_CURSOR= ;; s=*\;i=*) ;; *) LOG_CURSOR= ;; esac
}

# journal FIELDS ARGUMENT...: the entries the NanoKVM wants, a line of JSON each.
journal() {
    _fields=$1
    shift
    limit 20 journalctl -q --no-pager --all -p "$LOG_LEVEL" -o json --output-fields="$_fields" "$@" 2>/dev/null
}

# last_cursor: the cursor of the last line of stdin.
last_cursor() {
    sed -n '$s/.*"__CURSOR" *: *"\([^"]*\)".*/\1/p'
}

# send_logs: what the journal has for the NanoKVM since its cursor; at first
# the last day's newest entries. Some requests at most, for the reports to go
# on; the rest follows after the next one.
send_logs() {
    _count=0
    for _round in 1 2 3 4 5; do
        [ -n "$LOG_LEVEL" ] || return 0
        _now=$(date +%s)
        _end=
        # Once a minute the NanoKVM hears that the log is followed, also when
        # there is nothing new. It then goes on where the journal ends now.
        _due=
        if [ -z "$LOG_CURSOR$LOG_STATE" ] || [ $((_now - LOG_SENT)) -ge 60 ] || [ "$_now" -lt "$LOG_SENT" ]; then
            _due=1
            # Not everything is shown to others than root.
            LOG_STATE=
            [ "$(id -u)" = 0 ] || LOG_STATE=limited
            # An old journalctl does not know all options.
            _end=$(limit 20 journalctl -q --no-pager -n 1 -o json --output-fields=PRIORITY 2>/dev/null) || LOG_STATE=unavailable
            _end=$(printf '%s\n' "$_end" | last_cursor)
        fi
        _skipped=0
        _lines=
        if [ "$LOG_STATE" != unavailable ]; then
            _place="--after-cursor=$LOG_CURSOR"
            _most=$LOG_BACKLOG
            [ -n "$LOG_CURSOR" ] || { _place=--since=-24h; _most=$LOG_NEWEST; }
            # Much at once, or the first look: is it too much?
            _behind=
            if [ -z "$LOG_CURSOR" ] || [ "$_count" -ge 150 ]; then
                _behind=$(journal PRIORITY "$_place" | LC_ALL=C awk -v keep="$LOG_NEWEST" -v most="$_most" '
                    { c[NR % (keep + 1)] = $0 }
                    END { if (NR > most) print NR - keep, c[(NR - keep) % (keep + 1)] }')
            fi
            if [ -n "$_behind" ]; then
                [ -n "$LOG_CURSOR" ] && _skipped=${_behind%% *}
                _place="--after-cursor=$(printf '%s\n' "$_behind" | last_cursor)"
            fi
            # An entry too long for a request goes without its text.
            _lines=$(journal MESSAGE,PRIORITY,SYSLOG_IDENTIFIER,_COMM,_HOSTNAME "$_place" | LC_ALL=C awk -v most="$LOG_LINES" '
                length($0) > 400000 {
                    match($0, /"__CURSOR" *: *"[^"]*"/)
                    $0 = "{" substr($0, RSTART, RLENGTH) ",\"MESSAGE\":\"(an entry of " length($0) " bytes)\"}"
                }
                { size += length($0) + 1; if (NR > most || size > 900000) exit; print }')
            _count=0
            [ -n "$_lines" ] && _count=$(printf '%s\n' "$_lines" | wc -l)
        fi
        [ -n "$_lines$_due" ] || return 0
        LOG_SENT=$_now
        post /api/host-logs application/x-ndjson <<EOF || return 0
{"after":"$LOG_AFTER","cursor":"$_end","state":"$LOG_STATE","skipped":$_skipped}${_lines:+
$_lines}
EOF
        wanted_logs
        [ "$_count" -ge 150 ] || return 0
        sleep 1
    done
}

send() {
    LOG_LEVEL=
    case "$TRANSPORT" in
        # A reader that is gone ends the agent.
        print) printf '%s\n' "$1" || exit 0 ;;
        serial) send_serial "$1" || say "$REASON" ;;
        network) send_network "$1" || say "$REASON" ;;
        *)
            send_serial "$1" && return
            _first=$REASON
            send_network "$1" || say "$_first; $REASON"
            ;;
    esac
}

run() {
    HOST_JSON=$(json "$(hostname 2>/dev/null || first "$PROC/sys/kernel/hostname")")
    _os=$(. /etc/os-release 2>/dev/null && printf '%s' "$PRETTY_NAME")
    OS_JSON=$(json "${_os:-Linux} $(first "$PROC/sys/kernel/osrelease")")
    ARCH=$(uname -m 2>/dev/null)
    plan
    if [ -n "$ONCE" ]; then
        # The load needs two looks at the processor's counters.
        system_readings
        sleep 1
        report
        printf '%s\n' "$REPORT"
        return
    fi
    say "started, version $VERSION"
    trap 'exit 0' INT TERM
    _cycle=0
    while :; do
        report
        send "$REPORT"
        # The log does not wait for a report when those are far apart.
        _left=$INTERVAL
        while :; do
            send_logs
            _step=$_left
            [ -n "$LOG_LEVEL" ] && [ "$_step" -gt 5 ] && _step=5
            sleep "$_step" &
            wait $!
            _left=$((_left - _step))
            [ "$_left" -gt 0 ] || break
        done
        _cycle=$((_cycle + 1))
        [ $((_cycle * INTERVAL % 60)) -lt "$INTERVAL" ] && plan
    done
}

# ---- start with the system ------------------------------------------------

need_root() {
    [ "$(id -u)" = 0 ] || die "$1 needs root"
}

installed_version() {
    [ -f "$BIN" ] && sed -n 's/^VERSION=//p' "$BIN" | head -n 1
}

# newer A B: version A is newer than B (numbers separated by dots).
newer() {
    [ "$1" != "$2" ] && [ "$(printf '%s\n%s\n' "$1" "$2" | sort -t. -k1,1n -k2,2n -k3,3n | tail -n 1)" = "$1" ]
}

# load_drivers: the board's fans and voltages show only when the kernel
# driver of its sensor chip is loaded, and many systems load none by
# themselves. Each driver of SENSOR_MODULES is tried the plain way (no
# forcing of an id or of a resource the firmware reserves); modprobe fails
# for a chip that is not there and nothing stays loaded. Those that loaded
# are written to MODULES_CONF for the next boots.
load_drivers() {
    command -v modprobe > /dev/null 2>&1 || { echo "No modprobe here: sensor drivers are not loaded."; return; }
    _kept=
    for _m in $SENSOR_MODULES; do
        if [ -d "$SYS/module/$_m" ]; then
            # Loaded already, by the system or an earlier setup.
            grep -qsx "$_m" "$MODULES_CONF" && _kept="$_kept $_m"
            continue
        fi
        if modprobe -q "$_m" 2>/dev/null && [ -d "$SYS/module/$_m" ]; then
            _kept="$_kept $_m"
            echo "Sensor driver $_m: loaded."
        fi
    done
    if [ -n "$_kept" ]; then
        mkdir -p "${MODULES_CONF%/*}"
        {
            echo "# Sensor drivers loaded by nanokvm-sensors (removed by its uninstall)."
            for _m in $_kept; do echo "$_m"; done
        } > "$MODULES_CONF"
    else
        echo "No further sensor driver found a chip here."
    fi
}

install_agent() {
    need_root install
    [ -n "$DRIVERS" ] && load_drivers
    command -v systemctl > /dev/null 2>&1 && [ -d /run/systemd/system ] ||
        die "no systemd here: copy this script somewhere and start \"sh nanokvm-sensors run\" from your init system"
    # The copy runs from the disk of this computer: the helper disk is
    # read-only and goes away with the NanoKVM's USB composition.
    mkdir -p "${BIN%/*}"
    cp "$0" "$BIN.new" && chmod 0755 "$BIN.new" && mv "$BIN.new" "$BIN" || die "cannot write $BIN"
    cat > "$UNIT" <<EOF
[Unit]
Description=NanoKVM computer sensors agent (sends this computer's sensors to the NanoKVM plugged into it)
Documentation=https://github.com/dormancygrace/NanoKVM-OS/blob/main/docs/HOST-SENSORS.md

[Service]
ExecStart=/bin/sh $BIN run $AGENT_OPTIONS
Restart=always
RestartSec=5

[Install]
WantedBy=multi-user.target
EOF
    systemctl daemon-reload
    systemctl enable --now nanokvm-sensors.service > /dev/null 2>&1 || die "the service did not start: systemctl status nanokvm-sensors"
    systemctl restart nanokvm-sensors.service
    echo "nanokvm-sensors $VERSION is installed and running (systemctl status nanokvm-sensors)."
    echo "Its readings: NanoKVM > Settings > Computer > Computer sensors."
}

uninstall_agent() {
    need_root uninstall
    if command -v systemctl > /dev/null 2>&1; then
        systemctl disable --now nanokvm-sensors.service > /dev/null 2>&1
    fi
    rm -f "$UNIT" "$BIN"
    if [ -f "$MODULES_CONF" ]; then
        # The drivers stay loaded until the next boot; they are only not
        # loaded again.
        rm -f "$MODULES_CONF"
        echo "The sensor drivers the setup loaded are no longer loaded at boot."
    fi
    command -v systemctl > /dev/null 2>&1 && systemctl daemon-reload
    echo "nanokvm-sensors is removed."
}

status() {
    _have=$(installed_version)
    echo "This script: nanokvm-sensors $VERSION"
    echo "Installed: ${_have:-none}"
    if command -v systemctl > /dev/null 2>&1; then
        echo "Service: $(systemctl is-active nanokvm-sensors.service 2>/dev/null)"
    fi
    _loaded=
    for _m in $SENSOR_MODULES; do [ -d "$SYS/module/$_m" ] && _loaded="$_loaded $_m"; done
    echo "Sensor drivers loaded:${_loaded:- none of $SENSOR_MODULES}"
    if find_tty; then
        if console_on "$TTY"; then _note=" (this computer's login console: not used for sensors)"; else _note=; fi
        echo "NanoKVM serial port: $TTY$_note"
    else
        echo "NanoKVM serial port: none"
    fi
    # Only a look: status does not configure the adapter.
    _net=none
    for _n in "$SYS"/class/net/*; do
        [ -d "$_n" ] || continue
        case "$(first "$_n/address")" in 48:da:35:6d:*) _net="adapter ${_n##*/}" ;; esac
    done
    echo "NanoKVM USB network: $_net"
}

# ask_drivers: in the interactive setup, as the Windows setup offers its
# driver.
ask_drivers() {
    printf 'Load the sensor drivers for the board and the drives (%s)? [Y/n] ' "$SENSOR_MODULES"
    read -r _answer || return 0
    case "$_answer" in ''|y|Y|yes) DRIVERS=1 ;; esac
}

# setup: run without arguments in a terminal: what the Windows agent's
# window does on a double click.
setup() {
    status
    _have=$(installed_version)
    echo
    if [ -z "$_have" ]; then
        printf 'Install nanokvm-sensors %s? [Y/n] ' "$VERSION"
        read -r _answer || exit 0
        case "$_answer" in ''|y|Y|yes) ask_drivers; install_agent ;; esac
    elif newer "$VERSION" "$_have"; then
        printf '[U]pdate to %s, [r]emove, or [q]uit? ' "$VERSION"
        read -r _answer || exit 0
        case "$_answer" in ''|u|U) ask_drivers; install_agent ;; r|R) uninstall_agent ;; esac
    else
        printf '[R]emove, or [q]uit? '
        read -r _answer || exit 0
        case "$_answer" in r|R) uninstall_agent ;; esac
    fi
}

# ---- the command line -----------------------------------------------------

COMMAND=
TRANSPORT=auto
PORT=
URL_OPTION=
USB_ID=3346:1009
INTERVAL=5
ONCE=
DRIVERS=
AGENT_OPTIONS=
[ $# -eq 0 ] && COMMAND=setup
while [ $# -gt 0 ]; do
    case "$1" in
        install|uninstall|run|status|setup) COMMAND=$1 ;;
        print) TRANSPORT=print; COMMAND=run ;;
        --once) ONCE=1; COMMAND=run ;;
        --drivers) DRIVERS=1 ;;
        --version) echo "$VERSION"; exit 0 ;;
        -h|--help) usage; exit 0 ;;
        --serial)
            TRANSPORT=serial
            AGENT_OPTIONS="$AGENT_OPTIONS --serial"
            case "${2:-}" in /dev/*) PORT=$2; AGENT_OPTIONS="$AGENT_OPTIONS $2"; shift ;; esac
            ;;
        --network)
            TRANSPORT=network
            AGENT_OPTIONS="$AGENT_OPTIONS --network"
            case "${2:-}" in http://*|https://*) URL_OPTION=${2%/}; AGENT_OPTIONS="$AGENT_OPTIONS $2"; shift ;; esac
            ;;
        --usb-id)
            case "${2:-}" in [0-9a-fA-F][0-9a-fA-F][0-9a-fA-F][0-9a-fA-F]:[0-9a-fA-F][0-9a-fA-F][0-9a-fA-F][0-9a-fA-F]) ;; *) die "--usb-id needs VID:PID, four hex digits each" ;; esac
            USB_ID=$(printf '%s' "$2" | tr 'A-F' 'a-f')
            AGENT_OPTIONS="$AGENT_OPTIONS --usb-id $USB_ID"
            shift
            ;;
        --interval)
            case "${2:-}" in ''|*[!0-9]*) die "--interval needs 1 to 3600 seconds" ;; esac
            [ "$2" -ge 1 ] && [ "$2" -le 3600 ] || die "--interval needs 1 to 3600 seconds"
            INTERVAL=$2
            AGENT_OPTIONS="$AGENT_OPTIONS --interval $2"
            shift
            ;;
        *) die "unknown argument $1 (see --help)" ;;
    esac
    shift
done

case "${COMMAND:-run}" in
    setup)
        [ -t 0 ] || { usage; exit 0; }
        need_root "setting the agent up"
        setup
        ;;
    install) install_agent ;;
    uninstall) uninstall_agent ;;
    status) status ;;
    run) run ;;
esac
