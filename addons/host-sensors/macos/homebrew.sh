#!/bin/sh
# Packs NanoKVM OS Agent for Homebrew: the archive with the program and the
# formula that installs it, into the directory OUTPUT.
#   homebrew.sh VERSION AGENT OUTPUT URL
# AGENT is the directory with nanokvm-agent-macos (agent/build-macos.sh) and
# THIRD-PARTY.txt (agent/licenses.py). URL is the folder that will hold the
# archive.
set -eu
version=$1
agent=$2
output=$3
url=$4
here=$(cd "$(dirname "$0")" && pwd)
name=nanokvm-agent-$version
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/$name" "$output"
cp "$agent/nanokvm-agent-macos" "$work/$name/nanokvm-agent"
cp "$agent/THIRD-PARTY.txt" "$here/../agent/LICENSE" "$work/$name/"
chmod 0755 "$work/$name/nanokvm-agent"
# macOS's tar would add its own files for extended attributes.
COPYFILE_DISABLE=1 tar -C "$work" -czf "$output/$name.tar.gz" "$name"
if command -v sha256sum >/dev/null 2>&1; then
	sum=$(sha256sum < "$output/$name.tar.gz")
else
	sum=$(shasum -a 256 < "$output/$name.tar.gz")
fi
sed "s|@URL@|$url/$name.tar.gz|; s|@SHA256@|${sum%% *}|" "$here/nanokvm-agent.rb" > "$output/nanokvm-agent.rb"
