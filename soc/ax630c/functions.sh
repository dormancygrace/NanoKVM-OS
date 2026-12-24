# shellcheck shell=bash
# Sourced by the build scripts, which set out: the functions of platform/build.sh on the pins of the Pro, and dl,
# where fetch puts the verified sources. scripts/components.py gives a component only the functions and pins it
# declares.
repo=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
export NK_LOCKS="platform/sources.lock soc/ax630c/sources.lock"
dl=${NK_GIT_DOWNLOADS:-$out/downloads}
if [ -n "${NK_FUNCTIONS:-}" ]; then
    source "$NK_FUNCTIONS"
else
    eval "$(bash "$repo/platform/build.sh" -o "$out" component-functions)"
fi
lock_files
# The archive of a pin.
archive() {
    local url
    read -r _ url _ <<< "$(lock "$1")"
    echo "$dl/${url##*/}"
}
