//! The log of macOS, which `log` reads for administrators only. macOS notes
//! many thousands of errors an hour that mean nothing to anybody, so only a
//! part of them counts as such for the KVM (`level`). Beside it there are the
//! reports that macOS writes about a kernel panic, after the restart, and
//! about programs that crashed.

use super::{
    nothing,
    queue::{Queue, MAX_WAITING},
    Batch, Entry, Request, MAX_TEXT,
};
use crate::protocol::truncate_utf8;
use serde::Deserialize;
use std::{
    collections::{HashMap, HashSet, VecDeque},
    env, fmt, fs,
    hash::{DefaultHasher, Hash, Hasher},
    io::{self, BufRead, BufReader, Read},
    path::{Path, PathBuf},
    process::{Child, ChildStdout, Command, Stdio},
    sync::{mpsc, Arc, Mutex},
    thread,
    time::{Duration, Instant, SystemTime, UNIX_EPOCH},
};

/// Microseconds since 1970.
type Micros = i64;

const DAY: Micros = 24 * 60 * 60 * 1_000_000;
/// Of the last day, for a KVM that has nothing yet.
const FIRST_ENTRIES: usize = 500;
const MAX_LINE: u64 = 4 << 20;
/// The pause before `log` is started again after it has ended or failed: a user
/// who is no administrator may become one. It doubles each time.
const RETRY: Duration = Duration::from_secs(30);
const MAX_RETRY: Duration = Duration::from_secs(300);
/// What `log stream` has may be so much older than its start.
const OVERLAP: Micros = 10 * 1_000_000;
/// Messages come out of order by less than this.
const CLOCK_BACK: Micros = 60 * 1_000_000;
/// How long `log stream` may take to say that it has begun.
const BEGIN: Duration = Duration::from_secs(5);
/// How often new reports are looked for.
const REPORTS: Duration = Duration::from_secs(10);
/// A report that is not whole is looked at again until it is so old.
const REPORT_WRITTEN: Micros = 60 * 1_000_000;
/// So many messages of one kind in this time; the next time says how many
/// more there were.
const REPEATS: u32 = 5;
const REPEATS_TIME: Micros = 10 * 60 * 1_000_000;

/// Up to where the KVM has the messages, or the reports. Several may have the
/// same time, in any order, so those of that time are named by their keys.
#[derive(Clone, Debug, Default, Eq, PartialEq)]
struct Point {
    time: Micros,
    sent: Vec<u32>,
}

impl Point {
    /// Of more with one time the first ones would come again: the cursor has
    /// no room for them.
    const MOST: usize = 20;

    fn new(time: Micros) -> Self {
        Self {
            time,
            sent: Vec::new(),
        }
    }

    fn has(&self, time: Micros, key: u64) -> bool {
        time < self.time || (time == self.time && self.sent.contains(&short(key)))
    }

    fn add(&mut self, time: Micros, key: u64) {
        if time > self.time {
            *self = Self::new(time);
        }
        if time == self.time {
            if self.sent.len() == Self::MOST {
                self.sent.remove(0);
            }
            self.sent.push(short(key));
        }
    }

    fn parse(text: &str) -> Option<Self> {
        let mut parts = text.split('+');
        let time = parts.next()?.parse().ok().filter(|time| *time >= 0)?;
        let sent = parts.map(|key| u32::from_str_radix(key, 16).ok());
        Some(Self {
            time,
            sent: sent.collect::<Option<_>>()?,
        })
    }
}

impl fmt::Display for Point {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        write!(f, "{}", self.time)?;
        self.sent.iter().try_for_each(|key| write!(f, "+{key:x}"))
    }
}

/// Where the KVM goes on: the last message and the last report it has.
#[derive(Clone, Debug, Eq, PartialEq)]
struct Place {
    log: Point,
    reports: Point,
    /// When the KVM asked first. What was there before is no news; 0 when the
    /// clock was set back since.
    asked: Micros,
}

impl Place {
    fn parse(cursor: &str) -> Option<Self> {
        let mut parts = cursor.strip_prefix('M')?.split(':');
        let place = Self {
            log: Point::parse(parts.next()?)?,
            reports: Point::parse(parts.next()?)?,
            asked: parts.next().map_or(Some(0), |asked| asked.parse().ok())?,
        };
        parts.next().is_none().then_some(place)
    }

    fn cursor(&self) -> String {
        format!("M{}:{}:{}", self.log, self.reports, self.asked)
    }
}

pub struct Source {
    stream: Option<Stream>,
    /// The cursor that the KVM has of the stream.
    cursor: String,
    level: u8,
    started: Option<Instant>,
    /// After an end: when to start again, and the pause after the next end.
    again: Option<Instant>,
    pause: Duration,
    program: PathBuf,
    reports: Vec<PathBuf>,
}

impl Default for Source {
    fn default() -> Self {
        let mut reports = vec!["/Library/Logs/DiagnosticReports".into()];
        if let Some(home) = env::var_os("HOME") {
            reports.push(Path::new(&home).join("Library/Logs/DiagnosticReports"));
        }
        Self {
            stream: None,
            cursor: String::new(),
            level: 0,
            started: None,
            again: None,
            pause: RETRY,
            program: "/usr/bin/log".into(),
            reports,
        }
    }
}

impl Source {
    pub fn poll(&mut self, request: &Request, wait: Duration) -> Batch {
        let other = self.level != request.level || self.cursor != request.after;
        if self.stream.is_some() && other {
            self.stream = None;
            self.again = None;
        }
        if self.stream.is_none() {
            if self.again.is_some_and(|at| at > Instant::now()) {
                thread::sleep(wait);
                return nothing(request, "unavailable");
            }
            self.started = Some(Instant::now());
            match Stream::start(request, &self.program, self.reports.clone()) {
                Ok(stream) => self.stream = Some(stream),
                Err(error) => {
                    eprintln!("nanokvm-agent: no log: {error}");
                    self.ended();
                    return nothing(request, "unavailable");
                }
            }
            self.level = request.level;
            self.cursor.clone_from(&request.after);
        }
        let mut batch = nothing(request, "");
        if let Some(stream) = &self.stream {
            if stream.queue.take(&mut batch, wait) {
                self.cursor.clone_from(&batch.cursor);
            } else if stream.queue.ended() {
                batch.state = "unavailable".into();
                self.ended();
            }
        }
        batch
    }

    fn ended(&mut self) {
        self.stream = None;
        // One that ran for long is no failure again.
        if self.started.is_some_and(|at| at.elapsed() > MAX_RETRY) {
            self.pause = RETRY;
        }
        self.again = Some(Instant::now() + self.pause);
        self.pause = MAX_RETRY.min(self.pause * 2);
    }
}

/// The programs that run for a stream; none starts after the end.
#[derive(Default)]
struct Children {
    running: Vec<Child>,
    ended: bool,
}

/// `log stream` with what was there before it.
struct Stream {
    queue: Queue,
    children: Arc<Mutex<Children>>,
}

enum Line {
    /// `log stream` has begun.
    Begun,
    Live(Message),
    Past(Message),
    /// Whether `log show` has shown all of it.
    PastEnded(bool),
    LiveEnded,
}

impl Stream {
    fn start(request: &Request, program: &Path, reports: Vec<PathBuf>) -> io::Result<Self> {
        let stream = Self {
            queue: Queue::default(),
            children: Arc::default(),
        };
        let started = now();
        // Full, it makes `log` wait, which then drops messages by itself.
        let (lines, received) = mpsc::sync_channel(4096);
        let (_, output) = run(
            &stream.children,
            Command::new(program)
                .args(["stream", "--style", "ndjson", "--predicate"])
                .arg(predicate(request.level)),
        )?;
        let live = lines.clone();
        thread::Builder::new().name("log".into()).spawn(move || {
            read(output, &live, Line::Live);
            let _ = live.send(Line::LiveEnded);
        })?;
        let known = Place::parse(&request.after);
        let day_ago = now() - DAY;
        let first = known.is_none();
        let mut place = known.unwrap_or(Place {
            log: Point::new(day_ago),
            reports: Point::new(day_ago),
            asked: started,
        });
        // `log show` takes some ten seconds for each day.
        if place.log.time < day_ago {
            place.log = Point::new(day_ago);
        }
        let since = place.reports.clone();
        let reader = Reader {
            level: request.level,
            started,
            place,
            first,
            program: program.to_owned(),
            queue: stream.queue.clone(),
            children: stream.children.clone(),
            repeats: Repeats::default(),
            reports: Reports {
                directories: reports,
                since,
                seen: HashSet::new(),
            },
            host: host(),
        };
        thread::Builder::new()
            .name("log entries".into())
            .spawn(move || {
                let queue = reader.queue.clone();
                reader.run(&received, lines);
                queue.end();
            })?;
        Ok(stream)
    }
}

impl Drop for Stream {
    fn drop(&mut self) {
        let mut children = self.children.lock().expect("the programs' lock");
        children.ended = true;
        for child in &mut children.running {
            let _ = child.kill();
            let _ = child.wait();
        }
    }
}

fn run(children: &Mutex<Children>, command: &mut Command) -> io::Result<(u32, ChildStdout)> {
    let mut children = children.lock().expect("the programs' lock");
    if children.ended {
        return Err(io::ErrorKind::Interrupted.into());
    }
    let mut child = command
        .stdin(Stdio::null())
        .stdout(Stdio::piped())
        .stderr(Stdio::null())
        .spawn()?;
    let output = child.stdout.take().expect("the output is piped");
    let id = child.id();
    children.running.push(child);
    Ok((id, output))
}

/// Waits for a program that has closed its output. False when it failed, or
/// when the stream ends first, which ends the program too.
fn succeeded(children: &Mutex<Children>, id: u32) -> bool {
    loop {
        {
            let mut children = children.lock().expect("the programs' lock");
            let Some(at) = children.running.iter().position(|child| child.id() == id) else {
                return false;
            };
            if children.ended {
                return false;
            }
            match children.running[at].try_wait() {
                Ok(None) => {}
                Ok(Some(_)) => {
                    let ended = children.running.remove(at).wait();
                    return ended.is_ok_and(|status| status.success());
                }
                Err(_) => return false,
            }
        }
        thread::sleep(Duration::from_millis(20));
    }
}

/// Reads the output of `log` to its end.
fn read(output: ChildStdout, lines: &mpsc::SyncSender<Line>, kind: fn(Message) -> Line) {
    let mut output = BufReader::new(output);
    let mut line = Vec::new();
    loop {
        line.clear();
        match (&mut output).take(MAX_LINE).read_until(b'\n', &mut line) {
            Ok(read) if read > 0 => {}
            _ => return,
        }
        // The first line of a stream says what it filters by, the last one of
        // `log show` how many there were.
        let line = match Message::parse(&line) {
            Some(message) => kind(message),
            None if line.starts_with(b"{") => continue,
            None => Line::Begun,
        };
        if lines.send(line).is_err() {
            return;
        }
    }
}

enum Kind {
    Message,
    Report,
}

/// The messages that both the past and the stream have.
#[derive(Default)]
struct Overlap {
    keys: HashSet<u64>,
    newest: Micros,
}

impl Overlap {
    fn add(&mut self, time: Micros, key: u64) {
        self.keys.insert(key);
        self.newest = time.max(self.newest);
    }

    /// Whether the past had this message of the stream. Nothing stays here
    /// once the stream is beyond it.
    fn has(&mut self, time: Micros, key: u64) -> bool {
        if !self.keys.is_empty() && time > self.newest + OVERLAP {
            self.keys = HashSet::new();
        }
        self.keys.contains(&key)
    }
}

/// The stream has ended, or nobody wants it any more.
struct Ended;

struct Reader {
    level: u8,
    /// When the stream was started.
    started: Micros,
    /// What the queue has so far.
    place: Place,
    /// The KVM has nothing yet.
    first: bool,
    program: PathBuf,
    queue: Queue,
    children: Arc<Mutex<Children>>,
    repeats: Repeats,
    reports: Reports,
    host: String,
}

impl Reader {
    fn run(mut self, received: &mpsc::Receiver<Line>, lines: mpsc::SyncSender<Line>) {
        // The stream begins first: nothing falls between it and the past.
        let mut live = VecDeque::new();
        let begun = Instant::now();
        loop {
            match received.recv_timeout(BEGIN.saturating_sub(begun.elapsed())) {
                Ok(Line::Live(message)) => live.push_back(message),
                Ok(Line::LiveEnded) | Err(mpsc::RecvTimeoutError::Disconnected) => return,
                Ok(_) | Err(mpsc::RecvTimeoutError::Timeout) => break,
            }
        }
        if self.read_past(lines).is_err() {
            return;
        }
        let Ok(mut shown) = self.take_past(received, &mut live) else {
            return;
        };
        for message in live {
            self.take_live(message, &mut shown);
        }
        self.follow(received, shown);
    }

    /// Starts `log show` from the place on.
    fn read_past(&self, lines: mpsc::SyncSender<Line>) -> io::Result<()> {
        let (id, output) = run(
            &self.children,
            // It may have a day's log to read, so others go first.
            Command::new("/usr/bin/nice")
                .args(["-n", "10"])
                .arg(&self.program)
                .args(["show", "--style", "ndjson", "--start"])
                .arg(format!("@{}", self.place.log.time / 1_000_000))
                .arg("--predicate")
                .arg(predicate(self.level)),
        )?;
        let children = self.children.clone();
        thread::Builder::new()
            .name("log before".into())
            .spawn(move || {
                read(output, &lines, Line::Past);
                let _ = lines.send(Line::PastEnded(succeeded(&children, id)));
            })?;
        Ok(())
    }

    /// Queues what there was, once all of it has come, and gives those of its
    /// messages that the stream may have too.
    fn take_past(
        &mut self,
        received: &mpsc::Receiver<Line>,
        live: &mut VecDeque<Message>,
    ) -> Result<Overlap, Ended> {
        let most = if self.first {
            FIRST_ENTRIES
        } else {
            MAX_WAITING
        };
        let mut shown = Overlap::default();
        let mut found = VecDeque::new();
        let mut skipped = 0;
        // Of the stream, without room here: the past may have them.
        let mut dropped = Vec::new();
        loop {
            match received.recv() {
                Ok(Line::Past(message)) => {
                    let (time, key) = (message.time, message.key());
                    // A recent entry already sent can arrive again on the live
                    // stream too. Keep it in the overlap before skipping it.
                    // Leave a clock reset for take_live to handle.
                    if time >= self.started - OVERLAP
                        && time >= self.place.log.time - CLOCK_BACK
                        && message.level() <= self.level
                    {
                        shown.add(time, key);
                    }
                    if self.place.log.has(time, key) {
                        continue;
                    }
                    if let Some(entry) = self.entry(message) {
                        found.push_back((time, Kind::Message, key, entry));
                    }
                    if found.len() > most {
                        found.pop_front();
                        skipped += u32::from(!self.first);
                    }
                }
                Ok(Line::Live(message)) => {
                    live.push_back(message);
                    if live.len() > MAX_WAITING {
                        dropped.extend(live.pop_front().map(|message| message.key()));
                    }
                }
                Ok(Line::PastEnded(true)) => break,
                Ok(Line::Begun) => {}
                Ok(Line::PastEnded(false)) => {
                    eprintln!("nanokvm-agent: the log cannot be read");
                    return Err(Ended);
                }
                Ok(Line::LiveEnded) | Err(_) => return Err(Ended),
            }
        }
        for (time, key, entry) in self.reports.new_ones(self.level, &self.host) {
            found.push_back((time, Kind::Report, key, entry));
        }
        found.make_contiguous().sort_by_key(|(time, ..)| *time);
        dropped.retain(|key| !shown.keys.contains(key));
        self.queue
            .skip(skipped + u32::try_from(dropped.len()).unwrap_or(u32::MAX / 2));
        for (time, kind, key, entry) in found {
            self.push(time, kind, key, entry);
        }
        Ok(shown)
    }

    fn follow(&mut self, received: &mpsc::Receiver<Line>, mut shown: Overlap) {
        let mut looked = Instant::now();
        loop {
            match received.recv_timeout(REPORTS.saturating_sub(looked.elapsed())) {
                Ok(Line::Live(message)) => self.take_live(message, &mut shown),
                Ok(Line::LiveEnded) | Err(mpsc::RecvTimeoutError::Disconnected) => return,
                Ok(_) | Err(mpsc::RecvTimeoutError::Timeout) => {}
            }
            if looked.elapsed() >= REPORTS {
                looked = Instant::now();
                for (time, key, entry) in self.reports.new_ones(self.level, &self.host) {
                    self.push(time, Kind::Report, key, entry);
                }
            }
        }
    }

    fn take_live(&mut self, message: Message, shown: &mut Overlap) {
        let (time, key) = (message.time, message.key());
        if shown.has(time, key) {
            return;
        }
        if let Some(entry) = self.entry(message) {
            // The clock was set back: the place goes back with it, or what
            // comes until the old time would be missing after a break.
            if time < self.place.log.time - CLOCK_BACK {
                self.place.log = Point::new(time);
                self.place.asked = 0;
            }
            self.push(time, Kind::Message, key, entry);
        }
    }

    fn push(&mut self, time: Micros, kind: Kind, key: u64, mut entry: Entry) {
        entry.n = time > self.place.asked;
        match kind {
            Kind::Message => self.place.log.add(time, key),
            Kind::Report => self.place.reports.add(time, key),
        }
        self.queue.push(self.place.cursor(), entry);
    }

    /// The entry of a message; none for one that the KVM does not want.
    fn entry(&mut self, message: Message) -> Option<Entry> {
        let level = message.level();
        if level > self.level {
            return None;
        }
        let more = self.repeats.pass(&message)?;
        let mut text = message.text;
        let text = {
            text.truncate(text.trim_end().len());
            text
        };
        if text.is_empty() {
            return None;
        }
        let mut entry = entry(message.time, level, &message.process, &text, &self.host);
        if more > 0 {
            entry.m += &format!(" [and {more} more like this]");
        }
        Some(entry)
    }
}

fn entry(time: Micros, level: u8, program: &str, text: &str, host: &str) -> Entry {
    Entry {
        t: time / 1000,
        l: level as i8,
        s: truncate_utf8(program, 128).to_owned(),
        h: host.to_owned(),
        c: String::new(),
        m: truncate_utf8(text, MAX_TEXT).to_owned(),
        x: text.len() > MAX_TEXT,
        n: false,
    }
}

/// What `log` is asked for, which is all that `Message::level` can put at
/// this level.
fn predicate(level: u8) -> &'static str {
    match level {
        0..=3 => r#"process == "kernel" AND (messageType == error OR messageType == fault)"#,
        4 => {
            r#"process == "kernel" AND (messageType == error OR messageType == fault OR eventMessage CONTAINS "shutdown cause")"#
        }
        5 => {
            r#"messageType == fault OR (process == "kernel" AND (messageType == error OR eventMessage CONTAINS "shutdown cause"))"#
        }
        _ => {
            r#"messageType == fault OR messageType == error OR (process == "kernel" AND eventMessage CONTAINS "shutdown cause")"#
        }
    }
}

/// A message, from `log --style ndjson`.
#[derive(Debug)]
struct Message {
    time: Micros,
    fault: bool,
    error: bool,
    process: String,
    subsystem: String,
    /// Messages of one kind have it in common.
    format: String,
    thread: u64,
    text: String,
}

impl Message {
    fn parse(line: &[u8]) -> Option<Self> {
        #[derive(Deserialize)]
        #[serde(rename_all = "camelCase")]
        struct Line {
            timestamp: String,
            #[serde(default)]
            message_type: Option<String>,
            #[serde(default)]
            process_image_path: Option<String>,
            #[serde(default)]
            subsystem: Option<String>,
            #[serde(default)]
            format_string: Option<String>,
            #[serde(default, rename = "threadID")]
            thread: u64,
            event_message: Option<String>,
        }
        let line: Line = serde_json::from_slice(line).ok()?;
        let kind = line.message_type.unwrap_or_default();
        let path = line.process_image_path.unwrap_or_default();
        Some(Self {
            time: time(&line.timestamp)?,
            fault: kind == "Fault",
            error: kind == "Error",
            process: path.rsplit('/').next().unwrap_or_default().to_owned(),
            subsystem: line.subsystem.unwrap_or_default(),
            format: line.format_string.unwrap_or_default(),
            thread: line.thread,
            text: line.event_message?,
        })
    }

    /// The level for the KVM. What programs of macOS call an error is mostly
    /// of no concern, so theirs rank below those of the kernel. The sandbox
    /// reports for the kernel whatever a program was not allowed to do.
    fn level(&self) -> u8 {
        let kernel = self.process == "kernel" && self.subsystem != "com.apple.sandbox.reporting";
        match (kernel, self.fault, self.error) {
            (true, true, _) | (true, _, true) => 3,
            (true, false, false) => 4,
            (false, true, _) => 5,
            (false, false, true) => 6,
            (false, false, false) => 7,
        }
    }

    fn key(&self) -> u64 {
        key(&[
            &self.time.to_le_bytes(),
            &self.thread.to_le_bytes(),
            self.text.as_bytes(),
        ])
    }
}

/// FNV-1a: a cursor has to mean the same to every version of the agent.
fn key(parts: &[&[u8]]) -> u64 {
    parts
        .iter()
        .copied()
        .flatten()
        .fold(0xcbf2_9ce4_8422_2325, |hash, byte| {
            (hash ^ u64::from(*byte)).wrapping_mul(0x0100_0000_01b3)
        })
}

fn short(key: u64) -> u32 {
    (key ^ (key >> 32)) as u32
}

fn hash(value: &impl Hash) -> u64 {
    let mut hasher = DefaultHasher::new();
    value.hash(&mut hasher);
    hasher.finish()
}

/// Lets the first messages of a kind through, as one that comes all the time
/// would push out everything else.
#[derive(Default)]
struct Repeats(HashMap<u64, (Micros, u32)>);

impl Repeats {
    /// How many were held back before this one; none when it is one of them.
    fn pass(&mut self, message: &Message) -> Option<u32> {
        let kind = if message.format.is_empty() || message.format == "%s" {
            &message.text
        } else {
            &message.format
        };
        if self.0.len() >= 4096 {
            self.0
                .retain(|_, (since, _)| message.time - *since < REPEATS_TIME);
            if self.0.len() >= 4096 {
                self.0.clear();
            }
        }
        let (since, count) = self
            .0
            .entry(hash(&(&message.process, kind)))
            .or_insert((message.time, 0));
        if message.time - *since >= REPEATS_TIME {
            let more = count.saturating_sub(REPEATS);
            (*since, *count) = (message.time, 1);
            return Some(more);
        }
        *count = count.saturating_add(1);
        (*count <= REPEATS).then_some(0)
    }
}

/// The reports that macOS writes as files.
struct Reports {
    directories: Vec<PathBuf>,
    /// Those from before do not count.
    since: Point,
    seen: HashSet<PathBuf>,
}

impl Reports {
    /// Those up to the level that were not seen yet, the oldest first.
    fn new_ones(&mut self, wanted: u8, host: &str) -> Vec<(Micros, u64, Entry)> {
        let mut found = Vec::new();
        for directory in &self.directories {
            for file in fs::read_dir(directory).into_iter().flatten().flatten() {
                let path = file.path();
                let kind = path.extension().and_then(|kind| kind.to_str());
                if !matches!(kind, Some("ips" | "panic")) || self.seen.contains(&path) {
                    continue;
                }
                let Some(time) = file
                    .metadata()
                    .and_then(|data| data.modified())
                    .ok()
                    .map(micros)
                else {
                    continue;
                };
                // One that is being written is read the next time.
                if time > now() - 1_000_000 && time <= now() {
                    continue;
                }
                let key = key(&[path.as_os_str().as_encoded_bytes()]);
                if self.since.has(time, key) {
                    self.seen.insert(path);
                    continue;
                }
                let mut text = Vec::new();
                let read = fs::File::open(&path)
                    .and_then(|file| file.take(MAX_LINE).read_to_end(&mut text));
                if read.is_err() {
                    continue;
                }
                let text = String::from_utf8_lossy(&text);
                if time > now() - REPORT_WRITTEN && !is_whole(&text) {
                    continue;
                }
                let report = report(&text, kind == Some("panic"));
                self.seen.insert(path);
                match report {
                    Some((level, program, text)) if level <= wanted => {
                        found.push((time, key, entry(time, level, &program, &text, host)));
                    }
                    _ => {}
                }
            }
        }
        found.sort_by_key(|(time, key, _)| (*time, *key));
        found
    }
}

/// Whether the report has its second part to the end.
fn is_whole(text: &str) -> bool {
    text.split_once('\n')
        .is_some_and(|(_, body)| serde_json::from_str::<serde::de::IgnoredAny>(body).is_ok())
}

/// The level, program and text of a report about a panic or a crash: a line
/// of JSON about the report and then the report, also in JSON. None for a
/// report about something else.
fn report(text: &str, panic: bool) -> Option<(u8, String, String)> {
    let (head, body) = text.split_once('\n').unwrap_or((text, ""));
    let head: serde_json::Value = serde_json::from_str(head).unwrap_or_default();
    let parsed: serde_json::Value = serde_json::from_str(body).unwrap_or_default();
    let field = |value: &serde_json::Value, name: &str| {
        value
            .get(name)
            .and_then(|value| value.as_str())
            .unwrap_or_default()
            .trim()
            .to_owned()
    };
    let kind = field(&head, "bug_type");
    if panic || kind == "210" {
        let message = ["panicString", "macOSPanicString"]
            .iter()
            .map(|name| field(&parsed, name))
            .find(|message| !message.is_empty())
            .unwrap_or_else(|| if head.is_null() { text } else { body }.trim().to_owned());
        return Some((2, "kernel".into(), format!("Kernel panic: {message}")));
    }
    // 309 is a crash, 109 the same in the text of macOS 11.
    if kind != "309" && kind != "109" {
        return None;
    }
    let program = field(&head, "app_name");
    let mut message = format!("{program} {} crashed", field(&head, "app_version"));
    let exception = &parsed["exception"];
    let termination = &parsed["termination"];
    for detail in [
        field(exception, "type"),
        field(exception, "signal"),
        field(exception, "subtype"),
        field(termination, "indicator"),
    ] {
        if !detail.is_empty() {
            message += &format!(", {detail}");
        }
    }
    for said in parsed["asi"].as_object().into_iter().flatten() {
        for line in said.1.as_array().into_iter().flatten() {
            message += &format!("\n{}", line.as_str().unwrap_or_default().trim());
        }
    }
    Some((3, program, message))
}

/// "2027-01-02 01:04:01.829499+0000"
fn time(text: &str) -> Option<Micros> {
    let number = |from: usize, to: usize| -> Option<i64> {
        let digits = text.get(from..to)?;
        digits
            .bytes()
            .all(|c| c.is_ascii_digit())
            .then(|| digits.parse().ok())?
    };
    let zone = text.len().checked_sub(5).filter(|at| *at >= 19)?;
    let (year, month, day) = (number(0, 4)?, number(5, 7)?, number(8, 10)?);
    let seconds = number(11, 13)? * 3600 + number(14, 16)? * 60 + number(17, 19)?;
    let fraction = match text.get(19..zone)?.strip_prefix('.') {
        Some(digits) if digits.bytes().all(|c| c.is_ascii_digit()) => {
            format!("{digits:0<6}").get(..6)?.parse().ok()?
        }
        Some(_) => return None,
        None => 0,
    };
    let offset = number(zone + 1, zone + 3)? * 3600 + number(zone + 3, zone + 5)? * 60;
    let offset = match text.as_bytes()[zone] {
        b'+' => offset,
        b'-' => -offset,
        _ => return None,
    };
    if !(1..=12).contains(&month) {
        return None;
    }
    // The days since 1970, with March as a year's first month.
    let (y, m) = if month > 2 {
        (year, month - 3)
    } else {
        (year - 1, month + 9)
    };
    let days = y * 365 + y / 4 - y / 100 + y / 400 + (m * 153 + 2) / 5 + day - 1 - 719_468;
    Some((days * 86400 + seconds - offset) * 1_000_000 + fraction)
}

fn micros(time: SystemTime) -> Micros {
    time.duration_since(UNIX_EPOCH)
        .map_or(0, |since| since.as_micros() as Micros)
}

fn now() -> Micros {
    micros(SystemTime::now())
}

fn host() -> String {
    let mut name = [0u8; 256];
    // SAFETY: at most the size of the buffer is written.
    if unsafe { libc::gethostname(name.as_mut_ptr().cast(), name.len()) } != 0 {
        return String::new();
    }
    let end = name
        .iter()
        .position(|byte| *byte == 0)
        .unwrap_or(name.len());
    let name = String::from_utf8_lossy(&name[..end]);
    truncate_utf8(name.trim_end_matches(".local"), 128).to_owned()
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::os::unix::fs::PermissionsExt;

    fn line(time: &str, kind: &str, process: &str, text: &str) -> String {
        format!(
            r#"{{"messageType":"{kind}","formatString":"{text}","subsystem":"","threadID":7,"processImagePath":"\/x\/{process}","timestamp":"{time}","eventMessage":"{text}\n"}}"#
        )
    }

    /// As `log` writes a time.
    fn stamp(at: Micros) -> String {
        let (days, second) = (at.div_euclid(DAY), at.rem_euclid(DAY) / 1_000_000);
        // Backwards from the day's number: the tests need no calendar.
        let (mut y, mut left) = (1970, days);
        let leap = |y: i64| y % 4 == 0 && (y % 100 != 0 || y % 400 == 0);
        while left >= 365 + i64::from(leap(y)) {
            left -= 365 + i64::from(leap(y));
            y += 1;
        }
        let months = [
            31,
            28 + i64::from(leap(y)),
            31,
            30,
            31,
            30,
            31,
            31,
            30,
            31,
            30,
            31,
        ];
        let mut m = 0;
        while left >= months[m] {
            left -= months[m];
            m += 1;
        }
        format!(
            "{y:04}-{:02}-{:02} {:02}:{:02}:{:02}.{:06}+0000",
            m + 1,
            left + 1,
            second / 3600,
            second / 60 % 60,
            second % 60,
            at.rem_euclid(1_000_000)
        )
    }

    #[test]
    fn reads_the_time_of_a_message() {
        assert_eq!(
            time("2027-01-02 01:04:01.829499+0000"),
            Some(1_798_851_841_829_499)
        );
        assert_eq!(
            time("2027-01-02 04:34:01.8+0330"),
            Some(1_798_851_841_800_000)
        );
        assert_eq!(
            time("2024-02-29 00:00:00-0100"),
            Some(1_709_168_400_000_000)
        );
        for at in [0, 951_782_400_000_001, 1_798_851_841_829_499] {
            assert_eq!(time(&stamp(at)), Some(at));
        }
        for bad in [
            "",
            "2027-01-02",
            "2027-13-02 01:04:01+0000",
            "2027-01-02 01:04:01.x+0000",
            "é027-01-02 01:04:01+0000",
        ] {
            assert_eq!(time(bad), None, "{bad}");
        }
    }

    #[test]
    fn ranks_what_macos_calls_an_error() {
        let level = |kind, process, subsystem: &str| {
            let mut message =
                Message::parse(line(&stamp(0), kind, process, "text").as_bytes()).unwrap();
            message.subsystem = subsystem.into();
            message.level()
        };
        assert_eq!(level("Error", "kernel", ""), 3);
        assert_eq!(level("Default", "kernel", ""), 4);
        assert_eq!(level("Error", "kernel", "com.apple.sandbox.reporting"), 6);
        assert_eq!(level("Fault", "homed", ""), 5);
        assert_eq!(level("Error", "dasd", "com.apple.libsqlite3"), 6);
        assert!(Message::parse(br#"{"count":18910,"finished":1}"#).is_none());
    }

    #[test]
    fn holds_repeats_back_and_counts_them() {
        let mut repeats = Repeats::default();
        let mut pass = |at, text| {
            let line = line(&stamp(at), "Error", "kernel", text);
            repeats.pass(&Message::parse(line.as_bytes()).unwrap())
        };
        let passed = (0..20).filter(|at| pass(*at, "again").is_some()).count();
        assert_eq!(passed, REPEATS as usize);
        assert_eq!(pass(20, "another"), Some(0));
        assert_eq!(pass(REPEATS_TIME, "again"), Some(15));
        assert_eq!(pass(REPEATS_TIME + 1, "again"), Some(0));
    }

    #[test]
    fn reads_reports_of_panics_and_crashes() {
        let (level, program, text) = report(
            "{\"bug_type\":\"210\",\"timestamp\":\"x\"}\n{\"panicString\":\"panic(cpu 0): why\\n\"}",
            false,
        )
        .unwrap();
        assert_eq!((level, program.as_str()), (2, "kernel"));
        assert_eq!(text, "Kernel panic: panic(cpu 0): why");
        assert_eq!(
            report("panic(cpu 1): old", true).unwrap().2,
            "Kernel panic: panic(cpu 1): old"
        );
        let crash = "{\"app_name\":\"App\",\"app_version\":\"1.2\",\"bug_type\":\"309\"}\n{\"exception\":{\"type\":\"EXC_CRASH\",\"signal\":\"SIGABRT\"},\"termination\":{\"indicator\":\"Abort trap: 6\"},\"asi\":{\"libsystem_c.dylib\":[\"abort() called\"]}}";
        let (level, program, text) = report(crash, false).unwrap();
        assert_eq!((level, program.as_str()), (3, "App"));
        assert_eq!(
            text,
            "App 1.2 crashed, EXC_CRASH, SIGABRT, Abort trap: 6\nabort() called"
        );
        assert!(report("{\"bug_type\":\"298\"}\n{}", false).is_none());
        assert!(report("", false).is_none());
    }

    #[test]
    fn a_place_goes_into_the_cursor_and_back() {
        let mut place = Place {
            log: Point::new(5),
            reports: Point::new(7),
            asked: 9,
        };
        assert_eq!(place.cursor(), "M5:7:9");
        let (log, reports) = (place.log.clone(), place.reports.clone());
        let before = Place {
            log,
            reports,
            asked: 0,
        };
        assert_eq!(Place::parse("M5:7"), Some(before));
        for key in 0..30 {
            place.log.add(6, key);
            place.reports.add(8, u64::from(u32::MAX) - key);
        }
        assert!(place.log.has(6, 29) && !place.log.has(6, 9) && place.log.has(5, 99));
        assert_eq!(Place::parse(&place.cursor()), Some(place.clone()));
        let request = Request {
            level: 4,
            after: place.cursor(),
        };
        assert!(request.is_valid());
        for other in [
            "", "S5:A7", "M5", "M5:x", "M-5:7", "M5+x:7", "M5:7:x", "M5:7:9:1", "s=1;i=2",
        ] {
            assert_eq!(Place::parse(other), None);
        }
    }

    /// A `log` of the test's own, in a directory with what it shows: `show`
    /// has what `past` holds, and ends with what `status` holds; the stream
    /// goes on with what `live` holds.
    struct Made(PathBuf);

    impl Made {
        fn new(name: &str, past: &str, live: &str) -> Self {
            let made = Self(env::temp_dir().join(format!("nanokvm-{name}-{}", std::process::id())));
            fs::create_dir_all(made.0.join("reports")).unwrap();
            fs::write(made.0.join("past"), past).unwrap();
            fs::write(made.0.join("live"), live).unwrap();
            fs::write(made.0.join("status"), "0").unwrap();
            let program = made.0.join("log");
            fs::write(&program, "#!/bin/sh\ncd \"${0%/*}\"\n[ \"$1\" = show ] && { echo \"$5\" >> asked; cat past; exit $(cat status); }\necho Filtering\ncat live\nexec sleep 30\n").unwrap();
            fs::set_permissions(&program, fs::Permissions::from_mode(0o755)).unwrap();
            made
        }

        fn report(&self, name: &str, written: Micros) {
            let report = self.0.join("reports").join(name);
            let text = format!("{{\"app_name\":\"{name}\",\"bug_type\":\"309\"}}\n{{}}");
            fs::write(&report, text).unwrap();
            let written = UNIX_EPOCH + Duration::from_micros(written as u64);
            let file = fs::File::open(&report).unwrap();
            file.set_modified(written).unwrap();
        }

        fn source(&self) -> Source {
            Source {
                program: self.0.join("log"),
                reports: vec![self.0.join("reports")],
                ..Source::default()
            }
        }
    }

    impl Drop for Made {
        fn drop(&mut self) {
            let _ = fs::remove_dir_all(&self.0);
        }
    }

    /// The batches until there are so many entries: each with its cursor.
    fn ask(source: &mut Source, after: &str, count: usize) -> Vec<(String, Vec<String>)> {
        let mut request = Request {
            level: 4,
            after: after.into(),
        };
        let mut batches: Vec<(String, Vec<String>)> = Vec::new();
        for _ in 0..20 {
            let batch = source.poll(&request, Duration::from_secs(1));
            assert_eq!(batch.after, request.after);
            assert_eq!((batch.state.as_str(), batch.skipped), ("", 0));
            request.after.clone_from(&batch.cursor);
            let texts = batch.entries.into_iter().map(|entry| entry.m);
            batches.push((batch.cursor, texts.collect()));
            if batches.iter().map(|(_, texts)| texts.len()).sum::<usize>() >= count {
                break;
            }
        }
        batches
    }

    fn texts(batches: Vec<(String, Vec<String>)>) -> Vec<String> {
        batches.into_iter().flat_map(|(_, texts)| texts).collect()
    }

    #[test]
    fn goes_from_the_past_to_what_comes() {
        let at = now() - 5_000_000;
        let lines = |from: i64, to: i64| -> String {
            (from..to)
                .map(|n| line(&stamp(at + n), "Error", "kernel", &format!("line {n}")) + "\n")
                .collect()
        };
        let past = lines(0, 600) + "{\"count\":600,\"finished\":1}\n";
        // The stream repeats the last message of the past.
        let made = Made::new("log", &past, &lines(599, 602));
        made.report("App", at + 1_000);
        fs::rename(made.0.join("reports/App"), made.0.join("reports/App.ips")).unwrap();

        let entries = texts(ask(&mut made.source(), "", 503));
        assert_eq!((entries.len(), entries[0].as_str()), (503, "line 100"));
        let end = ["line 599", "App  crashed", "line 600", "line 601"];
        assert_eq!(entries[499..], end);
        // Another session goes on after the place, without the report.
        let mut place = Place {
            log: Point::new(at + 598),
            reports: Point::new(at + 1_001),
            asked: 0,
        };
        place.log.sent.clear();
        let entries = texts(ask(&mut made.source(), &place.cursor(), 4));
        assert_eq!(entries, ["line 598", "line 599", "line 600", "line 601"]);
        let asked = fs::read_to_string(made.0.join("asked")).unwrap();
        let second = format!("@{}", at / 1_000_000);
        assert_eq!(asked.lines().last(), Some(second.as_str()));
    }

    /// Messages and reports of one time, at the end of a batch by the number
    /// of entries and by their size: another session has all that one has.
    #[test]
    fn loses_and_repeats_none_of_one_time() {
        let at = now() - 60_000_000;
        for (name, size) in [("count", 1), ("bytes", 1000)] {
            // The last four have one time.
            let past: String = (0..202)
                .map(|n| {
                    let text = format!("{n} {}", "x".repeat(size));
                    line(&stamp(at + n.min(198)), "Error", "kernel", &text) + "\n"
                })
                .collect();
            let made = Made::new(name, &past, "");
            for n in 0..3 {
                made.report(&format!("{n}.ips"), at + 1_000);
            }
            let batches = ask(&mut made.source(), "", 205);
            let all = texts(batches.clone());
            assert_eq!(all.len(), 205);
            assert_eq!(all.iter().collect::<HashSet<_>>().len(), 205);
            let mut had = 0;
            for (cursor, texts_then) in &batches {
                had += texts_then.len();
                if had < 205 && had > 150 {
                    let rest = texts(ask(&mut made.source(), cursor, 205 - had));
                    assert_eq!(rest, all[had..], "{name} after {had}");
                }
            }
            // Each place within the same time, too.
            let (log, reports) = (Point::new(at + 198), Point::new(at + 999));
            let mut place = Place {
                log,
                reports,
                asked: 0,
            };
            for n in 198..202 {
                let text = format!("{n} {}\n", "x".repeat(size));
                let time = at + 198;
                let bytes = [
                    &time.to_le_bytes()[..],
                    &7u64.to_le_bytes(),
                    text.as_bytes(),
                ];
                place.log.add(time, key(&bytes));
                let rest = texts(ask(&mut made.source(), &place.cursor(), 204 - n as usize));
                assert_eq!(rest, all[n as usize + 1..]);
            }
        }
    }

    /// Of more batches than one, and of a session that goes on from the first.
    #[test]
    fn tells_what_was_there_from_what_is_new() {
        let at = now() - 60_000_000;
        let say = |time, text: &str| line(&stamp(time), "Error", "kernel", text) + "\n";
        let past: String = (0..250).map(|n| say(at + n, &format!("old {n}"))).collect();
        let live = say(now() + 5_000_000, "new");
        let made = Made::new("new", &past, &live);
        made.report("old.ips", at + 1_000);
        let mut source = made.source();
        let mut request = Request {
            level: 4,
            after: String::new(),
        };
        let mut news = Vec::new();
        let mut count = 0;
        while count < 252 {
            let batch = source.poll(&request, Duration::from_secs(1));
            assert!(!batch.entries.is_empty());
            count += batch.entries.len();
            request.after = batch.cursor;
            let new = batch.entries.into_iter().filter(|entry| entry.n);
            news.extend(new.map(|entry| entry.m));
            source = made.source();
        }
        assert_eq!(news, ["new"]);
    }

    #[test]
    fn waits_for_the_rest_of_a_report() {
        let made = Made::new("part", "", "");
        let path = made.0.join("reports/App.ips");
        let whole =
            "{\"app_name\":\"App\",\"bug_type\":\"309\"}\n{\"exception\":{\"signal\":\"SIGABRT\"}}";
        let mut reports = Reports {
            directories: vec![made.0.join("reports")],
            since: Point::new(0),
            seen: HashSet::new(),
        };
        let mut look = |text: &str, age: u64| -> Vec<String> {
            fs::write(&path, text).unwrap();
            let file = fs::File::open(&path).unwrap();
            file.set_modified(std::time::SystemTime::now() - Duration::from_secs(age))
                .unwrap();
            let found = reports.new_ones(4, "mac").into_iter();
            found.map(|(_, _, entry)| entry.m).collect()
        };
        assert!(look("", 2).is_empty() && look(&whole[..60], 2).is_empty());
        assert_eq!(look(whole, 2), ["App  crashed, SIGABRT"]);
        assert!(look(whole, 2).is_empty());
        // One that stays so says what it has.
        reports.seen.clear();
        fs::write(&path, &whole[..60]).unwrap();
        let file = fs::File::open(&path).unwrap();
        file.set_modified(std::time::SystemTime::now() - Duration::from_secs(90))
            .unwrap();
        assert_eq!(reports.new_ones(4, "mac").len(), 1);
    }

    #[test]
    fn follows_a_clock_that_is_set_back() {
        let at = now() - 600_000_000;
        let say = |time, text| line(&stamp(time), "Error", "kernel", text) + "\n";
        let live = say(at + 300_000_000, "before") + &say(at, "set back") + &say(at + 1, "after");
        let made = Made::new("clock", "", &live);
        let batches = ask(&mut made.source(), "", 3);
        let cursor = batches.last().unwrap().0.clone();
        assert_eq!(texts(batches), ["before", "set back", "after"]);
        assert_eq!(Place::parse(&cursor).unwrap().log.time, at + 1);
    }

    #[test]
    fn says_when_the_past_cannot_be_read() {
        let at = now() - 60_000_000;
        let past = line(&stamp(at), "Error", "kernel", "before") + "\n";
        let live = line(&stamp(at + 1), "Error", "kernel", "after") + "\n";
        let made = Made::new("status", &past, &live);
        fs::write(made.0.join("status"), "1").unwrap();
        let mut source = made.source();
        let request = Request {
            level: 4,
            after: format!("M{}:0", at - 1),
        };
        for _ in 0..2 {
            let batch = source.poll(&request, Duration::from_millis(1500));
            assert_eq!(
                (batch.state.as_str(), batch.entries.len()),
                ("unavailable", 0)
            );
            assert_eq!(batch.cursor, request.after);
        }
        assert_eq!(source.pause, 2 * RETRY);
        // Once it can be, nothing is missing.
        fs::write(made.0.join("status"), "0").unwrap();
        source.again = None;
        assert_eq!(
            texts(ask(&mut source, &request.after, 2)),
            ["before", "after"]
        );
        let children = source.stream.as_ref().unwrap().children.lock().unwrap();
        assert_eq!(children.running.len(), 1);
        drop(children);
        // Closing stdout does not mean a child has exited. Dropping the
        // stream reaps that child even if it is still running.
        let stream = Stream {
            queue: Queue::default(),
            children: Arc::default(),
        };
        let children = stream.children.clone();
        let (_, mut output) = run(
            &children,
            Command::new("/bin/sh").args(["-c", "exec >&-; exec sleep 30"]),
        )
        .unwrap();
        assert_eq!(output.read(&mut [0]).unwrap(), 0);
        drop(stream);
        let mut programs = children.lock().unwrap();
        assert!(programs.ended);
        let status = programs.running[0].try_wait().unwrap().unwrap();
        assert!(!status.success());
        drop(programs);

        // Who is no administrator gets nothing.
        fs::write(made.0.join("log"), "#!/bin/sh\necho no >&2\nexit 77\n").unwrap();
        let batch = made.source().poll(&request, Duration::from_secs(5));
        assert_eq!(
            (batch.state.as_str(), batch.entries.len()),
            ("unavailable", 0)
        );
    }

    #[test]
    fn keeps_only_the_overlap() {
        let mut shown = Overlap::default();
        shown.add(1, 1);
        shown.add(2, 2);
        assert!(shown.has(1, 1) && shown.has(2, 2) && !shown.has(3, 3));
        assert!(!shown.has(3 + OVERLAP, 3) && shown.keys.is_empty());
    }

    /// Use the native log tools, with enough reports for a second batch.
    /// A runner need not crash a program or produce errors during this test.
    #[cfg(target_os = "macos")]
    #[test]
    fn reads_crash_reports_and_resumes_with_the_native_log() {
        let made = Made::new("native", "", "");
        let dir = made.0.join("reports");
        let start = SystemTime::now() - Duration::from_secs(3600);
        for n in 0..=super::super::MAX_ENTRIES {
            let path = dir.join(format!("{n}.ips"));
            let head = format!(r#"{{"app_name":"App","app_version":"{n}","bug_type":"309"}}"#);
            fs::write(&path, head + "\n" + r#"{"exception":{"signal":"SIGABRT"}}"#).unwrap();
            fs::File::open(path)
                .unwrap()
                .set_modified(start + Duration::from_secs(n as u64))
                .unwrap();
        }
        let native = || Source {
            reports: vec![dir.clone()],
            ..Source::default()
        };
        let mut source = native();
        // The reports precede any messages from the host.
        let mut request = Request {
            level: 6,
            after: format!("M{}:0", now() - 5_000_000),
        };
        let read = |source: &mut Source, request: &Request| {
            let batch = source.poll(request, Duration::from_secs(30));
            assert_eq!(batch.state, "");
            assert_eq!(batch.skipped, 0);
            assert!(!batch.entries.is_empty());
            assert!(batch
                .entries
                .iter()
                .all(|e| e.l <= request.level as i8 && !e.s.is_empty()));
            batch
        };
        let check = |entry: &Entry, n: usize| {
            assert_eq!((entry.l, entry.s.as_str()), (3, "App"));
            assert_eq!(entry.m, format!("App {n} crashed, SIGABRT"));
        };
        let first = read(&mut source, &request);
        for (n, entry) in first.entries.iter().enumerate() {
            check(entry, n);
        }
        request.after = first.cursor;
        let next = read(&mut source, &request);
        let again = read(&mut native(), &request);
        check(&next.entries[0], first.entries.len());
        check(&again.entries[0], first.entries.len());
        assert_eq!(next.entries[0].t, again.entries[0].t);
    }
}
