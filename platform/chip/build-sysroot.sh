#!/bin/bash
# An Alpine root of the chip's architecture with packages of its alpine.sh, to build against.
#   build-sysroot.sh CHIP boot|server ROOT      install them in ROOT
#   build-sysroot.sh CHIP boot|server           print the versions that would be installed: Alpine updates its
#                                               packages, so they are part of the component's key (components.toml)
# apk.static comes from PATH, the keys from its directory (skeleton.sh).
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
chip=$1
arch=$(sed -n 's/^arch = "\(.*\)"$/\1/p' "$repo/soc/$chip/chip.toml")
source "$repo/soc/$chip/alpine.sh"
declare -n packages=${2}_packages
root=${3:-}
# apk refuses --usermode to root, which needs none.
usermode=(--usermode)
[ "$(id -u)" != 0 ] || usermode=()
apk=(apk.static --arch "$arch" "${usermode[@]}" --no-scripts --no-cache -X "$alpine_repo/main" -X "$alpine_repo/community"
    --keys-dir "$(dirname "$(command -v apk.static)")/../keys")
if [ -z "$root" ]; then
    root=$(mktemp -d)
    trap 'rm -rf "$root"' EXIT
    "${apk[@]}" --root "$root" --initdb add >&2
    "${apk[@]}" --root "$root" --simulate add "${packages[@]}" | grep Installing
    exit
fi
"${apk[@]}" --root "$root" --initdb add "${packages[@]}"
