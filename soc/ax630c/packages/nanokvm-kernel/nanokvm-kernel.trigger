#!/bin/sh
# Install the boot images in slot B for the next restart (../../update.md). An
# image build has no running system.
[ -f /run/openrc/softlevel ] || exit 0
exec /usr/libexec/nanokvm/activate-kernel
