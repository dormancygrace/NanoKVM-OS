#!/bin/sh
# Builds NanoKVM OS Agent for Windows and Linux, into the directory
# given: nanokvm-agent.exe (Windows x64), nanokvm-agent-linux-x86_64 and
# nanokvm-agent-linux-aarch64 (static, for any distribution), and the licences
# of the libraries in them and in the program for macOS (THIRD-PARTY.txt).
# build-macos.sh builds that one, on a Mac.
#   build.sh VERSION OUTPUT
# Needs rustup and, for Windows, the mingw-w64 linker (gcc-mingw-w64-x86-64).
set -eu
version=$1
mkdir -p "$2"
output=$(cd "$2" && pwd)
cd "$(dirname "$0")"
./prepare.sh
export NANOKVM_AGENT_VERSION="$version"
# Rust's own linker and C library: no cross compiler for Linux.
export CARGO_TARGET_X86_64_UNKNOWN_LINUX_MUSL_LINKER=rust-lld
export CARGO_TARGET_AARCH64_UNKNOWN_LINUX_MUSL_LINKER=rust-lld
# No path of the computer that builds it in the program.
export RUSTFLAGS="--remap-path-prefix=$PWD=nanokvm-agent --remap-path-prefix=${CARGO_HOME:-$HOME/.cargo}=cargo"
targets="x86_64-unknown-linux-musl aarch64-unknown-linux-musl x86_64-pc-windows-gnu"
# shellcheck disable=SC2086 # one argument a target
rustup target add $targets
for target in $targets; do
	cargo build --release --locked --target "$target"
done
install -m 0755 target/x86_64-unknown-linux-musl/release/nanokvm-agent "$output/nanokvm-agent-linux-x86_64"
install -m 0755 target/aarch64-unknown-linux-musl/release/nanokvm-agent "$output/nanokvm-agent-linux-aarch64"
install -m 0755 target/x86_64-pc-windows-gnu/release/nanokvm-agent.exe "$output/nanokvm-agent.exe"
# shellcheck disable=SC2086
python3 licenses.py "$output/THIRD-PARTY.txt" $targets aarch64-apple-darwin x86_64-apple-darwin
