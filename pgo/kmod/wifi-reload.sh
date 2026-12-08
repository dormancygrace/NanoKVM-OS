#!/bin/sh
# wifi-reload.sh DIR|installed [GATEWAY]: on the device, replace the loaded Wi-Fi driver (aic8800_bsp, aic8800_fdrv)
# by DIR/aic8800_bsp.ko and DIR/aic8800_fdrv.ko (or by the installed modules) and bring Wi-Fi back. Run detached
# (setsid, output to a file): the connection that started it goes down with the driver. The Bluetooth module on the
# driver (aic8800_btsdio) is unloaded first and loaded again after, as S30wifi does. Every unload and load is
# checked: the modules asked for are the ones loaded, or the swap failed. When the swap fails, or GATEWAY (default
# the current default route) does not answer within 60 s, the installed modules are loaded again, so a stand
# reachable only over Wi-Fi comes back on its own. Prints one of these last:
#   reload: ok               the modules asked for are loaded and the gateway answers
#   reload: reverted         they were not (the reason is above); the installed modules are back and work
#   reload: rollback failed  and the installed modules could not be brought back either
set -u
dir=$1
gw=${2:-$(ip -4 route show default | awk '{print $3; exit}')}
wifi=/etc/init.d/S30wifi
opts=$(sed -n 's/^options aic8800_fdrv //p' /etc/modprobe.d/*.conf 2>/dev/null | head -1)
bt=
[ ! -d /sys/module/aic8800_btsdio ] || bt=1

unload() {  # MODULE: gone afterwards, or fail
    [ -d "/sys/module/$1" ] || return 0
    rmmod "$1" || { echo "reload: rmmod $1 failed"; return 1; }
    [ ! -d "/sys/module/$1" ] || { echo "reload: $1 still loaded"; return 1; }
}

swap() {  # DIR|installed
    $wifi stop || { echo "reload: Wi-Fi stop failed"; return 1; }
    unload aic8800_btsdio && unload aic8800_fdrv && unload aic8800_bsp || return 1
    if [ "$1" = installed ]; then
        modprobe aic8800_fdrv || { echo "reload: modprobe aic8800_fdrv failed"; return 1; }
    else
        insmod "$1/aic8800_bsp.ko" || { echo "reload: insmod aic8800_bsp failed"; return 1; }
        # shellcheck disable=SC2086 # the options are words
        insmod "$1/aic8800_fdrv.ko" $opts || { echo "reload: insmod aic8800_fdrv failed"; return 1; }
    fi
    [ -d /sys/module/aic8800_bsp ] && [ -d /sys/module/aic8800_fdrv ] || { echo "reload: driver not loaded"; return 1; }
    $wifi start || { echo "reload: Wi-Fi start failed"; return 1; }
    if [ -n "$bt" ]; then
        modprobe aic8800_btsdio && [ -d /sys/module/aic8800_btsdio ] || {
            echo "reload: aic8800_btsdio not loaded again"; return 1;
        }
    fi
}

up() {
    i=0
    while [ $i -lt 60 ]; do
        ping -c1 -W1 "$gw" >/dev/null 2>&1 && return 0
        i=$((i + 1)); sleep 1
    done
    echo "reload: no answer from $gw"
    return 1
}

echo "reload: $dir (gateway $gw, options $opts, bluetooth ${bt:-off}) at $(date)"
if swap "$dir" && up; then
    echo "reload: ok"
    exit 0
fi
[ "$dir" = installed ] || echo "reload: loading the installed modules"
if swap installed && up; then
    [ "$dir" = installed ] && { echo "reload: ok"; exit 0; }
    echo "reload: reverted"
    exit 1
fi
echo "reload: rollback failed"
exit 2
