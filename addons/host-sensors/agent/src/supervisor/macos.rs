//! The service on macOS: a launchd agent of the user, in the session of the
//! desktop. launchd starts it when the user signs in and after a failure.
//!
//! Homebrew has a launchd agent of its own for the program that it installs
//! (`brew services`), so that program registers nothing here.

use super::{copy_program, refuse_root, run, write, Error};
use std::{
    fs,
    path::{Path, PathBuf},
    process::Command,
    thread,
    time::{Duration, Instant},
};

const LABEL: &str = "io.github.dormancygrace.nanokvm-agent";
/// The present name and the one of older versions.
const HOMEBREW_LABELS: [&str; 2] = ["sh.brew.nanokvm-agent", "homebrew.mxcl.nanokvm-agent"];
const LAUNCHCTL: &str = "/bin/launchctl";
/// Longest wait for launchd to end the agent. It kills one that does not end
/// by itself after 20 seconds.
const UNLOAD_TIMEOUT: Duration = Duration::from_secs(30);

/// Where the service is for this user.
struct Registration {
    plist: PathBuf,
    /// The copy of the program that the service runs. The program that the
    /// user starts may be on the KVM's helper disk.
    program: PathBuf,
    log: PathBuf,
}

impl Registration {
    fn of_user() -> Result<Self, Box<dyn Error>> {
        let home = dirs::home_dir().ok_or("no home directory")?;
        let data = dirs::data_dir().ok_or("no user data directory")?;
        Ok(Self {
            plist: home.join(format!("Library/LaunchAgents/{LABEL}.plist")),
            program: data.join("nanokvm-agent/nanokvm-agent"),
            log: log_path()?,
        })
    }
}

pub fn log_path() -> Result<PathBuf, Box<dyn Error>> {
    Ok(dirs::home_dir()
        .ok_or("no home directory")?
        .join("Library/Logs/NanoKVM OS Agent/service.log"))
}

/// The program that the service runs, when it is installed.
pub fn installed() -> Result<PathBuf, Box<dyn Error>> {
    Ok(Registration::of_user()?.program)
}

/// What the program does when a user opens it.
pub fn open() -> Result<(), Box<dyn Error>> {
    install(true)
}

/// Prints that the program opened. `perform` prints errors.
pub fn tell_opened(error: Option<&str>) {
    if error.is_none() {
        println!("{}", super::opened_text(error));
    }
}

/// Registers the service for this user and starts it, or removes the
/// registration and the program.
pub fn install(enable: bool) -> Result<(), Box<dyn Error>> {
    refuse_root("install the service")?;
    let registration = Registration::of_user()?;
    let domain = format!("gui/{}", unsafe { libc::getuid() });
    let service = format!("{domain}/{LABEL}");
    if !enable {
        unload(&service)?;
        return remove(&registration);
    }
    let current = fs::canonicalize(std::env::current_exe()?)?;
    if from_homebrew(&current) {
        return Err("Homebrew installed this program; start it with: \
                    brew services start nanokvm-agent"
            .into());
    }
    for label in HOMEBREW_LABELS {
        if loaded(&format!("{domain}/{label}"))? {
            return Err(
                "the agent from Homebrew is already running; to use this one instead, \
                 first run: brew services stop nanokvm-agent"
                    .into(),
            );
        }
    }
    copy_program(&current, &registration.program)?;
    let (program, log) = (utf8(&registration.program)?, utf8(&registration.log)?);
    write(&registration.plist, &plist(program, log))?;
    fs::create_dir_all(registration.log.parent().ok_or("the log has no folder")?)?;
    // Over SSH the user may have no desktop session, and no domain for it.
    if !loaded(&domain)? {
        println!("NanoKVM OS Agent starts when you sign in to the desktop.");
        return Ok(());
    }
    unload(&service)?;
    run(
        LAUNCHCTL,
        &["bootstrap", &domain, utf8(&registration.plist)?],
    )?;
    Ok(())
}

/// Removes the registration and the program. The program's folder also has
/// the list of the approved KVMs, which stays.
fn remove(registration: &Registration) -> Result<(), Box<dyn Error>> {
    for file in [&registration.plist, &registration.program] {
        if file.exists() {
            fs::remove_file(file)?;
        }
    }
    if let Some(folder) = registration.program.parent() {
        // Fails while something is in it.
        let _ = fs::remove_dir(folder);
    }
    Ok(())
}

/// Homebrew keeps each program in its Cellar and links to it from `bin`.
fn from_homebrew(program: &Path) -> bool {
    program.iter().any(|folder| folder == "Cellar")
}

fn utf8(path: &Path) -> Result<&str, &'static str> {
    path.to_str().ok_or("the home directory is not UTF-8")
}

/// Whether launchd has this domain or service.
fn loaded(target: &str) -> std::io::Result<bool> {
    let output = Command::new(LAUNCHCTL).args(["print", target]).output()?;
    Ok(output.status.success())
}

/// Ends the service and waits until launchd has removed it: `bootout`
/// returns first, and a new service cannot load while the old one is there.
fn unload(service: &str) -> Result<(), Box<dyn Error>> {
    if !loaded(service)? {
        return Ok(());
    }
    // It also fails when launchd needs time to end the service, so only
    // the wait below decides.
    let _ = Command::new(LAUNCHCTL)
        .args(["bootout", service])
        .output()?;
    let deadline = Instant::now() + UNLOAD_TIMEOUT;
    while loaded(service)? {
        if Instant::now() >= deadline {
            return Err("launchd did not end the running agent".into());
        }
        thread::sleep(Duration::from_millis(100));
    }
    Ok(())
}

/// The launchd agent. Aqua is the session of the desktop, not one over SSH.
/// `Interactive` keeps macOS from slowing the agent down as background work:
/// a person waits for its terminal and files.
fn plist(program: &str, log: &str) -> String {
    let (program, log) = (xml_escape(program), xml_escape(log));
    format!(
        r#"<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>Label</key><string>{LABEL}</string>
  <key>ProgramArguments</key><array><string>{program}</string><string>--run</string></array>
  <key>RunAtLoad</key><true/>
  <key>KeepAlive</key><dict><key>SuccessfulExit</key><false/></dict>
  <key>LimitLoadToSessionType</key><string>Aqua</string>
  <key>ProcessType</key><string>Interactive</string>
  <key>StandardOutPath</key><string>{log}</string>
  <key>StandardErrorPath</key><string>{log}</string>
</dict>
</plist>
"#
    )
}

fn xml_escape(text: &str) -> String {
    text.replace('&', "&amp;")
        .replace('<', "&lt;")
        .replace('>', "&gt;")
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_plist_escapes_paths() {
        let plist = plist("/Users/a&b/agent", "/Users/a&b/<log>");
        assert!(plist.contains("<string>/Users/a&amp;b/agent</string>"));
        assert!(plist.contains("<string>/Users/a&amp;b/&lt;log&gt;</string>"));
    }

    #[test]
    fn knows_the_program_of_homebrew() {
        let homebrew = |path| from_homebrew(Path::new(path));
        assert!(homebrew(
            "/opt/homebrew/Cellar/nanokvm-agent/1.3.0/bin/nanokvm-agent"
        ));
        assert!(homebrew(
            "/usr/local/Cellar/nanokvm-agent/1.3.0/bin/nanokvm-agent"
        ));
        assert!(!homebrew(
            "/Users/u/Library/Application Support/nanokvm-agent/nanokvm-agent"
        ));
    }

    #[test]
    fn removing_keeps_the_approved_kvms() {
        let root = std::env::temp_dir().join(format!("remove-{}", std::process::id()));
        let _ = fs::remove_dir_all(&root);
        let registration = Registration {
            plist: root.join("agents/agent.plist"),
            program: root.join("data/nanokvm-agent"),
            log: root.join("service.log"),
        };
        let approved = root.join("data/approved-kvms");
        for file in [&registration.plist, &registration.program, &approved] {
            write(file, "text").unwrap();
        }
        remove(&registration).unwrap();
        assert!(!registration.plist.exists() && !registration.program.exists());
        assert!(approved.exists());
        fs::remove_file(&approved).unwrap();
        // Nothing is left to remove but the folder.
        remove(&registration).unwrap();
        assert!(!root.join("data").exists());
        fs::remove_dir_all(&root).unwrap();
    }
}
