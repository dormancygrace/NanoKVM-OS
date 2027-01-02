# The RV1106's one Cortex-A7 for nanokvm-llvm: Armv7-A with NEON and VFPv4,
# Thumb-2 and the hard-float ABI of Alpine's armv7.
userspace_target=(--target=armv7-alpine-linux-musleabihf -mcpu=cortex-a7 -mfpu=neon-vfpv4)
