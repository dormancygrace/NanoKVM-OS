//! The computer's sensors for the KVM: temperatures, voltages, fans, load,
//! memory and disks, as the JSON report of docs/HOST-SENSORS.md. The KVM
//! asks for them in session.config, and nothing is read before that.
//!
//! The readings themselves come from the sensors agent. On Linux it is a
//! script that this program carries and runs as a child process, as the
//! desktop user. On Windows the hardware is open only to the system account,
//! so the sensors agent runs there as a task of its own and offers its last
//! report on a named pipe. On macOS this program reads them itself (`macos`).

/// The largest payload one message of the protocol takes.
const MAX_REPORT: usize = 64 << 10;

/// Reads the reports while it is started.
#[derive(Default)]
pub struct Sensors {
    source: Option<source::Source>,
}

impl Sensors {
    /// Starts to read reports, each of which goes to `report`.
    pub fn start(&mut self, report: impl Fn(String) + Send + 'static) {
        if self.source.is_some() {
            return;
        }
        self.source = source::Source::start(move |line: &str| {
            if let Some(line) = fitted(line, MAX_REPORT) {
                report(line);
            }
        })
        .inspect_err(|error| eprintln!("nanokvm-agent: sensors not available: {error}"))
        .ok();
    }

    pub fn stop(&mut self) {
        self.source = None;
    }
}

/// The report cut to `limit` bytes: a computer with very many sensors sends
/// those that fit. The list of sensors is the last member of a report. None
/// for text that is not a report.
fn fitted(line: &str, limit: usize) -> Option<String> {
    const END: &str = "]}";
    let line = line.trim();
    if !line.starts_with('{') || !line.ends_with(END) {
        return None;
    }
    if line.len() <= limit {
        return Some(line.to_owned());
    }
    // Reports are ASCII; a byte limit inside a character finds no report.
    let head = line.get(..limit - END.len())?;
    let last = head.rfind("},{")?;
    Some(format!("{}{END}", &head[..=last]))
}

#[cfg(target_os = "macos")]
mod macos;
#[cfg(target_os = "macos")]
use macos as source;

#[cfg(target_os = "linux")]
mod source {
    use std::{
        io::{self, BufRead, BufReader, Read},
        os::unix::process::CommandExt,
        process::{Child, Command, Stdio},
        thread,
    };

    const SCRIPT: &str = include_str!("../../../linux/nanokvm-sensors.sh");
    /// A line longer than this is not a report.
    const MAX_LINE: u64 = 1 << 20;

    /// The sensors script. It gets a process group of its own, so its end
    /// takes the tools that it waits for along, and SIGTERM when this
    /// program dies.
    pub struct Source(Child);

    impl Source {
        pub fn start(report: impl Fn(&str) + Send + 'static) -> io::Result<Self> {
            let mut command = Command::new("sh");
            command
                .args(["-c", SCRIPT, "nanokvm-sensors", "print"])
                .stdin(Stdio::null())
                .stdout(Stdio::piped())
                .stderr(Stdio::null())
                .process_group(0);
            // SAFETY: prctl is async-signal-safe. The signal comes when the
            // thread that started the child ends: the session's thread, whose
            // end is the end of the session.
            unsafe {
                command.pre_exec(|| {
                    if libc::prctl(libc::PR_SET_PDEATHSIG, libc::SIGTERM) < 0 {
                        return Err(io::Error::last_os_error());
                    }
                    Ok(())
                });
            }
            let mut child = command.spawn()?;
            let output = child.stdout.take().expect("the output is piped");
            thread::Builder::new()
                .name("sensors".into())
                .spawn(move || {
                    let mut output = BufReader::new(output);
                    let mut line = String::new();
                    loop {
                        line.clear();
                        match (&mut output).take(MAX_LINE).read_line(&mut line) {
                            Ok(read) if read > 0 => report(&line),
                            _ => return,
                        }
                    }
                })?;
            Ok(Self(child))
        }
    }

    impl Drop for Source {
        fn drop(&mut self) {
            // SAFETY: the child is not reaped yet, so its group is still its
            // own.
            unsafe { libc::kill(-(self.0.id() as libc::pid_t), libc::SIGTERM) };
            let _ = self.0.wait();
        }
    }
}

#[cfg(windows)]
mod source {
    use std::{
        fs::OpenOptions,
        io::{self, Read},
        os::windows::fs::OpenOptionsExt,
        sync::mpsc,
        thread,
        time::Duration,
    };
    use winapi::um::winbase::{SECURITY_IDENTIFICATION, SECURITY_SQOS_PRESENT};

    /// The sensors agent answers each connection with its last report.
    const PIPE: &str = r"\\.\pipe\nanokvm-sensors";
    const INTERVAL: Duration = Duration::from_secs(5);
    /// The pause after a connection that failed: the agent is starting, or
    /// it answers another reader.
    const RETRY: Duration = Duration::from_secs(1);
    const MAX_READ: u64 = 1 << 20;

    pub struct Source(Option<(mpsc::Sender<()>, thread::JoinHandle<()>)>);

    impl Source {
        pub fn start(report: impl Fn(&str) + Send + 'static) -> io::Result<Self> {
            let (stop, stopped) = mpsc::channel::<()>();
            let thread = thread::Builder::new()
                .name("sensors".into())
                .spawn(move || {
                    let mut last = String::new();
                    let mut failed = false;
                    loop {
                        let wait = match read() {
                            Ok(line) => {
                                failed = false;
                                // The same report again is an agent that
                                // hangs: the KVM must see it age.
                                if line != last {
                                    report(&line);
                                    last = line;
                                }
                                INTERVAL
                            }
                            Err(error) => {
                                if !failed {
                                    eprintln!("nanokvm-agent: no sensors yet: {error}");
                                }
                                failed = true;
                                RETRY
                            }
                        };
                        if stopped.recv_timeout(wait) != Err(mpsc::RecvTimeoutError::Timeout) {
                            return;
                        }
                    }
                })?;
            Ok(Self(Some((stop, thread))))
        }
    }

    impl Drop for Source {
        fn drop(&mut self) {
            if let Some((stop, thread)) = self.0.take() {
                drop(stop);
                let _ = thread.join();
            }
        }
    }

    /// The last report. The program at the other end may learn who asks,
    /// and may not act as that user.
    fn read() -> io::Result<String> {
        let mut line = String::new();
        OpenOptions::new()
            .read(true)
            .security_qos_flags(SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION)
            .open(PIPE)?
            .take(MAX_READ)
            .read_to_string(&mut line)?;
        Ok(line)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_report_that_is_too_long_loses_its_last_sensors() {
        let report = r#"{"v":1,"sensors":[{"a":1},{"b":2},{"c":3}]}"#;
        assert_eq!(fitted(report, 1000).as_deref(), Some(report));
        assert_eq!(
            fitted(&format!("{report}\n"), 1000).as_deref(),
            Some(report)
        );
        assert_eq!(
            fitted(report, report.len() - 1).as_deref(),
            Some(r#"{"v":1,"sensors":[{"a":1},{"b":2}]}"#)
        );
        assert_eq!(
            fitted(report, 30).as_deref(),
            Some(r#"{"v":1,"sensors":[{"a":1}]}"#)
        );
        assert_eq!(fitted(report, 20), None);
        assert_eq!(fitted("sh: not found", 1000), None);
        assert_eq!(fitted("", 1000), None);
    }

    /// The script that this program carries, or its own readings on macOS, on
    /// the computer that runs the test.
    #[cfg(unix)]
    #[test]
    fn the_source_reports_until_it_is_stopped() {
        use std::{sync::mpsc, time::Duration};
        let (reports, received) = mpsc::channel();
        let mut sensors = Sensors::default();
        sensors.start(move |report| {
            let _ = reports.send(report);
        });
        let report = received.recv_timeout(Duration::from_secs(60)).unwrap();
        let report: serde_json::Value = serde_json::from_str(&report).unwrap();
        assert_eq!(report["v"], 1);
        assert!(report["sensors"].is_array());
        sensors.stop();
        // The thread ends with the source and drops its sender.
        assert_eq!(
            received
                .iter()
                .inspect(|report| assert!(!report.is_empty()))
                .count(),
            0
        );
    }
}
