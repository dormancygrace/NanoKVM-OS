#!/usr/bin/env python3
"""Keeps every setting in /etc/nkos, so that a backup and a reset cover it (docs/SETTINGS-RECOVERY.md).

A path in the server's sources that names a file under /etc, /boot, /root, /var/lib or /kvmapp/kvm must be in the
settings directory, in the table of copies in server-cpp/src/recovery/store.cpp, or in NOT_SETTINGS with the reason
it is no setting. /etc/kvm, the name of the directory before, is for the few files that must know it.
"""

import re
import subprocess
import sys
from pathlib import Path

STORE = "server-cpp/src/recovery/store.cpp"

# A path, or with a slash at the end everything below it.
NOT_SETTINGS = {
    "/var/lib/nanokvm/device/": "what detection and updates noted about this device; a reset keeps it",
    "/var/lib/nanokvm/": "programs, logs and images the server makes; a reset deletes the history (reset_history)",
    "/var/lib/nanokvm-recovery/": "the recovery's own state",
    "/var/lib/nanokvm-torrent": "downloads under way",
    "/var/lib/nkos-safe-update/": "the record of an update on trial",
    "/var/lib/zeroclaw/chats": "history, deleted by a reset",
    "/etc/init.d/": "services, from packages",
    "/etc/runlevels/": "services at boot; those the user switches are copied, by name",
    "/etc/apk/": "package sources and keys: updates, not settings",
    "/etc/crontabs/root": "a link into the settings directory",
    "/etc/conf.d/": "service configuration from packages",
    "/etc/rc.conf": "from packages",
    "/etc/rc.conf.d/": "from packages",
    "/etc/inittab": "from packages",
    "/etc/udhcpc/": "hooks from packages",
    "/etc/openvpn/": "hooks from packages",
    "/etc/ssl/": "from packages",
    "/etc/avahi/": "written from the settings at every start",
    "/etc/modprobe.d/.nanokvm-bluetooth-": "the scratch file of a copied one",
    "/etc/resolv.conf": "written from /boot/resolv.conf or DHCP",
    "/etc/resolv.conf.dhcp": "written by DHCP",
    "/etc/ssh/sshd_config": "written from /boot/sshd_config",
    "/etc/alpine-release": "the system's version",
    "/etc/nanokvm-release": "the system's version",
    "/etc/machine-id": "made at the first boot",
    "/boot/firewall.disable": "a command from the card: skip the firewall",
    "/boot/usb.": "the USB flags of releases before /etc/nkos/usb",
    "/boot/net-trial.json": "a network change on trial",
    "/boot/image.json": "about the installed image",
    "/boot/boot.sd": "the installed kernel",
    "/boot/kernel.release": "about the installed kernel",
    "/boot/rec": "the vendor's recovery flag",
    "/boot/ver": "about the installed image",
    "/kvmapp/kvm/ap.pass": "the key of the setup access point, made for each setup",
    "/kvmapp/kvm/wifi_try_connect": "a command to the hardware daemon",
}

# Who may name /etc/kvm: the move itself, the link, and what runs on the vendor's system or before the root is up.
FORMER_NAME = (
    "docs/", "scripts/check-settings-paths.py", "server-cpp/src/recovery/", "server-cpp/tests/recovery_test.cpp",
    "server-cpp/src/config/config.",
    "firmware/alpine/packages/nanokvm-base/", "soc/ax630c/packages/nanokvm-base/",
    "firmware/alpine/packages/nanokvm-bootloader/activate-bootloader",
    "firmware/alpine/openrc/nanokvm-boot-ok",  # preserve the bootloader opt-out during migration
    "tests/test-bootloader-optout.py", "firmware/alpine/packages/nanokvm/nanokvm.post-upgrade",
    "soc/ax630c/build-rootfs.sh", "soc/ax630c/rootfs/etc/init.d/nkos-state", "soc/ax630c/tools/",
    "soc/sg2002/boot/", "soc/sg2002/stock-install/",
)

LITERAL = re.compile(r'"(/(?:etc|boot|root|var/lib|kvmapp/kvm)/[^"\s]+)')


def below(path: str, names) -> bool:
    """A name, something below it, or a directory above it."""
    return any(path == n or (n[-1] in "/.-" and path.startswith(n)) or n.startswith(path.rstrip("/") + "/") for n in names)


def main() -> int:
    root = Path(__file__).resolve().parent.parent
    files = subprocess.check_output(["git", "-C", root, "ls-files", "-z"], text=True).split("\0")
    table = (root / STORE).read_text().split("constexpr Copy copies[]", 1)[1].split("};", 1)[0]
    copies = {"/" + p for p in re.findall(r'\{"([^"]+)"', table)}
    copies |= {"/" + p + "/" for p in re.findall(r'\{"([^"]+)", \d+, Kind::tree', table)}
    problems, used = [], set()
    for name in filter(None, files):
        path = root / name
        if path.is_symlink() or not path.is_file():
            continue
        try:
            text = path.read_text()
        except UnicodeDecodeError:
            continue
        server = re.match(r"server-cpp/(?:src/(?!recovery/)|tools/)|soc/\w+/server/", name)
        for number, line in enumerate(text.splitlines(), 1):
            if re.search(r"etc/kvm\b", line) and not name.startswith(FORMER_NAME):
                problems.append(f"{name}:{number}: /etc/kvm is /etc/nkos now")
            for literal in LITERAL.findall(line) if server and not line.lstrip().startswith("//") else ():
                used.add(literal)
                if name == "server-cpp/src/config/config.cpp" and literal == "/etc/kvm/":
                    continue
                if not literal.startswith("/etc/nkos") and not below(literal, copies) and not below(literal, NOT_SETTINGS):
                    problems.append(f"{name}:{number}: {literal}: a setting belongs in /etc/nkos; a file another program "
                                    f"reads, in the table of copies in {STORE}; anything else, in NOT_SETTINGS here")
    for entry in NOT_SETTINGS:
        if not any(below(u, [entry]) for u in used) and entry != "/var/lib/nanokvm/":
            problems.append(f"scripts/check-settings-paths.py: nothing uses {entry}")
    print("\n".join(problems) or f"Settings paths: {len(used)} checked.")
    return bool(problems)


if __name__ == "__main__":
    sys.exit(main())
