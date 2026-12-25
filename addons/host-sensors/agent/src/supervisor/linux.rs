//! The one root-only install that Linux needs: the udev rule that lets
//! desktop users open the KVM's USB device.

use super::run;
use std::{error::Error, os::unix::fs::PermissionsExt, path::Path};

pub const USB_ACCESS_FLAG: &str = "--install-usb-access";

const USB_RULE: &str = include_str!("../../packaging/70-nanokvm-agent.rules");
const USB_RULE_PATH: &str = "/etc/udev/rules.d/70-nanokvm-agent.rules";
/// Where udev reads rules, first to last. A file in an earlier folder hides
/// the file with the same name in the later ones.
const UDEV_RULE_DIRS: [&str; 5] = [
    "/etc/udev/rules.d",
    "/run/udev/rules.d",
    "/usr/local/lib/udev/rules.d",
    "/usr/lib/udev/rules.d",
    "/lib/udev/rules.d",
];
/// Where the kernel lists every USB device and interface.
const USB_DEVICES: &str = "/sys/bus/usb/devices";
/// The class, subclass and protocol of the agent's interface, which the rule
/// matches.
const AGENT_INTERFACE: [u8; 3] = [0xff, 0x4a, 0x01];

/// The setup's window (addons/host-sensors/linux/window.py), which the setup
/// installs beside the program, as a command. It exits with 3 where the
/// computer has no GTK 4 for it. None without the window.
pub fn window(arguments: &[&str]) -> Option<std::process::Command> {
    let program = std::env::current_exe().ok()?.with_file_name("window.py");
    if !program.is_file() {
        return None;
    }
    // The distribution's Python has its GTK, not another one in PATH.
    let mut window = std::process::Command::new("/usr/bin/python3");
    window.arg(program).args(arguments);
    Some(window)
}

pub fn install_usb_access() -> Result<(), Box<dyn Error>> {
    require_root()?;
    std::fs::write(USB_RULE_PATH, USB_RULE)
        .map_err(|error| format!("could not write {USB_RULE_PATH}: {error}"))?;
    std::fs::set_permissions(USB_RULE_PATH, std::fs::Permissions::from_mode(0o644))
        .map_err(|error| format!("could not set permissions on {USB_RULE_PATH}: {error}"))?;
    run("udevadm", &["control", "--reload-rules"])?;
    // A KVM attached now gets access without being plugged in again. The
    // trigger names the device alone: a device path would also trigger its
    // interfaces and every device under them.
    for kvm in kvm_devices(Path::new(USB_DEVICES)) {
        run(
            "udevadm",
            &[
                "trigger",
                "--action=change",
                "--subsystem-match=usb",
                &format!("--sysname-match={kvm}"),
            ],
        )?;
    }
    Ok(())
}

/// Whether udev uses this build's USB access rule. A rule with other content
/// does not count, nor does this rule behind another with the same name.
pub fn usb_rule_installed() -> bool {
    rule_in(UDEV_RULE_DIRS.map(Path::new))
}

fn rule_in(dirs: impl IntoIterator<Item = impl AsRef<Path>>) -> bool {
    let name = Path::new(USB_RULE_PATH)
        .file_name()
        .expect("rule path names a file");
    dirs.into_iter()
        .find_map(|dir| std::fs::read_to_string(dir.as_ref().join(name)).ok())
        .is_some_and(|rule| rule == USB_RULE)
}

/// The names of the attached USB devices that offer the agent's
/// interface, such as `1-2`. `devices` lists devices and interfaces alike;
/// an interface's directory is inside its device's.
fn kvm_devices(devices: &Path) -> Vec<String> {
    let Ok(entries) = std::fs::read_dir(devices) else {
        return Vec::new();
    };
    let mut names: Vec<String> = entries
        .filter_map(|entry| Some(entry.ok()?.path()))
        .filter(|interface| is_agent(interface))
        .filter_map(|interface| {
            let interface = std::fs::canonicalize(interface).ok()?;
            Some(interface.parent()?.file_name()?.to_str()?.to_owned())
        })
        .collect();
    names.sort();
    names.dedup();
    names
}

/// Whether a sysfs entry is an interface with the agent's class,
/// subclass and protocol. A device has none of these attributes.
fn is_agent(interface: &Path) -> bool {
    let byte = |name: &str| hex_byte(&std::fs::read_to_string(interface.join(name)).ok()?);
    [
        byte("bInterfaceClass"),
        byte("bInterfaceSubClass"),
        byte("bInterfaceProtocol"),
    ] == AGENT_INTERFACE.map(Some)
}

/// One byte as sysfs shows it: two hex digits and a newline, such as "4a\n".
fn hex_byte(text: &str) -> Option<u8> {
    u8::from_str_radix(text.trim(), 16).ok()
}

fn require_root() -> Result<(), &'static str> {
    if unsafe { libc::geteuid() } != 0 {
        return Err("administrator privileges are required");
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::{fs, os::unix::fs::symlink, path::PathBuf};

    /// A sysfs tree in a temporary folder, laid out as the kernel does:
    /// devices and interfaces nest under `devices/`, and the bus links to
    /// each of them by name.
    struct Sysfs {
        root: PathBuf,
    }

    impl Sysfs {
        fn new(name: &str) -> Self {
            let root = std::env::temp_dir().join(format!("sysfs-{}-{name}", std::process::id()));
            let _ = fs::remove_dir_all(&root);
            fs::create_dir_all(root.join("bus/usb/devices")).unwrap();
            Self { root }
        }

        fn bus(&self) -> PathBuf {
            self.root.join("bus/usb/devices")
        }

        /// Adds a device at `path` under `devices/`.
        fn device(&self, path: &str) {
            fs::write(self.add(path).join("bDeviceClass"), "00\n").unwrap();
        }

        /// Adds an interface at `path` under `devices/`, inside its device.
        fn interface(&self, path: &str, [class, subclass, protocol]: [&str; 3]) {
            let interface = self.add(path);
            for (name, value) in [
                ("bInterfaceClass", class),
                ("bInterfaceSubClass", subclass),
                ("bInterfaceProtocol", protocol),
            ] {
                fs::write(interface.join(name), format!("{value}\n")).unwrap();
            }
        }

        fn add(&self, path: &str) -> PathBuf {
            let entry = self.root.join("devices").join(path);
            fs::create_dir_all(&entry).unwrap();
            let name = entry.file_name().unwrap();
            symlink(
                Path::new("../../../devices").join(path),
                self.bus().join(name),
            )
            .unwrap();
            entry
        }
    }

    #[test]
    fn finds_the_devices_with_the_agents_interface() {
        let sysfs = Sysfs::new("kvms");
        let hub = "pci0000:00/0000:00:14.0/usb1";
        sysfs.device(hub);
        sysfs.interface(&format!("{hub}/1-0:1.0"), ["09", "00", "00"]);
        // A KVM with a keyboard and two agent interfaces.
        sysfs.device(&format!("{hub}/1-2"));
        sysfs.interface(&format!("{hub}/1-2/1-2:1.0"), ["03", "01", "01"]);
        sysfs.interface(&format!("{hub}/1-2/1-2:1.5"), ["ff", "4a", "01"]);
        sysfs.interface(&format!("{hub}/1-2/1-2:1.6"), ["ff", "4a", "01"]);
        // Vendor interfaces that are not the agent's.
        sysfs.device(&format!("{hub}/1-3"));
        sysfs.interface(&format!("{hub}/1-3/1-3:1.0"), ["ff", "4a", "02"]);
        sysfs.interface(&format!("{hub}/1-3/1-3:1.1"), ["ff", "00", "00"]);
        // A KVM behind an external hub.
        sysfs.device(&format!("{hub}/1-4"));
        sysfs.interface(&format!("{hub}/1-4/1-4:1.0"), ["09", "00", "00"]);
        sysfs.device(&format!("{hub}/1-4/1-4.1"));
        sysfs.interface(&format!("{hub}/1-4/1-4.1/1-4.1:1.0"), ["FF", "4A", "01"]);
        assert_eq!(kvm_devices(&sysfs.bus()), ["1-2", "1-4.1"]);
    }

    #[test]
    fn no_usb_bus_has_no_kvm() {
        let sysfs = Sysfs::new("empty");
        assert!(kvm_devices(&sysfs.bus()).is_empty());
        assert!(kvm_devices(&sysfs.root.join("missing")).is_empty());
    }

    #[test]
    fn reads_a_byte_as_sysfs_shows_it() {
        assert_eq!(hex_byte("ff\n"), Some(0xff));
        assert_eq!(hex_byte("4a\n"), Some(0x4a));
        assert_eq!(hex_byte("01"), Some(0x01));
        assert_eq!(hex_byte("4A\n"), Some(0x4a));
        assert_eq!(hex_byte(""), None);
        assert_eq!(hex_byte("100\n"), None);
        assert_eq!(hex_byte("zz\n"), None);
    }

    #[test]
    fn only_this_builds_rule_in_effect_counts_as_installed() {
        let root = std::env::temp_dir().join(format!("rules-{}", std::process::id()));
        let _ = fs::remove_dir_all(&root);
        let (admin, package) = (root.join("etc"), root.join("usr-lib"));
        fs::create_dir_all(&admin).unwrap();
        fs::create_dir_all(&package).unwrap();
        let rule = |dir: &Path| dir.join("70-nanokvm-agent.rules");
        assert!(!rule_in([&admin, &package]));
        // A rule with other content.
        fs::write(
            rule(&admin),
            "SUBSYSTEM==\"usb\", ATTR{idVendor}==\"1d6b\"\n",
        )
        .unwrap();
        assert!(!rule_in([&admin, &package]));
        // udev reads the other rule in /etc instead of this one.
        fs::write(rule(&package), USB_RULE).unwrap();
        assert!(!rule_in([&admin, &package]));
        assert!(rule_in([root.join("missing"), package.clone()]));
        fs::write(rule(&admin), USB_RULE).unwrap();
        assert!(rule_in([&admin, &package]));
    }

    #[test]
    fn the_rule_matches_the_agents_interface() {
        let [class, subclass, protocol] = AGENT_INTERFACE;
        let interfaces = format!("*:{class:02x}{subclass:02x}{protocol:02x}:*");
        let rule = format!("ENV{{ID_USB_INTERFACES}}==\"{interfaces}\", TAG+=\"uaccess\"");
        assert!(USB_RULE.lines().any(|line| line.ends_with(&rule)));
    }
}
