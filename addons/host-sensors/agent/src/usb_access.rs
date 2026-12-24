//! The first run on Linux. Without the USB access rule, the desktop user may
//! not open the KVM's USB device, and an agent that a file manager started
//! has no terminal to say so. The agent asks in a dialog instead, and
//! installs the rule through pkexec, which asks for an administrator's
//! password.

use crate::{approval::Dialog, protocol, supervisor::linux};
use std::{
    collections::HashSet,
    io,
    path::Path,
    process::{Command, ExitStatus, Stdio},
    sync::atomic::{AtomicBool, Ordering},
    thread,
    time::Duration,
};

/// How often a waiting dialog or install checks for its answer, and for the
/// KVM being attached or detached.
const POLL: Duration = Duration::from_millis(250);

const TITLE: &str = "Allow USB access?";
const TEXT: &str = "NanoKVM OS Agent cannot open the KVM's USB device. This computer \
does not allow it yet.\n\n\
To allow it, select Allow USB Access and enter an administrator password.";
const WARNING_TITLE: &str = "USB access not allowed";

/// pkexec's exit codes when it does not run the program.
const PKEXEC_DISMISSED: i32 = 126;
const PKEXEC_NOT_AUTHORIZED: i32 = 127;

/// The prompt's state across the sender's connection attempts.
#[derive(Default)]
pub struct UsbAccess {
    /// The KVMs attached when the user said no or the install failed. The
    /// sender does not ask again until a KVM is attached or detached.
    declined: Option<HashSet<nusb::DeviceId>>,
}

impl UsbAccess {
    /// Asks the user to allow USB access and installs it; true when it was
    /// installed, so the sender connects again at once. It does not ask when
    /// the rule is installed, or when the user said no to the KVMs that are
    /// attached now; the sender then keeps trying to connect, so access
    /// given another way, such as a terminal command, takes effect.
    pub fn offer(&mut self, shutdown: &AtomicBool) -> bool {
        let attached = protocol::attached_interfaces();
        if linux::usb_rule_installed() || self.declined.as_ref() == Some(&attached) {
            return false;
        }
        self.declined = None;
        let Ok(program) = std::env::current_exe() else {
            return false;
        };
        let command = terminal_command(&program);
        let waiting = || {
            !shutdown.load(Ordering::Relaxed)
                && protocol::attached_interfaces() == attached
                && !linux::usb_rule_installed()
        };
        match ask(&command, waiting) {
            Some(true) => {}
            Some(false) => {
                self.declined = Some(attached);
                return false;
            }
            None => return false,
        }
        match install(&program, shutdown) {
            Ok(()) => {
                eprintln!("nanokvm-agent: installed USB access");
                true
            }
            Err(reason) => {
                eprintln!("nanokvm-agent: USB access not installed: {reason}; run: {command}");
                show_warning(&warning_text(&reason, &command), attached.clone());
                self.declined = Some(attached);
                false
            }
        }
    }
}

/// Shows the warning with the terminal command while the session goes on.
/// It closes when the user closes it, when the rule is installed, or when a
/// KVM is attached or detached.
fn show_warning(text: &str, attached: HashSet<nusb::DeviceId>) {
    let mut warning = Dialog::spawn(vec![zenity("--warning", WARNING_TITLE, text, &[])]);
    thread::spawn(move || {
        while warning.is_open()
            && !linux::usb_rule_installed()
            && protocol::attached_interfaces() == attached
        {
            // Reaps the dialog once the user closes it.
            let _ = warning.approved();
            thread::sleep(POLL);
        }
    });
}

/// Asks the user: Some(true) when the user allows, Some(false) when the user
/// says no or no dialog opens, and None when `waiting` ends first.
fn ask(command: &str, waiting: impl Fn() -> bool) -> Option<bool> {
    let labels = [
        "--ok-label",
        "Allow USB Access",
        "--cancel-label",
        "Not Now",
    ];
    let mut dialog = Dialog::spawn(vec![zenity("--question", TITLE, TEXT, &labels)]);
    if !dialog.is_open() {
        eprintln!("nanokvm-agent: no dialog program found to ask for USB access; run: {command}");
        return Some(false);
    }
    match answer(&mut dialog, waiting) {
        Ok(Some(false)) => {
            eprintln!("nanokvm-agent: USB access not allowed; to allow it, run: {command}");
            Some(false)
        }
        Ok(answer) => answer,
        Err(error) => {
            eprintln!("nanokvm-agent: the dialog for USB access failed: {error}");
            Some(false)
        }
    }
}

/// The command that does the same install from a terminal.
fn terminal_command(program: &Path) -> String {
    format!(
        "sudo {} {}",
        shell_quote(&program.to_string_lossy()),
        linux::USB_ACCESS_FLAG
    )
}

/// `text` as one word for a POSIX shell.
fn shell_quote(text: &str) -> String {
    let plain = |byte: u8| byte.is_ascii_alphanumeric() || b"/._-+:,@%=".contains(&byte);
    if !text.is_empty() && text.bytes().all(plain) {
        return text.to_owned();
    }
    format!("'{}'", text.replace('\'', r"'\''"))
}

fn warning_text(reason: &str, command: &str) -> String {
    format!(
        "NanoKVM OS Agent could not allow USB access: {reason}.\n\n\
         To allow it, run this command in a terminal:\n\n{command}"
    )
}

/// A zenity dialog. The text is plain: a path can hold characters that are
/// Pango markup.
pub fn zenity(kind: &str, title: &str, text: &str, labels: &[&str]) -> Command {
    let mut zenity = Command::new("zenity");
    zenity.args([kind, "--no-markup", "--width", "460"]);
    zenity.args(["--title", title, "--text", text]);
    zenity.args(labels);
    zenity
}

/// The user's answer: None when `waiting` ended first.
fn answer(dialog: &mut Dialog, waiting: impl Fn() -> bool) -> io::Result<Option<bool>> {
    while waiting() {
        if dialog.approved()? {
            return Ok(Some(true));
        }
        if !dialog.is_open() {
            return Ok(Some(false));
        }
        thread::sleep(POLL);
    }
    Ok(None)
}

/// Runs the install as root through pkexec. Its output goes to the log.
fn install(program: &Path, shutdown: &AtomicBool) -> Result<(), String> {
    let mut pkexec = Command::new("pkexec")
        .arg(program)
        .arg(linux::USB_ACCESS_FLAG)
        .stdin(Stdio::null())
        .spawn()
        .map_err(|error| format!("could not run pkexec: {error}"))?;
    loop {
        if let Some(status) = pkexec.try_wait().map_err(|error| error.to_string())? {
            return install_result(status);
        }
        if shutdown.load(Ordering::Relaxed) {
            let _ = pkexec.kill();
            let _ = pkexec.wait();
            return Err("the service stopped".into());
        }
        thread::sleep(POLL);
    }
}

fn install_result(status: ExitStatus) -> Result<(), String> {
    match status.code() {
        Some(0) => Ok(()),
        Some(PKEXEC_DISMISSED) => Err("the password dialog was closed".into()),
        Some(PKEXEC_NOT_AUTHORIZED) => {
            Err("no administrator authorized it, or no password dialog could open".into())
        }
        _ => Err(format!(
            "the install failed ({status}); the log has the reason"
        )),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_terminal_command_survives_a_shell() {
        assert_eq!(
            terminal_command(Path::new("/usr/bin/nanokvm-agent")),
            "sudo /usr/bin/nanokvm-agent --install-usb-access"
        );
        assert_eq!(
            terminal_command(Path::new("/media/user/USB disk/nanokvm-agent")),
            "sudo '/media/user/USB disk/nanokvm-agent' --install-usb-access"
        );
        assert_eq!(shell_quote("/home/o'brien/x"), r"'/home/o'\''brien/x'");
        assert_eq!(shell_quote("$(reboot)"), "'$(reboot)'");
        assert_eq!(shell_quote(""), "''");
    }
}
