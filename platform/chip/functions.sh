# shellcheck shell=bash
# Sourced by the scripts here with the chip in chip and its output in out: the functions of platform/build.sh on the
# pins of that chip, its settings (soc/<chip>/build.conf), and dl, where fetch puts the verified sources.
# scripts/components.py gives a component only the functions, pins and lines it declares.
repo=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
export NK_LOCKS="platform/sources.lock soc/$chip/sources.lock"
dl=${NK_GIT_DOWNLOADS:-$out/downloads}
if [ -n "${NK_FUNCTIONS:-}" ]; then
    source "$NK_FUNCTIONS"
else
    eval "$(bash "$repo/platform/build.sh" -o "$out" component-functions)"
fi
lock_files
# Not there when a component needs none of it.
[ ! -f "$repo/soc/$chip/build.conf" ] || source "$repo/soc/$chip/build.conf"
# The archive of a pin.
archive() {
    local url
    read -r _ url _ <<< "$(lock "$1")"
    echo "$dl/${url##*/}"
}
