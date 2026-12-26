#!/bin/sh
set -eu
# Image assembly has no live boot partition or running OpenRC system.
[ -f /run/openrc/softlevel ] || exit 0
# A release up to 5.4.0 does not have the tool.
[ -x /usr/sbin/nkos-safe-update ] || exec /usr/libexec/nanokvm/activate-kernel
exec /usr/sbin/nkos-safe-update kernel
