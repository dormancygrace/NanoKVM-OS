#!/bin/bash
# What scripts/check.sh stops, and with which message.
set -euo pipefail
cd "$(dirname "$0")/.."
file=$(mktemp)
trap 'rm -f "$file"' EXIT
echo 'one two' > "$file"
# STATUS MESSAGE COMMAND
try() {
    local status=0 output
    output=$(bash -euc "set -o pipefail; . scripts/check.sh; f=$file; $3; echo passed" 2>&1) || status=$?
    [[ $status == "$1" && $output == *"$2"* ]] || { echo "$3: $status $output" >&2; exit 1; }
}
try 0 passed 'check_present no one $f; check_absent no three $f'
try 1 missing 'check_present missing three $f'
try 1 there 'cat $f | check_absent there one'
try 1 '' 'false | check_absent there one'
try 2 'failed to run' 'check_absent there -E "(" $f'
try 2 'failed to run' 'if check_found one $f.none; then :; fi'
try 0 passed 'seq 200000 | check_present no 1'
echo 'checks: ok'
