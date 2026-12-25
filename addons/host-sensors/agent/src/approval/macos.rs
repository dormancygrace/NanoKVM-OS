//! The question on macOS whether to allow a KVM: an alert of the system,
//! which `osascript` shows. The texts are those of the windows on Linux and
//! Windows (addons/host-sensors/linux/window.py), in the user's language.

use crate::protocol::Fingerprint;
use std::process::Command;

struct Texts {
    question: &'static str,
    another: &'static str,
    access: &'static str,
    fingerprint: &'static str,
    hint: &'static str,
    allow: &'static str,
    deny: &'static str,
}

const ENGLISH: Texts = Texts {
    question: "Allow this NanoKVM?",
    another: "This is not the NanoKVM you allowed before.",
    access: "It will be able to use your clipboard, save files, open a terminal with your rights and read the sensors. What it uses is chosen in its settings.",
    fingerprint: "Fingerprint",
    hint: "Allow it only if Settings > Computer > NanoKVM OS Agent on its page shows the same fingerprint.",
    allow: "Allow",
    deny: "Don't allow",
};

const RUSSIAN: Texts = Texts {
    question: "Разрешить этот NanoKVM?",
    another: "Это не тот NanoKVM, который вы разрешили раньше.",
    access: "Он сможет пользоваться вашим буфером обмена, сохранять файлы, открывать терминал с вашими правами и читать датчики. Что из этого включено, выбирают в его настройках.",
    fingerprint: "Отпечаток",
    hint: "Разрешайте, только если на его странице в разделе Настройки > Компьютер > NanoKVM OS Agent показан такой же отпечаток.",
    allow: "Разрешить",
    deny: "Не разрешать",
};

const CZECH: Texts = Texts {
    question: "Povolit tento NanoKVM?",
    another: "Toto není NanoKVM, který jste povolili dříve.",
    access: "Bude moci používat vaši schránku, ukládat soubory, otevřít terminál s vašimi právy a číst senzory. Co z toho používá, se volí v jeho nastavení.",
    fingerprint: "Otisk",
    hint: "Povolte ho, jen pokud jeho stránka v Nastavení > Počítač > NanoKVM OS Agent ukazuje stejný otisk.",
    allow: "Povolit",
    deny: "Nepovolit",
};

/// The alert, with the texts as arguments of the script. `osascript` fails
/// when the user selects the cancel button.
const SCRIPT: [&str; 4] = [
    "on run {question, details, allow, deny}",
    "tell me to activate",
    "display alert question message details as warning buttons {deny, allow} \
     default button deny cancel button deny",
    "end run",
];

/// The alert that asks about `kvm`. It exits with success only when the user
/// allows it.
pub fn dialog(kvm: &Fingerprint, replaces_another: bool) -> Command {
    let texts = texts(&languages());
    let mut dialog = Command::new("/usr/bin/osascript");
    for line in SCRIPT {
        dialog.args(["-e", line]);
    }
    dialog.args([
        texts.question,
        &details(&texts, kvm, replaces_another),
        texts.allow,
        texts.deny,
    ]);
    dialog
}

fn details(texts: &Texts, kvm: &Fingerprint, replaces_another: bool) -> String {
    let warning = if replaces_another {
        format!("{}\n\n", texts.another)
    } else {
        String::new()
    };
    format!(
        "{warning}{}\n\n{}: {kvm}\n\n{}",
        texts.access, texts.fingerprint, texts.hint
    )
}

/// The user's languages as `defaults` prints the list, the first one first.
fn languages() -> String {
    Command::new("/usr/bin/defaults")
        .args(["read", "-g", "AppleLanguages"])
        .output()
        .map(|output| String::from_utf8_lossy(&output.stdout).into_owned())
        .unwrap_or_default()
}

/// The texts in the first language of `languages`, else in English.
fn texts(languages: &str) -> Texts {
    let first = languages.trim_start_matches(|c: char| !c.is_ascii_alphabetic());
    match first.get(..2) {
        Some("ru") => RUSSIAN,
        Some("cs") => CZECH,
        _ => ENGLISH,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn asks_in_the_first_language_of_the_user() {
        let allow = |languages| texts(languages).allow;
        assert_eq!(allow("(\n    \"ru-RU\",\n    \"en-US\"\n)\n"), "Разрешить");
        assert_eq!(allow("(\n    cs\n)\n"), "Povolit");
        assert_eq!(allow("(\n    \"de-DE\",\n    \"ru-RU\"\n)\n"), "Allow");
        assert_eq!(allow(""), "Allow");
    }

    /// Shows the question for some seconds, for a look. Exit codes say what
    /// the user selected.
    #[test]
    #[ignore = "opens a window"]
    fn shows_the_question() {
        let kvm = Fingerprint::parse("34:75:0F:98:BD:59:FC:FC").unwrap();
        let mut dialog = crate::approval::Dialog::spawn(vec![dialog(&kvm, true)]);
        let mut approved = false;
        for _ in 0..150 {
            approved |= dialog.approved().unwrap();
            std::thread::sleep(std::time::Duration::from_millis(100));
        }
        println!("open={} approved={approved}", dialog.is_open());
    }

    #[test]
    fn the_question_shows_the_fingerprint() {
        let kvm = Fingerprint::parse("34:75:0F:98:BD:59:FC:FC").unwrap();
        let text = details(&ENGLISH, &kvm, false);
        assert!(
            text.contains("Fingerprint: 34:75:0F:98:BD:59:FC:FC"),
            "{text}"
        );
        assert!(!text.contains(ENGLISH.another));
        assert!(details(&ENGLISH, &kvm, true).starts_with(ENGLISH.another));
    }
}
