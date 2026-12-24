#!/bin/sh
# Builds NanoKVM OS Agent for macOS, for Apple and Intel processors in one
# file, into the directory given: nanokvm-agent-macos.
#   build-macos.sh VERSION OUTPUT
# Needs a Mac with rustup and Xcode's command line tools: Apple gives the
# libraries to link with only there. build.sh builds the other programs.
set -eu
version=$1
mkdir -p "$2"
output=$(cd "$2" && pwd)
cd "$(dirname "$0")"
./prepare.sh
export NANOKVM_AGENT_VERSION="$version"
# The oldest macOS that Rust supports on Apple processors.
export MACOSX_DEPLOYMENT_TARGET=11.0
# No path of the computer that builds it in the program.
export RUSTFLAGS="--remap-path-prefix=$PWD=nanokvm-agent --remap-path-prefix=${CARGO_HOME:-$HOME/.cargo}=cargo"
rustup target add aarch64-apple-darwin x86_64-apple-darwin
# Side by side: each links in a single thread.
cargo build --release --locked --target aarch64-apple-darwin --target x86_64-apple-darwin
lipo -create -output "$output/nanokvm-agent-macos" \
	target/aarch64-apple-darwin/release/nanokvm-agent target/x86_64-apple-darwin/release/nanokvm-agent
# Apple processors start no program without a signature. This one names no
# author, which macOS accepts for a program that was not downloaded.
codesign --force --sign - --identifier io.github.dormancygrace.nanokvm-agent "$output/nanokvm-agent-macos"
codesign --verify --strict "$output/nanokvm-agent-macos"
chmod 0755 "$output/nanokvm-agent-macos"
