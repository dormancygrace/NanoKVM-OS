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
    sync::{Mutex, MutexGuard, PoisonError},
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

type Listener = Box<dyn Fn(RemovalStatus) + Send>;

/// The removal that runs, and the session that hears of it. The question on
/// the computer's screen can stay open longer than the connection of the
/// session that asked for it.
struct Progress(Mutex<Option<(RemovalStatus, Listener)>>);

impl Progress {
    fn lock(&self) -> MutexGuard<'_, Option<(RemovalStatus, Listener)>> {
        self.0.lock().unwrap_or_else(PoisonError::into_inner)
    }

    /// True when a removal is to start. While one runs, the new listener
    /// takes the place of the earlier one and hears how far it is.
    fn begin(&self, listener: Listener) -> bool {
        let mut running = self.lock();
        let status = running.as_ref().map(|(status, _)| *status);
        if let Some(status) = status {
            listener(status);
        }
        *running = Some((status.unwrap_or(RemovalStatus::Asked), listener));
        status.is_none()
    }

    fn report(&self, status: RemovalStatus) {
        if let Some((last, listener)) = self.lock().as_mut() {
            *last = status;
            listener(status);
        }
    }

    /// The agent stays, for this reason.
    fn end(&self, status: RemovalStatus) {
        if let Some((_, listener)) = self.lock().take() {
            listener(status);
        }
    }
}

/// Starts the removal, unless one runs, and tells how far it is.
pub fn start(listener: impl Fn(RemovalStatus) + Send + 'static) {
    static PROGRESS: Progress = Progress(Mutex::new(None));
    eprintln!("nanokvm-agent: the KVM asked to remove this program");
    if !PROGRESS.begin(Box::new(listener)) {
        return;
    }
    thread::spawn(|| {
        let outcome = remove(|status| PROGRESS.report(status)).unwrap_or_else(|error| {
            eprintln!("nanokvm-agent: could not remove this program: {error}");
            RemovalStatus::Failed
        });
        PROGRESS.end(outcome);
    });
}

/// Returns only when the agent stays: this process ends with the removal.
#[cfg(unix)]
fn remove(report: impl Fn(RemovalStatus)) -> Result<RemovalStatus, String> {
    let program = super::platform::installed().map_err(|error| error.to_string())?;
    let mut uninstaller = uninstaller(&program)
        .stdin(std::process::Stdio::null())
        .spawn()
        .map_err(|error| error.to_string())?;
    report(RemovalStatus::Started);
    let status = uninstaller.wait().map_err(|error| error.to_string())?;
    if !status.success() {
        return Err(format!("the removal exited with {status}"));
    }
    still_here()
}

fn still_here() -> Result<RemovalStatus, String> {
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
fn remove(report: impl Fn(RemovalStatus)) -> Result<RemovalStatus, String> {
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
        Some(DECLINED) => Ok(RemovalStatus::Declined),
        _ => Err(format!("the question exited with {status}")),
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::sync::mpsc;

    #[test]
    fn a_session_that_asks_again_hears_of_the_removal_that_runs() {
        let progress = Progress(Mutex::new(None));
        let listener = || {
            let (sender, receiver) = mpsc::channel();
            let listener: Listener = Box::new(move |status| {
                let _ = sender.send(status);
            });
            (listener, receiver)
        };
        let (first, first_hears) = listener();
        assert!(progress.begin(first));
        progress.report(RemovalStatus::Asked);
        // The connection breaks and the KVM asks again: no second removal.
        let (second, second_hears) = listener();
        assert!(!progress.begin(second));
        progress.end(RemovalStatus::Declined);
        assert_eq!(
            first_hears.iter().collect::<Vec<_>>(),
            [RemovalStatus::Asked]
        );
        assert_eq!(
            second_hears.iter().collect::<Vec<_>>(),
            [RemovalStatus::Asked, RemovalStatus::Declined]
        );
        // The next one is a new removal.
        assert!(progress.begin(listener().0));
    }
}
