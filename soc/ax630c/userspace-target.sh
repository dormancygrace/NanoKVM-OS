# Both AX630C cores have NEON and CRC32. Clang's Cortex-A53 defaults also
# enable the optional AES and SHA instructions, which trap on the Pro.
userspace_target=(--target=aarch64-alpine-linux-musl -mcpu=cortex-a53+nocrypto)

# Use the board schedule when the compiler includes the NanoKVM profile.
# Older SDKs target the same ISA with generic Cortex-A53 scheduling.
if clang --target=aarch64-alpine-linux-musl -mcpu=ax630c -c -x c /dev/null -o /dev/null 2>/dev/null; then
    userspace_target=(--target=aarch64-alpine-linux-musl -mcpu=ax630c)
fi
