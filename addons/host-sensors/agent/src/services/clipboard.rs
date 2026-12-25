//! The shared clipboard. The KVM reads the clipboard for its copy action
//! and writes it for its paste action, while clipboard sharing is on in
//! its settings. Only text crosses, and content a password manager marks
//! as concealed is never read.
//!
//! For a NanoKVM the exchange service reads and writes the same clipboard
//! with longer texts and files (`look`, `place_text`, `place_files`), and
//! tells it that somebody at the computer copied something (`Watch`).

use crate::protocol::{
    ClipboardCapabilities, ClipboardReply, ClipboardStatus, ControlRecord, GuestOs,
    CLIPBOARD_MAX_TEXT, LONG_TEXT,
};
use std::{
    path::PathBuf,
    sync::{
        atomic::{AtomicBool, Ordering},
        mpsc, Mutex, MutexGuard, OnceLock,
    },
    thread,
    time::{Duration, Instant},
};

/// A clipboard call that hangs (an unresponsive X11 selection owner, a locked
/// Windows clipboard) must not stall the USB control loop. The request is
/// answered as failed and the worker is replaced, leaving the stuck call on
/// the abandoned thread so the next request starts clean.
const CALL_TIMEOUT: Duration = Duration::from_millis(1500);
/// The same for the exchange, which has a thread to wait on: an X11 program
/// hands over a long text in many pieces.
const LONG_CALL_TIMEOUT: Duration = Duration::from_secs(6);

/// Clipboard handles are not Send on every platform, and on X11 the pasted
/// text lives only as long as the handle that set it. One thread owns the
/// handle and serves every request until a call hangs and it is replaced.
enum Request {
    /// None when the clipboard does not open, else whether the handle has a
    /// primary selection.
    Probe(mpsc::Sender<Option<bool>>),
    /// A probe that logs nothing when the clipboard does not open.
    Recheck(mpsc::Sender<Option<bool>>),
    Get(mpsc::Sender<GetResult>),
    Set(String, mpsc::Sender<ClipboardStatus>),
    Look(mpsc::Sender<Held>),
    PlaceFiles(Vec<PathBuf>, mpsc::Sender<ClipboardStatus>),
}

pub struct GetResult {
    pub status: ClipboardStatus,
    pub truncated: bool,
    pub text: String,
}

/// What the clipboard holds.
pub enum Held {
    Text(GetResult),
    Files(Vec<PathBuf>),
}

/// The clipboard with a text of up to `LONG_TEXT` or its files.
pub fn look() -> Held {
    call_for(LONG_CALL_TIMEOUT, Request::Look, || {
        Held::Text(without_text(ClipboardStatus::Failed))
    })
}

pub fn place_text(text: String) -> bool {
    let bytes = text.len();
    placed(bytes, |reply| Request::Set(text, reply))
}

/// Puts the files there as a file manager's copy does.
pub fn place_files(files: Vec<PathBuf>) -> bool {
    placed(0, |reply| Request::PlaceFiles(files, reply))
}

fn placed(bytes: usize, request: impl FnOnce(mpsc::Sender<ClipboardStatus>) -> Request) -> bool {
    let status = call_for(LONG_CALL_TIMEOUT, request, || ClipboardStatus::Failed);
    log_answer("place", status, bytes);
    status == ClipboardStatus::Ok
}

/// Notices that another program changed the clipboard. It learns only that,
/// and reads nothing.
#[derive(Default)]
pub struct Watch {
    last: Option<u64>,
    next: Option<Instant>,
}

impl Watch {
    const INTERVAL: Duration = Duration::from_millis(100);

    pub fn changed(&mut self) -> bool {
        let now = Instant::now();
        if self.next.is_some_and(|next| now < next) {
            return false;
        }
        self.next = Some(now + Self::INTERVAL);
        let own = lock_own();
        // A write that hangs does not count for ever.
        if own
            .writing
            .is_some_and(|since| now.saturating_duration_since(since) < LONG_CALL_TIMEOUT)
        {
            return false;
        }
        self.differs(changes(), own.count)
    }

    fn differs(&mut self, count: u64, own: Option<u64>) -> bool {
        self.last.replace(count).is_some_and(|last| last != count) && own != Some(count)
    }
}

/// This program's own last write to the clipboard.
struct OwnWrite {
    /// Since when it runs.
    writing: Option<Instant>,
    /// What `changes` gave after it.
    count: Option<u64>,
}

static OWN_WRITE: Mutex<OwnWrite> = Mutex::new(OwnWrite {
    writing: None,
    count: None,
});
/// How long `changes` can take to count a write. Only on Linux it counts in
/// another thread.
const COUNTED_WITHIN: Duration = Duration::from_millis(100);

fn lock_own() -> MutexGuard<'static, OwnWrite> {
    OWN_WRITE
        .lock()
        .unwrap_or_else(|poisoned| poisoned.into_inner())
}

/// A number that another one follows with each change of the clipboard.
#[cfg(windows)]
fn changes() -> u64 {
    u64::from(unsafe { winapi::um::winuser::GetClipboardSequenceNumber() })
}

#[cfg(target_os = "macos")]
fn changes() -> u64 {
    objc2::rc::autoreleasepool(|_| {
        objc2_app_kit::NSPasteboard::generalPasteboard().changeCount() as u64
    })
}

#[cfg(not(any(target_os = "macos", windows)))]
use linux::{changes, offers_files};

#[cfg(any(target_os = "macos", windows))]
fn offers_files() -> bool {
    true
}

#[cfg(any(target_os = "macos", windows))]
fn write_files(
    clipboard: &mut arboard::Clipboard,
    files: &[PathBuf],
) -> Result<(), arboard::Error> {
    clipboard.set().file_list(files)
}

/// The file managers of Linux want another type than arboard offers.
#[cfg(not(any(target_os = "macos", windows)))]
fn write_files(
    _: &mut arboard::Clipboard,
    files: &[PathBuf],
) -> Result<(), Box<dyn std::error::Error>> {
    linux::place_files(files)
}

static WORKER: OnceLock<Mutex<mpsc::Sender<Request>>> = OnceLock::new();

/// A write also sets the primary selection: the capability this session
/// registered with.
static WRITES_PRIMARY: AtomicBool = AtomicBool::new(false);

/// Advertises access only when the clipboard opens, so a guest without one
/// (a Linux session whose compositor exposes no clipboard, say) sends no
/// capability and the KVM keeps its keystroke and screen-text fallbacks.
///
/// On Linux no one shortcut pastes everywhere: a terminal takes Ctrl+V for
/// a control character. Shift+Insert pastes in both, the primary selection
/// in a terminal and the clipboard elsewhere, so for a KVM that takes the
/// flag (`kvm_takes_primary`) a write sets both.
pub fn capabilities(kvm_takes_primary: bool) -> ClipboardCapabilities {
    advertised(call(Request::Probe, None), kvm_takes_primary)
}

/// `capabilities` for the probes that follow a failed start. It logs
/// nothing when the clipboard does not open, so those probes stay quiet.
pub fn recheck(kvm_takes_primary: bool) -> ClipboardCapabilities {
    advertised(try_call(Request::Recheck).flatten(), kvm_takes_primary)
}

/// The capabilities for a probe's answer. `write` sets the primary
/// selection exactly when these capabilities say so.
fn advertised(probe: Option<bool>, kvm_takes_primary: bool) -> ClipboardCapabilities {
    let primary = kvm_takes_primary && probe == Some(true);
    WRITES_PRIMARY.store(primary, Ordering::Release);
    ClipboardCapabilities {
        read: probe.is_some(),
        write: probe.is_some(),
        primary,
        os: guest_os(),
    }
}

#[cfg(not(any(target_os = "macos", windows)))]
use linux::primary_supported;

#[cfg(any(target_os = "macos", windows))]
fn primary_supported() -> bool {
    false
}

/// Sets the clipboard, and the primary selection when the session
/// registered it. A KVM that pastes with Shift+Insert needs both, so a
/// failed write of the primary selection answers Failed. The clipboard
/// still takes the text, for a paste by hand.
fn write(clipboard: &mut arboard::Clipboard, text: String) -> ClipboardStatus {
    let text = with_line_ends(text, cfg!(windows));
    #[cfg(not(any(target_os = "macos", windows)))]
    let primary = if WRITES_PRIMARY.load(Ordering::Acquire) {
        use arboard::{LinuxClipboardKind, SetExtLinux};
        clipboard
            .set()
            .clipboard(LinuxClipboardKind::Primary)
            .text(text.clone())
    } else {
        Ok(())
    };
    #[cfg(any(target_os = "macos", windows))]
    let primary: Result<(), arboard::Error> = Ok(());
    match (clipboard.set_text(text), primary) {
        (Ok(()), Ok(())) => ClipboardStatus::Ok,
        (Ok(()), Err(err)) => {
            eprintln!("nanokvm-agent: primary selection write failed: {err}");
            ClipboardStatus::Failed
        }
        (Err(err), _) => {
            eprintln!("nanokvm-agent: clipboard write failed: {err}");
            status_for(&err)
        }
    }
}

fn guest_os() -> GuestOs {
    if cfg!(windows) {
        GuestOs::Windows
    } else if cfg!(target_os = "macos") {
        GuestOs::MacOs
    } else {
        GuestOs::Linux
    }
}

/// Answers a clipboard control record; any other record yields None. While
/// sharing is off on the KVM it sends no requests; one that arrives anyway
/// is answered Unsupported and no text leaves the guest.
pub fn answer(record: &ControlRecord, enabled: bool) -> Option<ClipboardReply> {
    match record {
        ControlRecord::ClipboardGet { request_id } => {
            let result = if enabled {
                call(Request::Get, without_text(ClipboardStatus::Failed))
            } else {
                without_text(ClipboardStatus::Unsupported)
            };
            log_answer("get", result.status, result.text.len());
            Some(ClipboardReply::Content {
                request_id: *request_id,
                status: result.status,
                truncated: result.truncated,
                text: result.text,
            })
        }
        ControlRecord::ClipboardSet { request_id, text } => {
            let status = if enabled {
                call(
                    |reply| Request::Set(text.clone(), reply),
                    ClipboardStatus::Failed,
                )
            } else {
                ClipboardStatus::Unsupported
            };
            log_answer("set", status, text.len());
            Some(ClipboardReply::Status {
                request_id: *request_id,
                status,
            })
        }
        _ => None,
    }
}

/// The log shows whether a copy or a paste reached the sender. The text
/// itself is never logged.
fn log_answer(direction: &str, status: ClipboardStatus, bytes: usize) {
    eprintln!("nanokvm-agent: clipboard {direction} status={status:?} bytes={bytes}");
}

/// The wait, in seconds, before each of the ten probes that follow a failed
/// probe at the session's start. A desktop that is still starting opens its
/// clipboard a few seconds later, so the first waits are short. Each probe
/// that times out stalls the session for CALL_TIMEOUT and leaves a stuck
/// thread, so the waits grow and the probes stop after about six minutes.
const RETRY_WAITS: [u64; 10] = [2, 4, 8, 16, 32, 60, 60, 60, 60, 60];

/// When to probe again for a clipboard that did not open at the session's
/// start. The default has no probe due.
#[derive(Default)]
pub struct Retry {
    next: Option<std::time::Instant>,
    failed: usize,
}

impl Retry {
    pub fn due(&self, now: std::time::Instant) -> bool {
        self.next.is_some_and(|next| now >= next)
    }

    /// Records a failed probe at `now`; false when no probe follows.
    pub fn failed(&mut self, now: std::time::Instant) -> bool {
        self.next = RETRY_WAITS
            .get(self.failed)
            .map(|&wait| now + Duration::from_secs(wait));
        self.failed += 1;
        self.next.is_some()
    }
}

/// Runs one request on the worker and yields `fallback` when no answer
/// arrives in time, replacing the worker so the next request starts clean.
/// A worker that died takes the same path: its reply channel closes at once.
fn call<T>(request: impl FnOnce(mpsc::Sender<T>) -> Request, fallback: T) -> T {
    try_call(request).unwrap_or_else(|| {
        eprintln!("nanokvm-agent: clipboard worker did not answer; replacing it");
        fallback
    })
}

/// `call` without the log line: None when no answer arrives in time.
fn try_call<T>(request: impl FnOnce(mpsc::Sender<T>) -> Request) -> Option<T> {
    try_call_for(CALL_TIMEOUT, request)
}

fn call_for<T>(
    limit: Duration,
    request: impl FnOnce(mpsc::Sender<T>) -> Request,
    fallback: impl FnOnce() -> T,
) -> T {
    try_call_for(limit, request).unwrap_or_else(|| {
        eprintln!("nanokvm-agent: clipboard worker did not answer; replacing it");
        fallback()
    })
}

fn try_call_for<T>(limit: Duration, request: impl FnOnce(mpsc::Sender<T>) -> Request) -> Option<T> {
    let worker = WORKER.get_or_init(|| Mutex::new(spawn()));
    let (reply, result) = mpsc::channel();
    let _ = lock(worker).send(request(reply));
    match result.recv_timeout(limit) {
        Ok(value) => Some(value),
        Err(_) => {
            *lock(worker) = spawn();
            None
        }
    }
}

fn lock(worker: &Mutex<mpsc::Sender<Request>>) -> MutexGuard<'_, mpsc::Sender<Request>> {
    worker
        .lock()
        .unwrap_or_else(|poisoned| poisoned.into_inner())
}

fn spawn() -> mpsc::Sender<Request> {
    let (tx, rx) = mpsc::channel();
    thread::Builder::new()
        .name("clipboard".into())
        .spawn(move || serve(rx))
        .expect("spawn clipboard thread");
    tx
}

fn serve(requests: mpsc::Receiver<Request>) {
    let mut clipboard: Option<arboard::Clipboard> = None;
    // Whether that handle has a primary selection. The check can wait for
    // the compositor for ever, so it runs here: a caller gives up after
    // CALL_TIMEOUT and replaces this thread.
    let mut primary = false;
    for request in requests {
        if clipboard.is_none() {
            clipboard = match arboard::Clipboard::new() {
                Ok(handle) => {
                    primary = primary_supported();
                    Some(handle)
                }
                Err(err) => {
                    if !matches!(request, Request::Recheck(_)) {
                        eprintln!("nanokvm-agent: clipboard unavailable: {err}");
                    }
                    None
                }
            };
        }
        match request {
            Request::Probe(reply) | Request::Recheck(reply) => {
                let _ = reply.send(clipboard.is_some().then_some(primary));
            }
            Request::Get(reply) => {
                let result = match clipboard.as_mut() {
                    Some(handle) => read(handle, CLIPBOARD_MAX_TEXT),
                    None => without_text(ClipboardStatus::Unsupported),
                };
                let _ = reply.send(result);
            }
            Request::Set(text, reply) => {
                let _ = reply.send(change(clipboard.as_mut(), |handle| write(handle, text)));
            }
            Request::Look(reply) => {
                let held = match clipboard.as_mut() {
                    Some(handle) => held(handle),
                    None => Held::Text(without_text(ClipboardStatus::Unsupported)),
                };
                let _ = reply.send(held);
            }
            Request::PlaceFiles(files, reply) => {
                let status = change(clipboard.as_mut(), |handle| {
                    let written = write_files(handle, &files);
                    written.map_or_else(
                        |err| {
                            eprintln!("nanokvm-agent: files not put into the clipboard: {err}");
                            ClipboardStatus::Failed
                        },
                        |()| ClipboardStatus::Ok,
                    )
                });
                let _ = reply.send(status);
            }
        }
    }
}

/// Writes to the clipboard, and tells the watch that the change is our own.
fn change(
    clipboard: Option<&mut arboard::Clipboard>,
    write: impl FnOnce(&mut arboard::Clipboard) -> ClipboardStatus,
) -> ClipboardStatus {
    let Some(handle) = clipboard else {
        return ClipboardStatus::Unsupported;
    };
    let before = changes();
    lock_own().writing = Some(Instant::now());
    let status = write(handle);
    let written = Instant::now();
    while status == ClipboardStatus::Ok && changes() == before && written.elapsed() < COUNTED_WITHIN
    {
        thread::sleep(Duration::from_millis(5));
    }
    *lock_own() = OwnWrite {
        writing: None,
        count: Some(changes()),
    };
    status
}

/// What the concealed-content check found.
#[cfg_attr(any(target_os = "macos", windows), allow(dead_code))]
enum Checked {
    /// A password manager marked the content as secret.
    Secret,
    /// Not marked; arboard reads the text.
    Clear,
    /// Not marked, and the check read the text itself from the clipboard
    /// that it checked, or found none (Linux on Wayland).
    Read(Option<String>),
}

/// Copied files, or else the text. A file manager offers the names of the
/// files as a text too.
fn held(clipboard: &mut arboard::Clipboard) -> Held {
    if offers_files() {
        if let Ok(files) = clipboard.get().file_list() {
            if !files.is_empty() {
                return Held::Files(files);
            }
        }
    }
    Held::Text(read(clipboard, LONG_TEXT))
}

/// A clipboard whose mark cannot be checked is not read either. The text is
/// cut to `limit` bytes.
fn read(clipboard: &mut arboard::Clipboard, limit: usize) -> GetResult {
    let read = match concealed(limit) {
        Ok(Checked::Secret) => return without_text(ClipboardStatus::Denied),
        Ok(Checked::Clear) => clipboard.get_text(),
        Ok(Checked::Read(text)) => text.ok_or(arboard::Error::ContentNotAvailable),
        Err(err) => {
            eprintln!("nanokvm-agent: clipboard types not listed: {err}");
            return without_text(ClipboardStatus::Failed);
        }
    };
    match read {
        Ok(text) if text.is_empty() => without_text(ClipboardStatus::Empty),
        Ok(text) => {
            let (text, truncated) = truncate(with_line_ends(text, false), limit);
            GetResult {
                status: ClipboardStatus::Ok,
                truncated,
                text,
            }
        }
        Err(arboard::Error::ContentNotAvailable) => without_text(ClipboardStatus::Empty),
        Err(err) => {
            eprintln!("nanokvm-agent: clipboard read failed: {err}");
            without_text(status_for(&err))
        }
    }
}

fn without_text(status: ClipboardStatus) -> GetResult {
    GetResult {
        status,
        truncated: false,
        text: String::new(),
    }
}

/// Denied is reserved for concealed content, so every OS error, a locked
/// clipboard included, reports as Failed.
fn status_for(err: &arboard::Error) -> ClipboardStatus {
    match err {
        arboard::Error::ClipboardNotSupported => ClipboardStatus::Unsupported,
        _ => ClipboardStatus::Failed,
    }
}

/// The text with the line ends of Windows, or of every other system. The
/// browser's computer can have another system than this one, and a text that
/// Windows copies would leave a mark on every line of a script.
fn with_line_ends(text: String, windows: bool) -> String {
    let text = if text.contains("\r\n") {
        text.replace("\r\n", "\n")
    } else {
        text
    };
    if windows {
        text.replace('\n', "\r\n")
    } else {
        text
    }
}

/// Cuts at the last character boundary that fits the limit.
fn truncate(mut text: String, limit: usize) -> (String, bool) {
    let end = crate::protocol::truncate_utf8(&text, limit).len();
    let truncated = end < text.len();
    text.truncate(end);
    (text, truncated)
}

/// Password managers flag secrets so clipboard tools leave them alone.
#[cfg(target_os = "macos")]
fn concealed(_: usize) -> Result<Checked, Box<dyn std::error::Error>> {
    use objc2_foundation::NSString;
    let marked = objc2::rc::autoreleasepool(|_| {
        objc2_app_kit::NSPasteboard::generalPasteboard()
            .types()
            .is_some_and(|types| {
                types.containsObject(&NSString::from_str("org.nspasteboard.ConcealedType"))
            })
    });
    Ok(if marked {
        Checked::Secret
    } else {
        Checked::Clear
    })
}

#[cfg(windows)]
fn concealed(_: usize) -> Result<Checked, Box<dyn std::error::Error>> {
    use winapi::um::winuser::{IsClipboardFormatAvailable, RegisterClipboardFormatW};
    let name: Vec<u16> = "ExcludeClipboardContentFromMonitorProcessing\0"
        .encode_utf16()
        .collect();
    let marked = unsafe {
        let format = RegisterClipboardFormatW(name.as_ptr());
        format != 0 && IsClipboardFormatAvailable(format) != 0
    };
    Ok(if marked {
        Checked::Secret
    } else {
        Checked::Clear
    })
}

#[cfg(not(any(target_os = "macos", windows)))]
mod linux;
#[cfg(not(any(target_os = "macos", windows)))]
use linux::concealed;

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn truncates_on_character_boundary() {
        // A three-byte character never divides the limit evenly, so the cut
        // must step back to the previous boundary.
        let text = "€".repeat(CLIPBOARD_MAX_TEXT / 3 + 1);
        let (cut, truncated) = truncate(text, CLIPBOARD_MAX_TEXT);
        assert!(truncated);
        assert_eq!(cut.len(), CLIPBOARD_MAX_TEXT - CLIPBOARD_MAX_TEXT % 3);
        assert!(cut.chars().all(|c| c == '€'));

        let (kept, truncated) = truncate("short".to_owned(), CLIPBOARD_MAX_TEXT);
        assert!(!truncated);
        assert_eq!(kept, "short");
    }

    #[test]
    fn lines_end_as_the_system_ends_them() {
        let mixed = "a\r\nb\nc\r\n\n";
        for (windows, expected) in [(false, "a\nb\nc\n\n"), (true, "a\r\nb\r\nc\r\n\r\n")] {
            let text = with_line_ends(mixed.to_owned(), windows);
            assert_eq!(text, expected);
            assert_eq!(with_line_ends(text, windows), expected);
        }
        assert_eq!(with_line_ends("50%\r100%".to_owned(), false), "50%\r100%");
    }

    #[test]
    fn only_changes_by_others_count() {
        let mut watch = Watch::default();
        assert!(!watch.differs(7, None), "the start is no change");
        assert!(!watch.differs(7, None));
        assert!(watch.differs(8, None));
        assert!(!watch.differs(9, Some(9)), "a write of our own");
        assert!(watch.differs(10, Some(9)), "and another program after it");
        assert!(!watch.differs(10, Some(9)));
    }

    #[test]
    fn probes_ten_more_times_over_six_minutes_after_a_failed_start() {
        // The control loop asks whether a probe is due on each pass; here
        // every pass is 100 ms apart and every probe fails.
        let start = std::time::Instant::now();
        let mut retry = Retry::default();
        assert!(!retry.due(start));
        retry.failed(start);
        let mut probes = vec![Duration::ZERO];
        let mut stopped = 0;
        let mut elapsed = Duration::ZERO;
        while elapsed < Duration::from_secs(60 * 60) {
            elapsed += Duration::from_millis(100);
            if retry.due(start + elapsed) {
                probes.push(elapsed);
                if !retry.failed(start + elapsed) {
                    stopped += 1;
                }
            }
        }

        // The probe at the session's start and ten more, the last 362 s
        // after the first; the retry stops once.
        assert_eq!(probes.len(), 11);
        assert_eq!(probes[1], Duration::from_secs(2));
        assert_eq!(probes[10], Duration::from_secs(362));
        assert_eq!(stopped, 1);
        // A desktop that starts slowly gets short waits first; later waits
        // are never shorter than the one before.
        let waits: Vec<_> = probes.windows(2).map(|pair| pair[1] - pair[0]).collect();
        assert!(waits.windows(2).all(|pair| pair[1] >= pair[0]));
    }

    #[cfg(target_os = "macos")]
    #[test]
    #[ignore = "changes the clipboard"]
    fn a_secret_on_the_pasteboard_is_not_read() {
        use objc2_foundation::NSString;
        assert!(capabilities(true).read);
        let set = ControlRecord::ClipboardSet {
            request_id: 1,
            text: "Привет, Mac".into(),
        };
        answer(&set, true);
        let get = || match answer(&ControlRecord::ClipboardGet { request_id: 2 }, true) {
            Some(ClipboardReply::Content { status, text, .. }) => (status, text),
            other => panic!("{other:?}"),
        };
        assert_eq!(get(), (ClipboardStatus::Ok, "Привет, Mac".to_owned()));
        // As a password manager marks what it copies.
        let marked = objc2_app_kit::NSPasteboard::generalPasteboard().setString_forType(
            &NSString::from_str(""),
            &NSString::from_str("org.nspasteboard.ConcealedType"),
        );
        assert!(marked);
        assert_eq!(get(), (ClipboardStatus::Denied, String::new()));
    }

    #[test]
    fn refuses_requests_while_sharing_is_off() {
        assert_eq!(
            answer(&ControlRecord::ClipboardGet { request_id: 3 }, false),
            Some(ClipboardReply::Content {
                request_id: 3,
                status: ClipboardStatus::Unsupported,
                truncated: false,
                text: String::new(),
            })
        );
        assert_eq!(
            answer(
                &ControlRecord::ClipboardSet {
                    request_id: 4,
                    text: "secret".into(),
                },
                false,
            ),
            Some(ClipboardReply::Status {
                request_id: 4,
                status: ClipboardStatus::Unsupported,
            })
        );
    }
}
