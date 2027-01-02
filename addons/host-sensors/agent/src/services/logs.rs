//! The computer's own log for the KVM: systemd's journal on Linux, the System
//! and Application logs on Windows. The KVM asks for one batch after another,
//! each time with the place after which to go on, so nothing is read unless
//! it asks, and what it has not taken is read again after a break.
//!
//! On Linux `journalctl` runs as a child process, as the desktop user: it
//! shows the whole journal only to members of some groups. On Windows the
//! sensors agent reads the logs and offers them on a named pipe. The Security
//! log is read by neither.

use serde::{Deserialize, Serialize};
use std::{
    sync::mpsc,
    thread,
    time::{Duration, Instant},
};

/// Whether this program can read the computer's log.
pub const AVAILABLE: bool = cfg!(any(target_os = "linux", windows));

/// The entries of one batch.
#[cfg(not(target_os = "macos"))]
const MAX_ENTRIES: usize = 200;
/// Its size as JSON, which has to fit one message of the protocol.
#[cfg(not(target_os = "macos"))]
const MAX_BATCH: usize = 56 << 10;
/// How long a question waits for entries before it is answered with none,
/// and how long the first one does: the KVM then knows how the log is.
const WAIT: Duration = Duration::from_secs(30);
const FIRST_WAIT: Duration = Duration::from_secs(3);
/// How often a waiting question looks for a newer one.
const SLICE: Duration = Duration::from_millis(500);

/// Asks for the entries up to this level (0 emergency to 7 debug) after a
/// place in the log; the empty one stands for the last day's.
#[derive(Clone, Debug, Default, Deserialize, Eq, PartialEq, Serialize)]
pub struct Request {
    pub level: u8,
    pub after: String,
}

impl Request {
    /// A cursor goes into a command line and into JSON.
    pub fn is_valid(&self) -> bool {
        self.level <= 7
            && self.after.len() <= 512
            && self
                .after
                .bytes()
                .all(|c| c.is_ascii_graphic() && c != b'"' && c != b'\\')
    }
}

/// One entry, with the names that the KVM reads.
#[derive(Clone, Debug, Default, Deserialize, Eq, PartialEq, Serialize)]
#[serde(default)]
struct Entry {
    /// The time in milliseconds since 1970.
    t: i64,
    /// -1 when the entry has none.
    l: i8,
    /// The program.
    s: String,
    /// The computer.
    h: String,
    /// The event's number in Windows.
    #[serde(skip_serializing_if = "String::is_empty")]
    c: String,
    m: String,
    /// The text was longer.
    #[serde(skip_serializing_if = "std::ops::Not::not")]
    x: bool,
}

#[derive(Clone, Debug, Default, Deserialize, Eq, PartialEq, Serialize)]
#[serde(default)]
struct Batch {
    /// Of the question.
    after: String,
    /// For the next one.
    cursor: String,
    /// Empty, "limited" when the user may not read the whole log, or
    /// "unavailable".
    state: String,
    /// So many entries were left out, as the computer wrote faster than the
    /// KVM took them.
    skipped: u32,
    entries: Vec<Entry>,
}

/// Answers the KVM's questions on a thread of its own, which ends with it.
pub struct Logs(mpsc::Sender<Request>);

impl Logs {
    pub fn new(answer: impl Fn(String) + Send + 'static) -> Self {
        let (requests, received) = mpsc::channel();
        thread::Builder::new()
            .name("logs".into())
            .spawn(move || serve(&received, source::Source::default(), &answer))
            .expect("spawn the log reader");
        Self(requests)
    }

    pub fn read(&self, request: Request) {
        let _ = self.0.send(request);
    }
}

/// The newest question counts: the KVM drops the answer to one before it.
fn serve(requests: &mpsc::Receiver<Request>, mut source: source::Source, answer: &dyn Fn(String)) {
    let mut wait = FIRST_WAIT;
    while let Ok(mut request) = requests.recv() {
        let asked = Instant::now();
        loop {
            match requests.try_recv() {
                Ok(newer) => {
                    request = newer;
                    continue;
                }
                Err(mpsc::TryRecvError::Disconnected) => return,
                Err(mpsc::TryRecvError::Empty) => {}
            }
            let batch = source.poll(&request, SLICE);
            if !batch.entries.is_empty() || asked.elapsed() >= wait {
                if let Ok(json) = serde_json::to_string(&batch) {
                    answer(json);
                }
                break;
            }
        }
        wait = WAIT;
    }
}

/// An answer without entries.
fn nothing(request: &Request, state: &str) -> Batch {
    Batch {
        after: request.after.clone(),
        cursor: request.after.clone(),
        state: state.into(),
        ..Batch::default()
    }
}

#[cfg(target_os = "macos")]
mod source {
    use super::{nothing, Batch, Request};
    use std::{thread, time::Duration};

    #[derive(Default)]
    pub struct Source {}

    impl Source {
        pub fn poll(&mut self, request: &Request, wait: Duration) -> Batch {
            thread::sleep(wait);
            nothing(request, "unavailable")
        }
    }
}

#[cfg(target_os = "linux")]
mod source {
    use super::{nothing, Batch, Entry, Request, MAX_BATCH, MAX_ENTRIES};
    use crate::protocol::truncate_utf8;
    use std::{
        collections::VecDeque,
        fs,
        io::{self, BufRead, BufReader, Read},
        os::unix::process::CommandExt,
        process::{Child, ChildStdout, Command, Stdio},
        sync::{Arc, Condvar, Mutex},
        thread,
        time::{Duration, Instant, SystemTime, UNIX_EPOCH},
    };

    /// The text of one entry; the KVM keeps no more.
    pub(super) const MAX_TEXT: usize = 8 << 10;
    /// What waits for the KVM. Of more, the oldest are left out: what
    /// happened last says most about a crash.
    const MAX_WAITING: usize = 2000;
    /// How much of the past the first question gets.
    const FIRST_ENTRIES: &str = "--lines=500";
    const FIRST_AGE: Duration = Duration::from_secs(24 * 60 * 60);
    /// A longer line is read past.
    const MAX_LINE: u64 = 4 << 20;
    /// Entries that come together go together.
    const GATHER: Duration = Duration::from_millis(200);
    /// The pause before journalctl is started again after it has ended.
    const RETRY: Duration = Duration::from_secs(5);

    #[derive(Default)]
    pub struct Source {
        stream: Option<Stream>,
        started: Option<Instant>,
        /// journalctl ended at once with this cursor: the journal has no
        /// such place.
        unknown: String,
        /// The tests read a file.
        pub(super) file: Option<String>,
    }

    impl Source {
        pub fn poll(&mut self, request: &Request, wait: Duration) -> Batch {
            if let Some(stream) = &self.stream {
                if stream.ended() {
                    if !stream.any && !stream.cursor.is_empty() {
                        self.unknown = stream.cursor.clone();
                        self.started = None;
                    }
                    self.stream = None;
                } else if stream.level != request.level || stream.cursor != request.after {
                    self.stream = None;
                    self.started = None;
                }
            }
            if self.stream.is_none() {
                if self.started.is_some_and(|at| at.elapsed() < RETRY) {
                    thread::sleep(wait);
                    return nothing(request, "unavailable");
                }
                self.started = Some(Instant::now());
                let known = request.after != self.unknown;
                match Stream::start(request, known, self.file.as_deref()) {
                    Ok(stream) => self.stream = Some(stream),
                    Err(error) => {
                        eprintln!("nanokvm-agent: no journal: {error}");
                        return nothing(request, "unavailable");
                    }
                }
            }
            let mut batch = nothing(request, "");
            if let Some(stream) = &mut self.stream {
                batch.state = stream.state.into();
                stream.take(&mut batch, wait);
            }
            batch
        }
    }

    /// Whether there is a journal of the system that this user may not read.
    fn limited() -> bool {
        let mut closed = false;
        for directory in ["/var/log/journal", "/run/log/journal"] {
            for machine in fs::read_dir(directory).into_iter().flatten().flatten() {
                let journal = machine.path().join("system.journal");
                match fs::File::open(&journal) {
                    Ok(_) => return false,
                    Err(error) => closed |= error.kind() == io::ErrorKind::PermissionDenied,
                }
            }
        }
        closed
    }

    #[derive(Default)]
    struct Waiting {
        entries: VecDeque<(String, Entry)>,
        skipped: u32,
        ended: bool,
    }

    /// journalctl as it follows the journal.
    struct Stream {
        child: Child,
        waiting: Arc<(Mutex<Waiting>, Condvar)>,
        level: u8,
        /// Of the last entry that was given away.
        cursor: String,
        any: bool,
        state: &'static str,
    }

    impl Stream {
        fn start(request: &Request, known: bool, file: Option<&str>) -> io::Result<Self> {
            let mut command = Command::new("journalctl");
            command.args(["--follow", "--quiet", "--all", "--output=json"]);
            command.arg("--output-fields=MESSAGE,PRIORITY,SYSLOG_IDENTIFIER,_COMM,_HOSTNAME");
            command.arg(format!("--priority={}", request.level));
            if let Some(file) = file {
                command.arg(format!("--file={file}"));
            }
            let first = request.after.is_empty() || !known;
            if first {
                command.arg(FIRST_ENTRIES);
            } else {
                command.arg("--no-tail");
                command.arg(format!("--after-cursor={}", request.after));
            }
            command
                .stdin(Stdio::null())
                .stdout(Stdio::piped())
                .stderr(Stdio::null())
                .process_group(0);
            // SAFETY: prctl is async-signal-safe. The signal comes when the
            // thread that started the child ends, which is this service's.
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
            let waiting = Arc::<(Mutex<Waiting>, Condvar)>::default();
            let filled = waiting.clone();
            let oldest = if first {
                now() - FIRST_AGE.as_millis() as i64
            } else {
                0
            };
            let reader = thread::Builder::new()
                .name("journal".into())
                .spawn(move || fill(output, &filled, oldest));
            let stream = Self {
                child,
                waiting,
                level: request.level,
                cursor: request.after.clone(),
                any: false,
                state: if file.is_none() && limited() {
                    "limited"
                } else {
                    ""
                },
            };
            reader.map(|_| stream)
        }

        fn ended(&self) -> bool {
            let waiting = self.waiting.0.lock().expect("the entries' lock");
            waiting.ended && waiting.entries.is_empty()
        }

        fn take(&mut self, batch: &mut Batch, wait: Duration) {
            let (entries, added) = &*self.waiting;
            let waiting = entries.lock().expect("the entries' lock");
            let (waiting, _) = added
                .wait_timeout_while(waiting, wait, |w| w.entries.is_empty() && !w.ended)
                .expect("the entries' lock");
            if waiting.entries.is_empty() {
                return;
            }
            drop(waiting);
            thread::sleep(GATHER);
            let mut waiting = entries.lock().expect("the entries' lock");
            let mut size = 0;
            while batch.entries.len() < MAX_ENTRIES {
                let Some((_, entry)) = waiting.entries.front() else {
                    break;
                };
                size += serde_json::to_string(entry).map_or(0, |json| json.len() + 1);
                if size > MAX_BATCH && !batch.entries.is_empty() {
                    break;
                }
                let (cursor, entry) = waiting.entries.pop_front().expect("looked at");
                self.cursor = cursor;
                batch.entries.push(entry);
            }
            batch.skipped = std::mem::take(&mut waiting.skipped);
            batch.cursor = self.cursor.clone();
            self.any = true;
        }
    }

    impl Drop for Stream {
        fn drop(&mut self) {
            // SAFETY: the child is not reaped yet, so its group is still its
            // own.
            unsafe { libc::kill(-(self.child.id() as libc::pid_t), libc::SIGTERM) };
            let _ = self.child.wait();
        }
    }

    fn now() -> i64 {
        SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .map_or(0, |since| since.as_millis() as i64)
    }

    /// Reads journalctl's output to its end.
    fn fill(output: ChildStdout, filled: &(Mutex<Waiting>, Condvar), oldest: i64) {
        let (waiting, added) = filled;
        let mut output = BufReader::new(output);
        let mut line = Vec::new();
        loop {
            line.clear();
            match (&mut output).take(MAX_LINE).read_until(b'\n', &mut line) {
                Ok(read) if read > 0 => {}
                _ => break,
            }
            // The rest of a line that is too long is no JSON either.
            let Some((cursor, entry)) = entry(&line) else {
                continue;
            };
            if entry.t < oldest {
                continue;
            }
            let mut waiting = waiting.lock().expect("the entries' lock");
            if waiting.entries.len() >= MAX_WAITING {
                waiting.entries.pop_front();
                waiting.skipped = waiting.skipped.saturating_add(1);
            }
            waiting.entries.push_back((cursor, entry));
            added.notify_one();
        }
        waiting.lock().expect("the entries' lock").ended = true;
        added.notify_one();
    }

    /// An entry of `journalctl --output=json` and its cursor.
    pub(super) fn entry(line: &[u8]) -> Option<(String, Entry)> {
        let fields: serde_json::Map<String, serde_json::Value> =
            serde_json::from_slice(line).ok()?;
        let field = |name: &str| fields.get(name).map(text).unwrap_or_default();
        let cursor = field("__CURSOR");
        let request = Request {
            level: 0,
            after: cursor.clone(),
        };
        if cursor.is_empty() || !request.is_valid() {
            return None;
        }
        let message = field("MESSAGE");
        let cut = message.len() > MAX_TEXT;
        let mut program = field("SYSLOG_IDENTIFIER");
        if program.is_empty() {
            program = field("_COMM");
        }
        let microseconds: i64 = field("__REALTIME_TIMESTAMP").parse().unwrap_or(0);
        let entry = Entry {
            t: microseconds / 1000,
            l: field("PRIORITY").parse().unwrap_or(-1),
            s: truncate_utf8(&program, 128).to_owned(),
            h: truncate_utf8(&field("_HOSTNAME"), 128).to_owned(),
            c: String::new(),
            m: truncate_utf8(&message, MAX_TEXT).to_owned(),
            x: cut,
        };
        Some((cursor, entry))
    }

    /// A field's text. One that is not UTF-8 comes as the list of its bytes,
    /// one that an entry has several times as the list of its values.
    fn text(value: &serde_json::Value) -> String {
        match value {
            serde_json::Value::String(text) => text.clone(),
            serde_json::Value::Array(values) => {
                let bytes: Option<Vec<u8>> = values
                    .iter()
                    .map(|byte| byte.as_u64().and_then(|byte| u8::try_from(byte).ok()))
                    .collect();
                match bytes {
                    Some(bytes) => String::from_utf8_lossy(&bytes).into_owned(),
                    None => values.first().map(text).unwrap_or_default(),
                }
            }
            _ => String::new(),
        }
    }
}

#[cfg(windows)]
mod source {
    use super::{nothing, Batch, Request, MAX_BATCH, MAX_ENTRIES};
    use std::{
        fs::OpenOptions,
        io::{self, Read, Write},
        os::windows::fs::OpenOptionsExt,
        thread,
        time::Duration,
    };
    use winapi::um::{
        winbase::{SECURITY_IDENTIFICATION, SECURITY_SQOS_PRESENT},
        winnt::{FILE_GENERIC_READ, FILE_WRITE_DATA},
    };

    /// The sensors agent answers the question that each connection brings.
    const PIPE: &str = r"\\.\pipe\nanokvm-logs";
    /// An answer's JSON with room for the text around its entries.
    const MAX_READ: u64 = MAX_BATCH as u64 + (4 << 10);

    #[derive(Default)]
    pub struct Source {
        failed: bool,
    }

    impl Source {
        pub fn poll(&mut self, request: &Request, wait: Duration) -> Batch {
            match read(request) {
                Ok(batch) => {
                    self.failed = false;
                    if batch.entries.is_empty() {
                        thread::sleep(wait);
                    }
                    batch
                }
                Err(error) => {
                    if !self.failed {
                        eprintln!("nanokvm-agent: no logs yet: {error}");
                    }
                    self.failed = true;
                    thread::sleep(wait);
                    nothing(request, "unavailable")
                }
            }
        }
    }

    /// The program at the other end may learn who asks, and may not act as
    /// that user. The general right to write would take in the one to offer
    /// the pipe, which only that program has.
    fn read(request: &Request) -> io::Result<Batch> {
        let mut pipe = OpenOptions::new()
            .access_mode(FILE_GENERIC_READ | FILE_WRITE_DATA)
            .security_qos_flags(SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION)
            .open(PIPE)?;
        let mut question = serde_json::to_string(request)?;
        question.push('\n');
        pipe.write_all(question.as_bytes())?;
        let mut answer = Vec::new();
        pipe.take(MAX_READ).read_to_end(&mut answer)?;
        let batch: Batch = serde_json::from_slice(&answer)?;
        if batch.entries.len() > MAX_ENTRIES || batch.after != request.after {
            return Err(io::Error::other("an answer to another question"));
        }
        Ok(batch)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_cursor_is_one_word() {
        let valid = |after: &str| {
            Request {
                level: 4,
                after: after.into(),
            }
            .is_valid()
        };
        assert!(valid("") && valid("s=40b3;i=5;b=aa;m=4c;t=66;x=1a") && valid("S5:A7"));
        assert!(!valid("a b") && !valid("a\nb") && !valid("a\"") && !valid("é"));
        assert!(!valid(&"x".repeat(513)));
        assert!(!Request {
            level: 8,
            after: String::new()
        }
        .is_valid());
    }

    #[cfg(target_os = "linux")]
    #[test]
    fn reads_an_entry_of_the_journal() {
        use source::MAX_TEXT;
        let (cursor, entry) = source::entry(
            br#"{"__CURSOR":"s=1;i=2","__REALTIME_TIMESTAMP":"1798799520500123","PRIORITY":"3",
            "SYSLOG_IDENTIFIER":"kernel","_HOSTNAME":"srv","MESSAGE":[208,159,255]}"#,
        )
        .unwrap();
        assert_eq!(cursor, "s=1;i=2");
        assert_eq!((entry.t, entry.l), (1_798_799_520_500, 3));
        assert_eq!((entry.s.as_str(), entry.h.as_str()), ("kernel", "srv"));
        assert_eq!((entry.m.as_str(), entry.x), ("П\u{fffd}", false));
        let long = "é".repeat(MAX_TEXT);
        let line = format!(r#"{{"__CURSOR":"c","_COMM":["a","b"],"MESSAGE":"a{long}"}}"#);
        let (_, entry) = source::entry(line.as_bytes()).unwrap();
        assert_eq!((entry.m.len(), entry.x, entry.l), (MAX_TEXT - 1, true, -1));
        assert_eq!(entry.s, "a");
        assert!(source::entry(b"-- No entries --").is_none());
        assert!(source::entry(br#"{"MESSAGE":"no cursor"}"#).is_none());
    }

    /// With the journal in the file that NANOKVM_TEST_JOURNAL names, of 2500
    /// entries "line N" from the last hour, of which every second one is an
    /// error and the others are for debugging.
    #[cfg(target_os = "linux")]
    #[test]
    #[ignore = "needs a journal"]
    fn follows_the_journal_from_where_it_was() {
        let file = std::env::var("NANOKVM_TEST_JOURNAL").unwrap();
        let source = || {
            let mut source = source::Source::default();
            source.file = Some(file.clone());
            source
        };
        let ask = |source: &mut source::Source, level, after: &str| {
            let request = Request {
                level,
                after: after.into(),
            };
            let batch = source.poll(&request, Duration::from_secs(5));
            assert_eq!(batch.after, after);
            batch
        };
        let mut first = source();
        let one = ask(&mut first, 3, "");
        assert_eq!((one.entries.len(), one.skipped), (MAX_ENTRIES, 0));
        assert_eq!(one.entries[0].m, "line 1502");
        let two = ask(&mut first, 3, &one.cursor);
        assert_eq!(two.entries[0].m, "line 1902");
        // Another session goes on there, and with another level too.
        assert_eq!(ask(&mut source(), 3, &one.cursor).entries, two.entries);
        assert_eq!(ask(&mut first, 7, &one.cursor).entries[0].m, "line 1901");
        // Nothing more: the question waits.
        let last = ask(&mut first, 3, &two.cursor);
        let waited = Instant::now();
        let none = ask(&mut first, 3, &last.cursor);
        assert!(none.entries.is_empty() && waited.elapsed() >= Duration::from_secs(5));
        assert_eq!(none.cursor, last.cursor);
        // A place that the journal does not know stands for the last day.
        let mut lost = source();
        let mut batch = ask(&mut lost, 3, "nonsense");
        if batch.entries.is_empty() {
            batch = ask(&mut lost, 3, "nonsense");
        }
        assert_eq!(batch.entries, one.entries);
        // 2500 entries from the first one on are more than wait here.
        let all = ask(
            &mut source(),
            7,
            &std::env::var("NANOKVM_TEST_CURSOR").unwrap(),
        );
        assert!(all.skipped > 0 && all.entries[0].m == format!("line {}", all.skipped + 2));
    }
}
