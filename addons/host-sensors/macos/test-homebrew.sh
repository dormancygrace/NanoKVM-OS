#!/bin/sh
# The formula in a tap of this computer: installs the agent with Homebrew,
# starts it as a service, and removes it.
#   test-homebrew.sh DIRECTORY   the output of homebrew.sh with the URL
#                                file://DIRECTORY
set -eu
tap=nanokvm/test
service=gui/$(id -u)/sh.brew.nanokvm-agent
export HOMEBREW_NO_AUTO_UPDATE=1 HOMEBREW_NO_INSTALL_CLEANUP=1
brew tap-new --no-git "$tap"
cp "$1/nanokvm-agent.rb" "$(brew --repository "$tap")/Formula/"
# Homebrew runs no formula of an unknown tap before this.
brew trust "$tap"
brew style "$tap/nanokvm-agent"
brew audit --strict "$tap/nanokvm-agent"
brew install "$tap/nanokvm-agent"
brew test "$tap/nanokvm-agent"

fail() {
    echo "test-homebrew: $*" >&2
    launchctl print "$service" >&2 || true
    cat "$(brew --prefix)/var/log/nanokvm-agent.log" >&2 || true
    exit 1
}
brew services start nanokvm-agent
sleep 5
launchctl print "$service" | grep -q 'state = running' || fail 'the service does not run'
grep -q 'nanokvm-agent .* running' "$(brew --prefix)/var/log/nanokvm-agent.log" || fail 'nothing in the log'
# Homebrew's program leaves its start to Homebrew.
if nanokvm-agent --install; then fail 'it registered a service of its own'; fi
# Nor does the setup add a second agent beside the one of Homebrew.
copy=$(mktemp -d)
cp "$(brew --prefix)/bin/nanokvm-agent" "$copy/"
if "$copy/nanokvm-agent" --install; then fail 'a second agent beside the one of Homebrew'; fi
rm -r "$copy"
brew services stop nanokvm-agent
brew uninstall nanokvm-agent
brew untap "$tap"
echo 'homebrew: ok'
