//! How the agent runs under the operating system. It runs in the desktop
//! user's session, started by the OS: a systemd user unit on Linux, a
//! launchd agent on macOS, and a scheduled task on Windows. The OS owns startup, restart and logs; the KVM
//! owns every access setting. A Linux computer without systemd has no such
//! service manager, and `keeper` does those jobs there. Task Scheduler does
//! not start a failed program again, so on Windows the agent's own program
//! does that job (see `windows::keep`).
//!
//! The OS starts the agent with `--run`. On Linux and macOS, `--install`
//! registers it for the user who runs it; on Windows the setup program
//! registers it for every user.
//!
//! An agent that is asked to stop ends its session with session.close, so
//! the KVM drops the session at once. On Linux and macOS the service manager
//! asks with a signal. Windows has no signal for a program without a console;
//! `windows` holds what replaces it, and `--stop` asks from the command line.

#[cfg(target_os = "linux")]
pub mod keeper;
#[cfg(target_os = "linux")]
pub mod linux;
#[cfg(target_os = "macos")]
mod macos;
pub mod removal;
#[cfg(target_os = "linux")]
mod unit_files;
#[cfg(windows)]
pub mod windows;

use crate::{approval::PinStore, protocol::Fingerprint};
#[cfg(target_os = "macos")]
use macos as platform;
use std::{error::Error, ffi::OsString};

#[cfg(not(windows))]
const USAGE: &str = "usage: nanokvm-agent [--install | --uninstall | --run | \
                     --approve-kvm <fingerprint> | --forget-kvm <fingerprint> | --version]";
#[cfg(windows)]
const USAGE: &str = "usage: nanokvm-agent [--run | --stop | --approve-kvm <fingerprint> | \
                     --forget-kvm <fingerprint> | --version]";

/// What the user sees after opening the program, where the window of the
/// Windows setup does not say it.
const OPENED: &str = "NanoKVM OS Agent is running, and starts each time you sign in.";

fn opened_text(error: Option<&str>) -> String {
    match error {
        None => OPENED.into(),
        Some(error) => format!("NanoKVM OS Agent could not start: {error}."),
    }
}

/// What this invocation does.
#[derive(Debug, PartialEq, Eq)]
pub enum Action {
    /// Start the service, and show the user the result.
    Open,
    /// Serve the KVM until stopped. The registered service runs this.
    Run,
    /// Ask this user's running agent to end its session and exit, and wait
    /// until it has. The registration stays, so the service starts again at
    /// the next sign-in.
    #[cfg(windows)]
    Stop,
    /// Register and start the service without a message; for installers.
    #[cfg(unix)]
    Install,
    #[cfg(unix)]
    Uninstall,
    /// Print the version.
    Version,
    /// Add a KVM to the user's approved list.
    ApproveKvm(Fingerprint),
    /// Remove a KVM from the user's approved list.
    ForgetKvm(Fingerprint),
    /// Show the approval dialog with this text; the service runs it as a
    /// separate process.
    #[cfg(windows)]
    ApprovalDialog(String),
    /// Install the udev rule that lets desktop users open the KVM. Needs
    /// root.
    #[cfg(target_os = "linux")]
    InstallUsbAccess,
}

impl Action {
    /// The action for the arguments after the program name.
    pub fn from_args(args: &[OsString]) -> Result<Self, String> {
        let args: Vec<&str> = args
            .iter()
            .map(|arg| arg.to_str().unwrap_or_default())
            .collect();
        match args[..] {
            [] => Ok(Self::Open),
            ["--run"] => Ok(Self::Run),
            ["--version"] => Ok(Self::Version),
            #[cfg(windows)]
            ["--stop"] => Ok(Self::Stop),
            ["--approve-kvm", kvm] => Ok(Self::ApproveKvm(Fingerprint::parse(kvm)?)),
            ["--forget-kvm", kvm] => Ok(Self::ForgetKvm(Fingerprint::parse(kvm)?)),
            #[cfg(windows)]
            ["--approval-dialog", text] => Ok(Self::ApprovalDialog(text.into())),
            #[cfg(unix)]
            ["--install"] => Ok(Self::Install),
            #[cfg(unix)]
            ["--uninstall"] => Ok(Self::Uninstall),
            #[cfg(target_os = "linux")]
            [linux::USB_ACCESS_FLAG] => Ok(Self::InstallUsbAccess),
            _ => Err(USAGE.into()),
        }
    }

    /// Performs an administrative action; returns the process exit code.
    pub fn perform(self) -> i32 {
        let result: Result<(), Box<dyn Error>> = match self {
            Self::Open => {
                let result = platform::open();
                match &result {
                    Ok(()) => platform::tell_opened(None),
                    Err(error) => platform::tell_opened(Some(&error.to_string())),
                }
                result
            }
            Self::Run => Ok(()),
            Self::Version => {
                println!("{}", crate::protocol::SENDER_VERSION);
                Ok(())
            }
            #[cfg(windows)]
            Self::Stop => windows::stop_sender(),
            #[cfg(unix)]
            Self::Install => platform::install(true),
            #[cfg(unix)]
            Self::Uninstall => platform::install(false),
            Self::ApproveKvm(kvm) => approve_kvm(&kvm),
            Self::ForgetKvm(kvm) => forget_kvm(&kvm),
            #[cfg(windows)]
            Self::ApprovalDialog(text) => {
                return if crate::approval::message_box(&text) {
                    0
                } else {
                    1
                };
            }
            #[cfg(target_os = "linux")]
            Self::InstallUsbAccess => linux::install_usb_access(),
        };
        match result {
            Ok(()) => 0,
            Err(error) => {
                eprintln!("nanokvm-agent: {error}");
                1
            }
        }
    }
}

fn approve_kvm(kvm: &Fingerprint) -> Result<(), Box<dyn Error>> {
    refuse_root("approve a KVM")?;
    PinStore::for_user()?.approve(kvm)?;
    println!("approved the KVM {kvm}");
    Ok(())
}

fn forget_kvm(kvm: &Fingerprint) -> Result<(), Box<dyn Error>> {
    refuse_root("forget a KVM")?;
    if !PinStore::for_user()?.forget(kvm)? {
        return Err(format!("the KVM {kvm} is not approved").into());
    }
    println!("forgot the KVM {kvm}");
    Ok(())
}

/// The service reads the settings of the desktop user, so a command run
/// with sudo would change root's settings instead.
#[cfg_attr(windows, allow(unused_variables))]
fn refuse_root(action: &str) -> Result<(), Box<dyn Error>> {
    #[cfg(unix)]
    if unsafe { libc::geteuid() } == 0 {
        return Err(format!("{action} as the desktop user, without sudo").into());
    }
    Ok(())
}

/// Runs a program and fails unless it exits successfully.
#[cfg(unix)]
fn run(program: &str, args: &[&str]) -> Result<(), String> {
    let status = std::process::Command::new(program)
        .args(args)
        .status()
        .map_err(|error| format!("could not run {program}: {error}"))?;
    if !status.success() {
        return Err(format!("{program} exited with {status}"));
    }
    Ok(())
}

/// Replaces the program: a file that runs cannot be written to.
#[cfg(unix)]
fn copy_program(from: &std::path::Path, to: &std::path::Path) -> Result<(), Box<dyn Error>> {
    if std::fs::canonicalize(to).is_ok_and(|installed| installed == from) {
        return Ok(());
    }
    std::fs::create_dir_all(to.parent().ok_or("the program has no folder")?)?;
    let partial = to.with_extension("new");
    let copied = std::fs::copy(from, &partial)
        .and_then(|_| {
            std::fs::set_permissions(
                &partial,
                std::os::unix::fs::PermissionsExt::from_mode(0o755),
            )
        })
        .and_then(|()| std::fs::rename(&partial, to));
    if copied.is_err() {
        let _ = std::fs::remove_file(&partial);
    }
    copied.map_err(|error| format!("could not install {}: {error}", to.display()).into())
}

/// Writes a file that registers the service, with its folder.
#[cfg(unix)]
fn write(file: &std::path::Path, text: &str) -> Result<(), Box<dyn Error>> {
    std::fs::create_dir_all(file.parent().ok_or("a registration file has no folder")?)?;
    Ok(std::fs::write(file, text)?)
}

#[cfg(target_os = "linux")]
mod platform {
    use super::{copy_program, keeper, refuse_root, run, unit_files, write, Error};
    use std::{
        fs,
        path::{Path, PathBuf},
    };

    const UNIT: &str = unit_files::SYSTEMD_UNIT;

    /// The files that register the service for this user.
    struct Registration {
        unit: PathBuf,
        autostart: PathBuf,
        /// The copy of the program that the service runs. The program that
        /// the user starts may be on the KVM's helper disk.
        folder: PathBuf,
    }

    impl Registration {
        fn of_user() -> Result<Self, Box<dyn Error>> {
            let config = dirs::config_dir().ok_or("no user configuration directory")?;
            let data = dirs::data_dir().ok_or("no user data directory")?;
            Ok(Self {
                unit: config.join("systemd/user").join(UNIT),
                autostart: config.join("autostart").join(unit_files::AUTOSTART_FILE),
                folder: data.join("nanokvm-agent"),
            })
        }
    }

    /// The program that the service runs, when it is installed.
    pub fn installed() -> Result<PathBuf, Box<dyn Error>> {
        Ok(Registration::of_user()?.folder.join("nanokvm-agent"))
    }

    /// What the program does when a user opens it.
    pub fn open() -> Result<(), Box<dyn Error>> {
        install(true)
    }

    /// Registers the service for this user and starts it, or removes the
    /// registration and the program.
    pub fn install(enable: bool) -> Result<(), Box<dyn Error>> {
        refuse_root("install the service")?;
        let registration = Registration::of_user()?;
        if enable {
            let program = register(&registration)?;
            return start(&program);
        }
        if registration.autostart.exists() {
            fs::remove_file(&registration.autostart)?;
        }
        if registration.unit.exists() {
            if keeper::systemd() {
                remove_user_unit(&registration.unit)?;
            } else {
                fs::remove_file(&registration.unit)?;
            }
        }
        keeper::stop()?;
        if registration.folder.exists() {
            fs::remove_dir_all(&registration.folder)?;
        }
        Ok(())
    }

    /// Copies the program to the user's folder and registers the copy with a
    /// unit and an autostart entry. A computer without systemd gets no unit
    /// (see `keeper`). Returns the registered program.
    fn register(registration: &Registration) -> Result<PathBuf, Box<dyn Error>> {
        let program = registration.folder.join("nanokvm-agent");
        copy_program(&std::env::current_exe()?, &program)?;
        let name = program.to_str().ok_or("executable path is not UTF-8")?;
        let autostart = if keeper::systemd() {
            point_unit(&registration.unit, name)?;
            run("systemctl", &["--user", "enable", UNIT])?;
            unit_files::autostart_entry()
        } else {
            unit_files::autostart_entry_without_systemd(name)?
        };
        write(&registration.autostart, &autostart)?;
        Ok(program)
    }

    /// Makes the unit start the program. If systemd does not take the new
    /// unit, the earlier unit file comes back, so the file and systemd
    /// agree about what the unit starts.
    fn point_unit(unit: &Path, program: &str) -> Result<(), Box<dyn Error>> {
        let text = unit_files::systemd_unit(program)?;
        let earlier = fs::read(unit).ok();
        write(unit, &text)?;
        if let Err(error) = run("systemctl", &["--user", "daemon-reload"]) {
            let _ = match earlier {
                Some(earlier) => fs::write(unit, earlier),
                None => fs::remove_file(unit),
            };
            return Err(error.into());
        }
        Ok(())
    }

    fn remove_user_unit(unit: &Path) -> Result<(), Box<dyn Error>> {
        run("systemctl", &["--user", "disable", "--now", UNIT])?;
        fs::remove_file(unit)?;
        run("systemctl", &["--user", "daemon-reload"]).map_err(Into::into)
    }

    /// Restarts the service with the session's display variables. Without
    /// systemd, a keeper that this process starts has those variables.
    fn start(program: &Path) -> Result<(), Box<dyn Error>> {
        if !keeper::systemd() {
            return keeper::start(program);
        }
        let mut args = vec!["--user", "import-environment"];
        args.extend(unit_files::SESSION_VARIABLES);
        run("systemctl", &args)?;
        run("systemctl", &["--user", "restart", UNIT]).map_err(Into::into)
    }

    /// Prints whether the program opened, or shows it as a desktop
    /// notification when a file manager started the program. `perform` also
    /// prints errors to stderr.
    pub fn tell_opened(error: Option<&str>) {
        use std::io::IsTerminal;
        let text = &super::opened_text(error);
        if std::io::stdout().is_terminal() {
            if error.is_none() {
                println!("{text}");
            }
            return;
        }
        let mut arguments = vec!["opened"];
        arguments.extend(error);
        let shown = super::linux::window(&arguments)
            .is_some_and(|mut window| window.status().is_ok_and(|status| status.success()));
        if shown {
            return;
        }
        let urgency = if error.is_some() {
            "critical"
        } else {
            "normal"
        };
        let _ = std::process::Command::new("notify-send")
            .args(["--urgency", urgency, "NanoKVM OS Agent", text])
            .status();
    }
}

#[cfg(windows)]
mod platform {
    use super::Error;

    /// The setup program registers the service. A user who opens the
    /// program starts it when it does not run.
    pub fn open() -> Result<(), Box<dyn Error>> {
        if !super::windows::running()? {
            std::process::Command::new(std::env::current_exe()?)
                .arg("--run")
                .spawn()?;
        }
        Ok(())
    }

    /// Shows whether the program opened, in the window of the setup's
    /// program, which is installed beside this one. Without it, in a message
    /// box.
    pub fn tell_opened(error: Option<&str>) {
        use winapi::um::winuser::{
            MessageBoxW, SetProcessDPIAware, MB_ICONERROR, MB_ICONINFORMATION, MB_OK,
        };
        if window(error).is_ok_and(|status| status.success()) {
            return;
        }
        let text = &super::opened_text(error);
        let wide = |text: &str| -> Vec<u16> { text.encode_utf16().chain([0]).collect() };
        let icon = if error.is_some() {
            MB_ICONERROR
        } else {
            MB_ICONINFORMATION
        };
        unsafe {
            // Without it Windows scales the text up as a picture.
            SetProcessDPIAware();
            MessageBoxW(
                std::ptr::null_mut(),
                wide(text).as_ptr(),
                wide("NanoKVM OS Agent").as_ptr(),
                MB_OK | icon,
            );
        }
    }

    fn window(error: Option<&str>) -> std::io::Result<std::process::ExitStatus> {
        use std::os::windows::process::CommandExt;
        let program = std::env::current_exe()?.with_file_name("nanokvm-sensors.exe");
        std::process::Command::new(program)
            .arg("opened")
            .args(error)
            // It is a console program: without a console window.
            .creation_flags(winapi::um::winbase::CREATE_NO_WINDOW)
            .status()
    }
}

/// The size at which the service log starts again. The log before it stays
/// beside it as `service.log.1`, so the two have at most twice this size.
const LOG_LIMIT: u64 = 8 * 1024 * 1024;

/// Points standard output and error at the service log. A scheduled task has
/// no console.
#[cfg(windows)]
pub fn open_log() -> Result<(), Box<dyn Error>> {
    let path = log_path()?;
    if let Some(dir) = path.parent() {
        std::fs::create_dir_all(dir)?;
    }
    let log = point_streams_at(&path)?;
    lock_logs().current = Some(log);
    Ok(())
}

/// Appends one line to the service log, and holds the log open only for
/// that time. The keeper writes with this: a log that it held open would be
/// in the way when the sender starts the log again (see
/// `start_log_again_if_large`). A line that cannot be written is lost.
#[cfg(windows)]
pub fn append_to_log(line: &str) {
    use std::io::Write;
    let Ok(path) = log_path() else { return };
    if let Ok(mut log) = std::fs::File::options()
        .create(true)
        .append(true)
        .open(path)
    {
        let _ = writeln!(log, "nanokvm-agent: {line}");
    }
}

/// The handles of the log that the streams write to and of the log before
/// it, which is `service.log.1`.
#[cfg(windows)]
struct Logs {
    current: Option<std::fs::File>,
    previous: Option<std::fs::File>,
}

#[cfg(windows)]
static LOGS: std::sync::Mutex<Logs> = std::sync::Mutex::new(Logs {
    current: None,
    previous: None,
});

#[cfg(windows)]
fn lock_logs() -> std::sync::MutexGuard<'static, Logs> {
    LOGS.lock()
        .unwrap_or_else(std::sync::PoisonError::into_inner)
}

/// Keeps the service log under `LOG_LIMIT` for the life of the process.
/// Under systemd, Linux has no such log: the journal collects the streams
/// and limits itself.
pub fn limit_log() {
    const INTERVAL: std::time::Duration = std::time::Duration::from_secs(600);
    std::thread::spawn(|| loop {
        if let Err(error) = start_log_again_if_large() {
            eprintln!("nanokvm-agent: the log could not start again: {error}");
        }
        std::thread::sleep(INTERVAL);
    });
}

#[cfg(windows)]
fn start_log_again_if_large() -> Result<(), Box<dyn Error>> {
    let path = log_path()?;
    let mut logs = lock_logs();
    // A thread that wrote while the log started again could still hold the
    // handle of the log before it, so that handle stayed open. One check
    // later no thread writes to it. It closes here, before the rename, so
    // that the rename replaces a file that nothing holds open.
    logs.previous = None;
    if let Some(log) = start_log_again(&path, LOG_LIMIT, || point_streams_at(&path))? {
        logs.previous = logs.current.replace(log);
    }
    Ok(())
}

#[cfg(unix)]
fn start_log_again_if_large() -> Result<(), Box<dyn Error>> {
    let path = log_path()?;
    // The keeper, or launchd on macOS, points the streams at the log. A run
    // from a terminal keeps the streams it has.
    if stream_is(libc::STDERR_FILENO, &path) {
        let streams = [libc::STDOUT_FILENO, libc::STDERR_FILENO];
        start_log_again(&path, LOG_LIMIT, || point_streams_at(&path, &streams))?;
    }
    Ok(())
}

/// Moves a log of more than `limit` bytes aside and calls `reopen`, which
/// points the streams at a new log; None when the log is not that large.
/// When `reopen` fails, the streams still write to the old log, so it gets
/// its name back and the next check tries again.
fn start_log_again<T>(
    log: &std::path::Path,
    limit: u64,
    reopen: impl FnOnce() -> std::io::Result<T>,
) -> std::io::Result<Option<T>> {
    if !set_log_aside(log, limit)? {
        return Ok(None);
    }
    match reopen() {
        Ok(opened) => Ok(Some(opened)),
        Err(error) => {
            std::fs::rename(previous_log(log), log)?;
            Err(error)
        }
    }
}

/// The name of the log before the current one.
fn previous_log(log: &std::path::Path) -> std::path::PathBuf {
    let mut previous = log.as_os_str().to_owned();
    previous.push(".1");
    previous.into()
}

/// Moves a log of more than `limit` bytes to its `.1` name, in place of the
/// log before it; true when it moved. The streams that write to it can stay
/// open.
fn set_log_aside(log: &std::path::Path, limit: u64) -> std::io::Result<bool> {
    match std::fs::metadata(log) {
        Ok(metadata) if metadata.len() > limit => {}
        Ok(_) => return Ok(false),
        Err(error) if error.kind() == std::io::ErrorKind::NotFound => return Ok(false),
        Err(error) => return Err(error),
    }
    std::fs::rename(log, previous_log(log))?;
    Ok(true)
}

/// Opens the log and makes it the standard output and error. The streams
/// use the handle of the file that this returns.
#[cfg(windows)]
fn point_streams_at(log: &std::path::Path) -> std::io::Result<std::fs::File> {
    use std::{fs::File, os::windows::io::AsRawHandle};
    use winapi::um::{
        processenv::SetStdHandle,
        winbase::{STD_ERROR_HANDLE, STD_OUTPUT_HANDLE},
    };
    let file = File::options().create(true).append(true).open(log)?;
    for stream in [STD_ERROR_HANDLE, STD_OUTPUT_HANDLE] {
        if unsafe { SetStdHandle(stream, file.as_raw_handle() as _) } == 0 {
            return Err(std::io::Error::last_os_error());
        }
    }
    Ok(file)
}

/// Opens the log and makes it the file behind each of `streams`.
#[cfg(unix)]
fn point_streams_at(log: &std::path::Path, streams: &[std::os::fd::RawFd]) -> std::io::Result<()> {
    use std::os::fd::AsRawFd;
    let file = std::fs::File::options()
        .create(true)
        .append(true)
        .open(log)?;
    for &stream in streams {
        if unsafe { libc::dup2(file.as_raw_fd(), stream) } < 0 {
            return Err(std::io::Error::last_os_error());
        }
    }
    Ok(())
}

/// Whether `stream` writes to `file`.
#[cfg(unix)]
fn stream_is(stream: std::os::fd::RawFd, file: &std::path::Path) -> bool {
    use std::os::{fd::FromRawFd, unix::fs::MetadataExt};
    // The stream stays open: this only looks at it.
    let stream = std::mem::ManuallyDrop::new(unsafe { std::fs::File::from_raw_fd(stream) });
    match (stream.metadata(), std::fs::metadata(file)) {
        (Ok(stream), Ok(file)) => stream.dev() == file.dev() && stream.ino() == file.ino(),
        _ => false,
    }
}

#[cfg(windows)]
fn log_path() -> Result<std::path::PathBuf, Box<dyn Error>> {
    Ok(dirs::data_local_dir()
        .ok_or("no local data directory")?
        .join("NanoKVM OS Agent/logs/service.log"))
}

/// The log on a computer without systemd.
#[cfg(target_os = "linux")]
fn log_path() -> Result<std::path::PathBuf, Box<dyn Error>> {
    keeper::log_path()
}

#[cfg(target_os = "macos")]
use macos::log_path;

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_large_log_moves_aside_while_a_stream_writes_to_it() {
        use std::io::Write;
        let dir = std::env::temp_dir().join(format!("log-aside-{}", std::process::id()));
        let _ = std::fs::remove_dir_all(&dir);
        std::fs::create_dir_all(&dir).unwrap();
        let (log, previous) = (dir.join("service.log"), dir.join("service.log.1"));
        assert!(!set_log_aside(&log, 5).unwrap());
        std::fs::write(&previous, "the log before").unwrap();
        let mut stream = std::fs::File::options()
            .create(true)
            .append(true)
            .open(&log)
            .unwrap();
        stream.write_all(b"before").unwrap();
        assert!(!set_log_aside(&log, 6).unwrap());
        assert!(set_log_aside(&log, 5).unwrap());
        assert!(!log.exists());
        assert_eq!(std::fs::read(&previous).unwrap(), b"before");
        std::fs::remove_dir_all(&dir).unwrap();
    }

    #[test]
    fn a_log_whose_new_file_does_not_open_keeps_its_name() {
        let dir = std::env::temp_dir().join(format!("log-again-{}", std::process::id()));
        let _ = std::fs::remove_dir_all(&dir);
        std::fs::create_dir_all(&dir).unwrap();
        let (log, previous) = (dir.join("service.log"), dir.join("service.log.1"));
        std::fs::write(&log, "before").unwrap();
        let no_handle = || Err::<(), _>(std::io::Error::other("no file handle is free"));
        assert!(start_log_again(&log, 5, no_handle).is_err());
        assert_eq!(std::fs::read(&log).unwrap(), b"before");
        assert!(!previous.exists());
        // The next check finds the large log under its name and tries again.
        assert_eq!(start_log_again(&log, 5, || Ok(1)).unwrap(), Some(1));
        assert_eq!(std::fs::read(&previous).unwrap(), b"before");
        std::fs::remove_dir_all(&dir).unwrap();
    }

    #[cfg(unix)]
    #[test]
    fn the_streams_follow_the_log_that_starts_again() {
        use std::{io::Write, os::fd::AsRawFd};
        let dir = std::env::temp_dir().join(format!("log-streams-{}", std::process::id()));
        let _ = std::fs::remove_dir_all(&dir);
        std::fs::create_dir_all(&dir).unwrap();
        let (log, previous) = (dir.join("service.log"), dir.join("service.log.1"));
        let mut stream = std::fs::File::options()
            .create(true)
            .append(true)
            .open(&log)
            .unwrap();
        stream.write_all(b"before").unwrap();
        assert!(stream_is(stream.as_raw_fd(), &log));
        assert!(set_log_aside(&log, 5).unwrap());
        assert!(stream_is(stream.as_raw_fd(), &previous));
        point_streams_at(&log, &[stream.as_raw_fd()]).unwrap();
        stream.write_all(b"after").unwrap();
        assert!(stream_is(stream.as_raw_fd(), &log));
        assert_eq!(std::fs::read(&previous).unwrap(), b"before");
        assert_eq!(std::fs::read(&log).unwrap(), b"after");
        std::fs::remove_dir_all(&dir).unwrap();
    }

    fn action(args: &[&str]) -> Result<Action, String> {
        let args: Vec<OsString> = args.iter().map(OsString::from).collect();
        Action::from_args(&args)
    }

    #[test]
    fn a_flag_is_the_only_argument() {
        assert_eq!(action(&[]), Ok(Action::Open));
        assert_eq!(action(&["--run"]), Ok(Action::Run));
        #[cfg(windows)]
        assert_eq!(action(&["--stop"]), Ok(Action::Stop));
        #[cfg(not(windows))]
        assert_eq!(action(&["--stop"]), Err(USAGE.into()));
        #[cfg(unix)]
        {
            assert_eq!(action(&["--install"]), Ok(Action::Install));
            assert_eq!(action(&["--uninstall"]), Ok(Action::Uninstall));
        }
        #[cfg(target_os = "linux")]
        assert_eq!(
            action(&[linux::USB_ACCESS_FLAG]),
            Ok(Action::InstallUsbAccess)
        );
        assert_eq!(action(&["--run", "extra"]), Err(USAGE.into()));
        assert_eq!(action(&["--invalid"]), Err(USAGE.into()));
    }

    #[test]
    fn kvm_flags_take_a_fingerprint() {
        let kvm = "34:75:0F:98:BD:59:FC:FC";
        let fingerprint = Fingerprint::parse(kvm).unwrap();
        assert_eq!(
            action(&["--approve-kvm", kvm]),
            Ok(Action::ApproveKvm(fingerprint))
        );
        assert_eq!(
            action(&["--forget-kvm", kvm]),
            Ok(Action::ForgetKvm(fingerprint))
        );
        assert!(action(&["--approve-kvm", "34:75"]).is_err());
        assert_eq!(action(&["--approve-kvm"]), Err(USAGE.into()));
    }
}
