//! The service definitions that the installation on Linux writes.

/// The systemd user unit's name.
pub const SYSTEMD_UNIT: &str = "nanokvm-agent.service";

/// The systemd user unit that starts the sender with the graphical session.
/// It skips system accounts, such as the display manager's login screen,
/// which would otherwise claim the KVM before anyone logs in.
pub fn systemd_unit(executable: &str) -> Result<String, &'static str> {
    // systemd refuses a command path that contains one of these characters,
    // with or without an escape.
    if executable.contains(|c: char| c.is_ascii_control() || matches!(c, '"' | '\'' | '\\')) {
        return Err(
            "systemd cannot start a program whose path contains a quote, a backslash or a control character",
        );
    }
    // systemd expands percent specifiers in the command path. It does not
    // expand dollar variables there, so a dollar sign stands for itself.
    let quoted = executable.replace('%', "%%");
    Ok(format!(
        "[Unit]
Description=NanoKVM OS Agent
After=graphical-session.target
PartOf=graphical-session.target
ConditionUser=!@system

[Service]
ExecStart=\"{quoted}\" --run
Restart=on-failure
RestartSec=2
KillMode=mixed
TimeoutStopSec=10

[Install]
WantedBy=graphical-session.target
"
    ))
}

/// The variables of the desktop session that the service needs, which the
/// user manager does not always have.
pub const SESSION_VARIABLES: [&str; 4] = [
    "DISPLAY",
    "XAUTHORITY",
    "WAYLAND_DISPLAY",
    "XDG_SESSION_TYPE",
];

/// The file name of the XDG autostart entry in `~/.config/autostart`.
pub const AUTOSTART_FILE: &str = "nanokvm-agent.desktop";

/// The XDG autostart entry that starts the unit at login. GNOME and KDE also
/// start the unit through graphical-session.target, but Xfce, MATE and
/// Cinnamon do not start that target. Every desktop runs autostart entries.
/// A window manager alone, such as sway or i3, runs neither.
pub fn autostart_entry() -> String {
    format!(
        "[Desktop Entry]
Type=Application
Name=NanoKVM OS Agent
Exec=sh -c \"systemctl --user import-environment {variables}; systemctl --user start {SYSTEMD_UNIT}\"
NoDisplay=true
",
        variables = SESSION_VARIABLES.join(" ")
    )
}

/// The XDG autostart entry on a computer without systemd. It starts the
/// program itself, which then keeps the service running (see `keeper`).
pub fn autostart_entry_without_systemd(program: &str) -> Result<String, &'static str> {
    Ok(format!(
        "[Desktop Entry]
Type=Application
Name=NanoKVM OS Agent
Exec={program} --run
NoDisplay=true
",
        program = exec_argument(program)?
    ))
}

const CONTROL_CHARACTER: &str = "a desktop entry cannot name a path with a control character";

/// A program's path as the quoted first argument of the Exec key of a
/// desktop entry.
fn exec_argument(program: &str) -> Result<String, &'static str> {
    if program.contains(|c: char| c.is_ascii_control()) {
        return Err(CONTROL_CHARACTER);
    }
    // A desktop entry reads `\\` in a value as one backslash. In the quoted
    // argument of Exec, a backslash then escapes the characters that a shell
    // would expand, and `%%` is a percent sign.
    let mut exec = String::from("\"");
    for character in program.chars() {
        match character {
            '\\' => exec.push_str(r"\\\\"),
            '"' | '`' | '$' => {
                exec.push_str(r"\\");
                exec.push(character);
            }
            '%' => exec.push_str("%%"),
            other => exec.push(other),
        }
    }
    exec.push('"');
    Ok(exec)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn systemd_unit_quotes_the_executable() {
        let unit = systemd_unit("/opt/a b/100% $HOME ${HOME}/svc").unwrap();
        assert!(
            unit.contains(r#"ExecStart="/opt/a b/100%% $HOME ${HOME}/svc" --run"#),
            "{unit}"
        );
    }

    #[test]
    fn systemd_unit_refuses_a_path_that_systemd_refuses() {
        for path in [
            "/opt/a\"b/svc",
            "/opt/a'b/svc",
            "/opt/a\\b/svc",
            "/opt/a\nb/svc",
            "/opt/a\x7fb/svc",
        ] {
            assert!(systemd_unit(path).is_err(), "{path:?}");
        }
    }

    #[test]
    fn the_autostart_entry_without_systemd_runs_the_program_itself() {
        let entry =
            autostart_entry_without_systemd(r#"/home/a b/50% $x `y` "z" \w/agent"#).unwrap();
        assert!(
            entry.contains(r#"Exec="/home/a b/50%% \\$x \\`y\\` \\"z\\" \\\\w/agent" --run"#),
            "{entry}"
        );
        assert!(autostart_entry_without_systemd("/home/a\nb/AppRun").is_err());
    }
}
