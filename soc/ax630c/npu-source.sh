# shellcheck shell=bash
# Sourced after platform/chip/functions.sh: the driver and the runtime of one release, for both sides of the NPU ABI, in OUT/npu.
fetch axera-npu
mkdir -p "$out/npu"
tar -xzf "$(archive axera-npu)" -C "$out/npu" --strip-components=1
