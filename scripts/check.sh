# shellcheck shell=sh
# Sourced by the workflows and the build scripts (Bash, dash, BusyBox ash): checks that decide whether a step passes.
# grep alone takes its own failure for "not found", and set -e ignores a failed "! command". These stop the script when
# grep fails, and say what is wrong. The arguments are grep's, without -q; without a file they read a pipe.
#
#   check_present MESSAGE ARGUMENT...  stop with MESSAGE unless something matches
#   check_absent MESSAGE ARGUMENT...   stop with MESSAGE if something matches
#   check_found ARGUMENT...            whether something matches, for "if". Give it a file: in a condition the shell
#                                      ignores a failure of the command before a pipe
#   check_log LOG                      show the errors in the log of a failed command and its end, and stop
#
# With a pipe the script needs "set -e" and "set -o pipefail".
check_found() {
    # -c, as -q stops reading, and the command before the pipe then dies of it.
    check_status=0
    check_count=$(grep -c "$@") || check_status=$?
    [ "$check_status" -lt 2 ] || { echo "Check failed to run: grep $*" >&2; exit 2; }
    return "$check_status"
}
check_present() {
    check_message=$1
    shift
    check_found "$@" || { echo "$check_message" >&2; exit 1; }
}
check_absent() {
    check_message=$1
    shift
    ! check_found "$@" || { echo "$check_message" >&2; exit 1; }
}
check_log() {
    grep -E -A3 'error|FAILED' "$1" | head -n 40 >&2 || true
    tail -n 20 "$1" >&2
    exit 1
}
