#!/bin/sh
# pgo/kmod/uvcvideo-reload.sh MODULE|installed: the USB camera driver (uvcvideo) replaced by MODULE, or the installed
# one put back. The application holds the camera, so it is stopped while the driver changes (the recorder starts it
# again); the camera on the USB host port binds to the new driver. Prints "uvcvideo: ok" when a camera is bound.
what=$1
rc-service nanokvm-app stop >/dev/null 2>&1
if [ -d /sys/module/uvcvideo ] && ! rmmod uvcvideo; then
    echo "uvcvideo: the installed driver could not be unloaded"
    exit 1
fi
if [ "$what" = installed ]; then
    modprobe uvcvideo
else
    # Its dependencies are those of the installed module (uvc, videobuf2), loaded with it.
    for m in $(modinfo -F depends uvcvideo | tr , ' '); do modprobe "$m" || exit 1; done
    insmod "$what" || { modprobe uvcvideo; echo "uvcvideo: $what not loaded; the installed one is back"; exit 1; }
fi
# A bound camera interface is a link named like 1-1:1.0 in the driver's directory.
bound() { for f in /sys/bus/usb/drivers/uvcvideo/*:*; do [ -e "$f" ] && return 0; done; return 1; }
i=0
while [ $i -lt 40 ] && ! bound; do sleep 0.25; i=$((i + 1)); done
if bound; then echo "uvcvideo: ok"; else echo "uvcvideo: no camera bound"; fi
