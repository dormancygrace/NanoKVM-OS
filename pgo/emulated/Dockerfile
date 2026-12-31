# The emulated NanoKVM (pgo/README.md, "Without a device"): Alpine for the chip's architecture, ALPINE the firmware's
# release (pgo/emulated/record takes it from scripts/build-alpine-packages.sh).
ARG ALPINE
FROM alpine:${ALPINE}
RUN apk add --no-cache alsa-lib curl ffmpeg-libavcodec iproute2-minimal iputils-ping libstdc++ mount openssl tar umount
COPY rc-service /usr/local/sbin/rc-service
