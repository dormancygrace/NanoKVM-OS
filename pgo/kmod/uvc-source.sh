# shellcheck shell=bash
# pgo/kmod/uvc-source.sh, sourced by platform/build.sh (modules) and pgo/build-kmods.sh: the USB webcam function
# (usb_f_uvc) as an external module, from the kernel's patched sources, to take its execution profile. The kernel
# keeps CONFIG_USB_F_UVC=m, which exports the symbols it uses; its own usb_f_uvc.ko is left out of the image.
#   uvc_source KERNEL_SOURCE DIR
uvc_source() {
    local from=$1/drivers/usb/gadget/function
    mkdir -p "$2"
    cp "$from"/f_uvc.[ch] "$from"/u_uvc.h "$from"/uvc.h "$from"/uvc_configfs.[ch] "$from"/uvc_queue.[ch] \
        "$from"/uvc_v4l2.[ch] "$from"/uvc_video.[ch] "$from"/uvc_trace.[ch] "$2/" || return 1
    # The kernel's Makefile rules for it (drivers/usb/gadget/function/Makefile).
    cat > "$2/Makefile" <<'EOF'
usb_f_uvc-y := f_uvc.o uvc_queue.o uvc_v4l2.o uvc_video.o uvc_configfs.o
ifneq ($(CONFIG_TRACING),)
CFLAGS_uvc_trace.o := -I$(src)
usb_f_uvc-y += uvc_trace.o
endif
obj-m += usb_f_uvc.o
EOF
}

# The USB camera driver (uvcvideo: a camera on the NanoKVM's USB in host mode) the same way, from
# drivers/media/usb/uvc. The kernel keeps CONFIG_USB_VIDEO_CLASS=m; its own uvcvideo.ko is left out of the image.
#   uvcvideo_source KERNEL_SOURCE DIR
uvcvideo_source() {
    local from=$1/drivers/media/usb/uvc
    mkdir -p "$2"
    cp "$from"/*.[ch] "$2/" || return 1
    # The kernel's Makefile rules for it (drivers/media/usb/uvc/Makefile; CONFIG_MEDIA_CONTROLLER=y adds uvc_entity.o).
    cat > "$2/Makefile" <<'MK'
uvcvideo-y := uvc_driver.o uvc_queue.o uvc_v4l2.o uvc_video.o uvc_ctrl.o uvc_status.o uvc_isight.o uvc_debugfs.o \
	uvc_metadata.o
ifeq ($(CONFIG_MEDIA_CONTROLLER),y)
uvcvideo-y += uvc_entity.o
endif
obj-m += uvcvideo.o
MK
}
