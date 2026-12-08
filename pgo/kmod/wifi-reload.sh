#!/bin/sh
# wifi-reload.sh DIR|installed [GATEWAY]: on the device, replace the loaded Wi-Fi driver (aic8800_bsp, aic8800_fdrv)
# by DIR/aic8800_bsp.ko and DIR/aic8800_fdrv.ko (or by the installed modules) and bring Wi-Fi back. Run detached
# (setsid, output to a file): the connection that started it goes down with the driver. When GATEWAY (default the
# current default route) does not answer within 60 s, the installed modules are loaded again, so a stand reachable
# only over Wi-Fi comes back on its own. Prints "reload: ok" or "reload: reverted" last.
set -u
dir=$1
gw=${2:-$(ip -4 route show default | awk '{print $3; exit}')}
wifi=/etc/init.d/S30wifi
opts=$(sed -n 's/^options aic8800_fdrv //p' /etc/modprobe.d/*.conf 2>/dev/null | head -1)
swap() {  # DIR|installed
    $wifi stop
    rmmod aic8800_fdrv 2>/dev/null; rmmod aic8800_bsp 2>/dev/null
    if [ "$1" = installed ]; then
        modprobe aic8800_fdrv
    else
        # shellcheck disable=SC2086 # the options are words
        insmod "$1/aic8800_bsp.ko" && insmod "$1/aic8800_fdrv.ko" $opts
    fi
    $wifi start
}
up() {
    i=0
    while [ $i -lt 60 ]; do
        ping -c1 -W1 "$gw" >/dev/null 2>&1 && return 0
        i=$((i + 1)); sleep 1
    done
    return 1
}
echo "reload: $dir (gateway $gw, options $opts) at $(date)"
swap "$dir"
if up; then echo "reload: ok"; exit 0; fi
echo "reload: no answer from $gw, loading the installed modules"
swap installed
up; echo "reload: reverted"
exit 1
