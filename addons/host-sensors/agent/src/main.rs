//! NanoKVM OS Agent: the service on the computer a KVM is plugged into.
//! It shares the clipboard, opens shells, receives files and reports the
//! computer's sensors, all over the KVM's USB link.
#![cfg_attr(
    all(not(test), not(debug_assertions), target_os = "windows"),
    windows_subsystem = "windows"
)]

mod approval;
mod protocol;
mod services;
mod session;
mod supervisor;
#[cfg(target_os = "linux")]
mod usb_access;

use std::{
    ffi::OsString,
    sync::{
        atomic::{AtomicBool, Ordering},
        Arc,
    },
    thread,
    time::{Duration, Instant},
};
use supervisor::Action;

/// How long the sender waits before it looks for the KVM again after a
/// session ends with an error.
const RECONNECT_DELAY: Duration = Duration::from_secs(2);

fn main() {
    let args: Vec<OsString> = std::env::args_os().skip(1).collect();
    let action = match Action::from_args(&args) {
        Ok(action) => action,
        Err(usage) => {
            eprintln!("nanokvm-agent: {usage}");
            std::process::exit(1);
        }
    };
    if action != Action::Run {
        std::process::exit(action.perform());
    }
    // Task Scheduler does not start a failed program again. The process
    // that it starts keeps the service running, and the service is a child
    // process.
    #[cfg(windows)]
    if supervisor::windows::keeper_needed() {
        return supervisor::windows::keep();
    }
    #[cfg(windows)]
    if let Err(error) = supervisor::open_log() {
        eprintln!("nanokvm-agent: {error}");
        std::process::exit(1);
    }
    #[cfg(any(windows, target_os = "macos"))]
    supervisor::limit_log();
    #[cfg(target_os = "linux")]
    {
        // Without systemd, this process keeps the service running, and the
        // service is a child process.
        if supervisor::keeper::needed() {
            std::process::exit(supervisor::keeper::run());
        }
        if supervisor::keeper::kept() {
            supervisor::limit_log();
        }
    }

    let shutdown = Arc::new(AtomicBool::new(false));
    let handler_flag = shutdown.clone();
    ctrlc::set_handler(move || handler_flag.store(true, Ordering::Relaxed))
        .expect("install the shutdown handler");
    #[cfg(windows)]
    supervisor::windows::watch_stop_requests(&shutdown);
    serve(&shutdown);
}

/// Serves one KVM session after another until the process is asked to stop.
fn serve(shutdown: &AtomicBool) {
    eprintln!("nanokvm-agent {} running", protocol::SENDER_VERSION);
    #[cfg(target_os = "linux")]
    let mut usb_access = usb_access::UsbAccess::default();
    let mut log = ErrorLog::default();
    services::received::discard();
    while !shutdown.load(Ordering::Relaxed) {
        let Err(mut error) = session::run(shutdown) else {
            continue;
        };
        #[cfg(target_os = "linux")]
        if error.is::<protocol::UsbAccessDenied>() {
            log.write(&error.to_string(), Instant::now());
            if !usb_access.offer(shutdown) {
                sleep_unless_stopped(shutdown, RECONNECT_DELAY);
            }
            continue;
        }
        if let Some(protocol::NotApproved(kvm)) = error.downcast_ref() {
            match approval::wait_for_approval(kvm, shutdown) {
                Ok(()) => continue,
                Err(failure) => error = failure,
            }
        }
        log.write(&error.to_string(), Instant::now());
        sleep_unless_stopped(shutdown, RECONNECT_DELAY);
    }
    services::received::discard();
}

/// The errors that end an attempt to serve a KVM. Without a KVM the same
/// error comes back every `RECONNECT_DELAY`, and the log has it one time.
#[derive(Default)]
struct ErrorLog {
    last: Option<(String, Instant)>,
}

impl ErrorLog {
    /// An error counts as the one before it while it keeps coming back
    /// within this time. After a session that ran for longer, the log says
    /// it again.
    const REPEAT: Duration = Duration::from_secs(10);

    fn write(&mut self, error: &str, now: Instant) {
        if !self.repeats(error, now) {
            eprintln!("nanokvm-agent: {error}");
        }
    }

    fn repeats(&mut self, error: &str, now: Instant) -> bool {
        let repeats = self
            .last
            .as_ref()
            .is_some_and(|(last, at)| last == error && now.duration_since(*at) < Self::REPEAT);
        self.last = Some((error.to_owned(), now));
        repeats
    }
}

fn sleep_unless_stopped(shutdown: &AtomicBool, duration: Duration) {
    let deadline = Instant::now() + duration;
    while !shutdown.load(Ordering::Relaxed) {
        let remaining = deadline.saturating_duration_since(Instant::now());
        if remaining.is_zero() {
            break;
        }
        thread::sleep(remaining.min(session::CONTROL_POLL));
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn an_error_that_keeps_coming_back_is_logged_one_time() {
        let mut log = ErrorLog::default();
        let start = Instant::now();
        let at = |seconds| start + Duration::from_secs(seconds);
        assert!(!log.repeats("no KVM", at(0)));
        // The error comes back every two seconds for as long as no KVM is
        // attached.
        for seconds in (2..60).step_by(2) {
            assert!(log.repeats("no KVM", at(seconds)));
        }
        assert!(!log.repeats("handshake failed", at(60)));
        assert!(!log.repeats("no KVM", at(62)));
        // The same error after a session that ran for a minute.
        assert!(!log.repeats("no KVM", at(122)));
    }
}
