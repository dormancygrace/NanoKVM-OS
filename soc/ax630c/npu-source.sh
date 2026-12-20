# Fetch the same driver and runtime for both sides of the NPU ABI.
# The caller supplies here (soc/ax630c) and out (its build directory).
read -r _ npu_url npu_sha < <(grep '^axera-npu ' "$here/sources.lock")
npu_archive="$out/downloads/${npu_url##*/}"
mkdir -p "$out/downloads" "$out/npu"
[ -f "$npu_archive" ] || curl -fL --retry 3 -o "$npu_archive" "$npu_url"
echo "$npu_sha  $npu_archive" | sha256sum -c --quiet || exit 1
tar -xzf "$npu_archive" -C "$out/npu" --strip-components=1
