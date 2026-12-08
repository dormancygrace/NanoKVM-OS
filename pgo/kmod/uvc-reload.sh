#!/bin/sh
# uvc-reload.sh MODULE.ko|installed: on the device, replace the USB webcam function's module (usb_f_uvc) and compose
# USB again. The gadget is stopped, the webcam function uvc.0 is taken apart in configfs (S03usbdev keeps it when the
# webcam is turned off, and while it exists the module stays loaded), the module is unloaded and the given one (or
# the installed one) loaded, then S03usbdev starts USB from the flags (with usb.webcam: the function again, on the new
# module). Prints "uvc: ok" last when the module is the one asked for and, with usb.webcam, the webcam is attached.
set -u
g=/sys/kernel/config/usb_gadget/g0
f=$g/functions/uvc.0
/etc/init.d/S03usbdev stop || echo "uvc: USB stop failed"
if [ -d "$f" ]; then
    rm -f "$g/configs/c.1/uvc.0"
    # Links first (class links hold copies of the descriptors), then the directories made in it, deepest first;
    # the kernel's own groups refuse rmdir and go with the function.
    find "$f" -type l -exec rm {} + 2>/dev/null
    find "$f" -mindepth 1 -depth -type d -exec rmdir {} \; 2>/dev/null
    rmdir "$f" || { echo "uvc: functions/uvc.0 could not be removed"; exit 1; }
fi
if [ -d /sys/module/usb_f_uvc ]; then
    rmmod usb_f_uvc || { echo "uvc: usb_f_uvc is in use"; exit 1; }
fi
if [ "$1" = installed ]; then
    modprobe usb_f_uvc || exit 1
else
    # Its dependencies from the installed module's.
    for m in $(modinfo -F depends usb_f_uvc | tr , ' '); do modprobe "$m" || exit 1; done
    insmod "$1" || exit 1
fi
/etc/init.d/S03usbdev start || { echo "uvc: USB start failed"; exit 1; }
if [ -e /etc/kvm/usb/usb.webcam ] && [ ! -e /run/nkos-uvc/ready ]; then
    echo "uvc: the webcam did not attach"; exit 1
fi
echo "uvc: ok"
