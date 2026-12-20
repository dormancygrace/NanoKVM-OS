# Both AX630C cores have NEON and CRC32. Clang's Cortex-A53 defaults also
# enable the optional AES and SHA instructions, which trap on the Pro.
userspace_target=(--target=aarch64-alpine-linux-musl -mcpu=cortex-a53+nocrypto)
