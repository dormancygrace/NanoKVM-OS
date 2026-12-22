# The nanokvm-llvm profile of the Pro's two Cortex-A53 cores: Armv8.0-A with
# NEON and CRC32, without the AES and SHA instructions they lack, and the
# measured schedule.
userspace_target=(--target=aarch64-alpine-linux-musl -mcpu=ax630c)
