#!/bin/sh
# One-time opt-in for the original 5.0.0-beta, whose updater predates the
# separate 5.x feeds. Run on the device with major-world.sh beside this file.
set -eu
die() { echo "$*" >&2; exit 1; }

dir=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
[ "$(id -u)" = 0 ] || die 'Run this migration as root.'
release=$(awk '$0 == "P:nanokvm-release" { rel=1; next } rel && /^V:/ { print substr($0,3); exit } /^$/ {rel=0}' /lib/apk/db/installed)
case $release in
    5.0.0_beta-r0) ;;
    *) die "This migration only applies to NanoKVM OS 5.0.0-beta (found $release)." ;;
esac
state=/kvmapp/.os-update
[ ! -L "$state" ] || die 'Unexpected update state directory.'
[ -d "$state" ] || mkdir -m 0700 "$state"
[ ! -L "$state/lock" ] || die 'Unexpected update lock.'
exec 9>>"$state/lock"
flock -n 9 || die 'Another NanoKVM update is running.'
# Package hooks may restart daemons. Keep the update lock in this shell only.
apk() { command apk "$@" 9>&-; }
[ ! -e /var/lib/nanokvm-recovery/pending.json ] && [ ! -e /run/nkos-standby/armed ] || die 'Finish the pending recovery or shutdown first.'

base=https://dormancygrace.github.io/NanoKVM-OS
arch=v3.24/riscv64
target=$base/stable/alpine/$arch/Packages.adb
repositories=/etc/apk/repositories
[ -f "$repositories" ] && [ ! -L "$repositories" ] || die 'Expected a regular /etc/apk/repositories.'
staged=$(mktemp "$repositories.XXXXXX")
trap 'rm -f "$staged"' EXIT
# Accept exactly one old official OS source, or the selected source on retry.
# Keep Alpine, comments, mirrors unrelated to NanoKVM and the add-on feed.
awk -v base="$base" -v target="$target" -v arch="$arch" '
{
    url=$0; sub(/^[[:space:]]+/, "", url); sub(/[[:space:]]+$/, "", url)
    sub(/\/$/, "", url); sub(/\/Packages\.adb$/, "", url)
    if (url==base "/alpine/" arch || url==base "/beta/alpine/" arch || url==base "/stable/alpine/" arch) {
        print target; n++
    } else {
        if (url !~ /^#/ && index(tolower(url), "nanokvm") && url!=base "/addons/" arch) bad=1
        print
    }
}
END { if (bad || n != 1) exit 1 }' "$repositories" > "$staged" || die 'Expected one official NanoKVM OS repository. Review the custom repository configuration.'
for list in /etc/apk/repositories.d/*.list /lib/apk/repositories.d/*.list; do
    [ -f "$list" ] || continue
    awk -v addon="$base/addons/$arch" '
    { sub(/^[[:space:]]+/, ""); sub(/[[:space:]]+$/, ""); sub(/\/$/, ""); sub(/\/Packages\.adb$/, "") }
    !/^#/ && index(tolower($0), "nanokvm") && $0!=addon { exit 1 }' "$list" || die "Unexpected NanoKVM repository in $list."
done

# Query only the new signed index. A missing/incomplete deployment leaves
# both the configured feed and the installed package selections untouched.
core='nanokvm nanokvm-base nanokvm-bootloader nanokvm-exfatprogs1 nanokvm-firmware nanokvm-kernel nanokvm-keys nanokvm-kmod nanokvm-musl nanokvm-openssl3 nanokvm-release nanokvm-tpu nanokvm-web nanokvm-zlib'
# shellcheck disable=SC2086
index=$(apk --cache-max-age=0 --repositories-file /dev/null --repository "$target" search --exact $core)
targets=$(printf '%s\n' "$index" | awk -v core="$core" '
BEGIN { n=split(core, names); for (i=1; i<=n; i++) wanted[names[i]]=1 }
{
    name=$0; sub(/-[0-9][^-]*-r[0-9]+$/, "", name)
    if (!(name in wanted)) next
    version=substr($0,length(name)+2)
    if (seen[name]++ || version ~ /_(alpha|beta|rc|pre)/) exit 1
    print name,version
}
END { for (name in wanted) if (!seen[name]) exit 1 }') || die 'Stable must contain one signed version of each core package.'
version=$(printf '%s\n' "$targets" | awk '$1=="nanokvm-release" {print $2}')
case $version in 5.*) ;; *) die 'Expected a Stable 5.x release.' ;; esac
[ "$(apk version -t "$version" "$release")" = '>' ] || die 'The signed Stable package must be newer than the first beta.'
floor='nanokvm-release>=5.0.0_alpha0'
awk -v floor="$floor" '
/^!?nanokvm-release($|[@<>=~])/ && $0!="nanokvm-release" && $0!=floor && !/^nanokvm-release></ { exit 1 }
' /etc/apk/world || die 'Review the existing nanokvm-release world constraint before migrating.'
ops=$(sh "$dir/major-world.sh" < /etc/apk/world)
while read -r action names; do
    [ -n "$action" ] || continue
    # The planner emits only fixed known package names.
    # shellcheck disable=SC2086
    apk --no-network --repositories-file /dev/null "$action" $names
done <<PLAN
$ops
PLAN

# The major floor belongs in world and stays valid across future beta/stable
# switches. The release metapackage selects the tested upstream revisions.
check_plan() {
    # Overlay APK's simulated steps on the installed database, then compare
    # every resulting core version with the isolated signed Stable index.
    awk -v targets="$targets" '
    FILENAME != "-" { if (/^P:/) name=substr($0,3); if (/^V:/) versions[name]=substr($0,3); next }
    /^\([0-9]+\/[0-9]+\) / {
        name=$3; sub(/@.*$/, "", name); version=$NF; gsub(/[()]/, "", version)
        if ($2=="Purging") delete versions[name]; else versions[name]=version
    }
    END {
        n=split(targets,rows,"\n")
        for (i=1;i<=n;i++) {
            split(rows[i],p," ")
            if (versions[p[1]]!=p[2]) { print "Unexpected version for " p[1] > "/dev/stderr"; bad=1 }
        }
        exit bad
    }' /lib/apk/db/installed -
}
plan=$(apk --cache-max-age=1440 --repository "$target" add --simulate --upgrade "$floor") || die 'Could not resolve the Stable package set.'
echo "$plan"
printf '%s\n' "$plan" | check_plan || die 'The APK plan does not select the signed Stable package set.'
chmod 0644 "$staged"
mv -f "$staged" "$repositories"
sync
apk --cache-max-age=1440 add --upgrade "$floor"
check_plan </dev/null || die 'The expected Stable version is not installed.'
echo "Installed NanoKVM OS $version. Reboot the device to load the new kernel."
