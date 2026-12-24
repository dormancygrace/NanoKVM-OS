//! The removal of the agent that an administrator asks for on the KVM's
//! page. It is what the setup's own removal does, and only that: the KVM
//! names no program and no file.
//!
//! The removal stops the service, so another process does it, one that the
//! service manager does not end together with the service. On Windows the
//! agent runs without an administrator's rights: a window asks the user, and
//! then Windows asks for those rights.

use crate::protocol::RemovalStatus;
use std::{
    process::Command,
    sync::atomic::{AtomicBool, Ordering},
    thread,
    time::Duration,
};

/// A removal that ended well has stopped this process by now.
const STOP_TIMEOUT: Duration = Duration::from_secs(60);

/// Whether this process is the installed program. One that Homebrew or a
/// developer started is not this program's to remove.
#[cfg(unix)]
pub fn available() -> bool {
    use std::fs::canonicalize;
    let Ok(installed) = super::platform::installed() else {
        return false;
    };
    let running = std::env::current_exe().and_then(canonicalize);
    matches!((running, canonicalize(installed)), (Ok(a), Ok(b)) if a == b)
}

#[cfg(windows)]
pub fn available() -> bool {
    setup().is_ok_and(|setup| setup.is_file())
}

/// The setup's program, which is installed beside this one.
#[cfg(windows)]
fn setup() -> std::io::Result<std::path::PathBuf> {
    Ok(std::env::current_exe()?.with_file_name("nanokvm-sensors.exe"))
}

/// Starts the removal, unless one runs, and tells how far it is.
pub fn start(report: impl Fn(RemovalStatus) + Send + 'static) {
    static RUNS: AtomicBool = AtomicBool::new(false);
    if RUNS.swap(true, Ordering::AcqRel) {
        return;
    }
    eprintln!("nanokvm-agent: the KVM asked to remove this program");
    thread::spawn(move || {
        if let Err(error) = remove(&report) {
            eprintln!("nanokvm-agent: could not remove this program: {error}");
            report(RemovalStatus::Failed);
        }
        RUNS.store(false, Ordering::Release);
    });
}

/// Returns only when the agent stays: this process ends with the removal.
#[cfg(unix)]
fn remove(report: &impl Fn(RemovalStatus)) -> Result<(), String> {
    report(RemovalStatus::Started);
    let program = super::platform::installed().map_err(|error| error.to_string())?;
    let status = uninstaller(&program)
        .stdin(std::process::Stdio::null())
        .status()
        .map_err(|error| error.to_string())?;
    if !status.success() {
        return Err(format!("the removal exited with {status}"));
    }
    still_here()
}

fn still_here() -> Result<(), String> {
    thread::sleep(STOP_TIMEOUT);
    Err("the service did not stop".into())
}

/// The removal in a session of its own, which outlives this process.
#[cfg(unix)]
fn uninstaller(program: &std::path::Path) -> Command {
    // systemd ends every process of a service together with it.
    #[cfg(target_os = "linux")]
    if super::keeper::systemd() {
        let mut command = Command::new("systemd-run");
        command
            .args(["--user", "--quiet", "--collect", "--wait", "--"])
            .arg(program)
            .arg("--uninstall");
        return command;
    }
    let mut command = Command::new(program);
    command.arg("--uninstall");
    unsafe {
        std::os::unix::process::CommandExt::pre_exec(&mut command, || {
            if libc::setsid() < 0 {
                return Err(std::io::Error::last_os_error());
            }
            Ok(())
        });
    }
    command
}

/// The window's program answers 0 once the user agreed and Windows started
/// the removal with an administrator's rights.
#[cfg(windows)]
fn remove(report: &impl Fn(RemovalStatus)) -> Result<(), String> {
    use std::os::windows::process::CommandExt;
    const DECLINED: i32 = 4;
    report(RemovalStatus::Asked);
    let status = setup()
        .and_then(|setup| {
            Command::new(setup)
                .arg("remove")
                // It is a console program: without a console window.
                .creation_flags(winapi::um::winbase::CREATE_NO_WINDOW)
                .status()
        })
        .map_err(|error| error.to_string())?;
    match status.code() {
        Some(0) => {
            report(RemovalStatus::Started);
            still_here()
        }
        Some(DECLINED) => {
            report(RemovalStatus::Declined);
            Ok(())
        }
        _ => Err(format!("the question exited with {status}")),
    }
}
