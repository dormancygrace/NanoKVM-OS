//! File reception. The browser drops files on the KVM, which relays them
//! over USB; they are written one at a time into the user's Downloads
//! folder, or the home folder when there is none. A credit window paces
//! the transfer, and a partial file is deleted.
//!
//! A NanoKVM says before the files what they are for (`Batch`). Files and
//! long texts for the clipboard go there once all of them have arrived, and a
//! transfer that a break of the connection ended goes on where it stopped.

use super::{
    clipboard,
    credit::{Credit, WINDOW},
    received::{self, Slot},
};
use crate::protocol::{
    Batch, DroppedFile, ExchangeReply, FileCapabilities, FileRecord, FileReply, FileStatus, Placed,
    Target, LONG_TEXT,
};
use std::{
    collections::VecDeque,
    fs::{self, File, OpenOptions},
    io::{Seek, SeekFrom, Write},
    path::{Component, Path, PathBuf},
    sync::Arc,
    thread,
};

pub fn capabilities(allowed: bool) -> FileCapabilities {
    FileCapabilities {
        receive: allowed && receive_dir().is_some(),
    }
}

/// Where a file is in its batch.
#[derive(Clone)]
struct Place {
    batch: Arc<Batch>,
    index: usize,
    count: usize,
}

struct Queued {
    file: DroppedFile,
    place: Option<Place>,
}

/// What takes the bytes: a file, or the memory for a text.
enum Sink {
    File(File, PathBuf),
    Text(Vec<u8>),
}

impl Sink {
    fn write(&mut self, data: &[u8]) -> std::io::Result<()> {
        match self {
            Self::File(file, _) => file.write_all(data),
            Self::Text(text) => {
                text.extend_from_slice(data);
                Ok(())
            }
        }
    }

    fn path(&self) -> &Path {
        match self {
            Self::File(_, path) => path,
            Self::Text(_) => Path::new(""),
        }
    }
}

/// The file being written. Files are written one at a time, in drop order.
struct Active {
    id: u32,
    name: String,
    size: u64,
    sink: Sink,
    received: u64,
    credit: Credit,
    place: Option<Place>,
}

/// How the next file starts.
enum Opened {
    /// With the bytes after these.
    At(Sink, u64),
    /// Not at all: an earlier connection brought all of it.
    Whole(PathBuf),
}

type Reply = Box<dyn Fn(FileReply) + Send>;
type Notify = Arc<dyn Fn(ExchangeReply) + Send + Sync>;

/// One session's file reception, driven by the thread that reads the USB
/// link; replies go out through `reply` and `notify`, on whatever thread
/// owns the wire.
pub struct Files {
    destination: Option<PathBuf>,
    allowed: bool,
    /// What the KVM said about the files that it names next.
    announced: Option<Batch>,
    /// The batches of this session, by key.
    batches: Vec<String>,
    pending: VecDeque<Queued>,
    active: Option<Active>,
    reply: Reply,
    notify: Notify,
}

impl Files {
    pub fn new(
        allowed: bool,
        reply: impl Fn(FileReply) + Send + 'static,
        notify: impl Fn(ExchangeReply) + Send + Sync + 'static,
    ) -> Self {
        let mut files = Self::in_dir(receive_dir(), reply, notify);
        files.allowed = allowed;
        files
    }

    fn in_dir(
        destination: Option<PathBuf>,
        reply: impl Fn(FileReply) + Send + 'static,
        notify: impl Fn(ExchangeReply) + Send + Sync + 'static,
    ) -> Self {
        Self {
            destination,
            allowed: true,
            announced: None,
            batches: Vec::new(),
            pending: VecDeque::new(),
            active: None,
            reply: Box::new(reply),
            notify: Arc::new(notify),
        }
    }

    pub fn set_allowed(&mut self, allowed: bool) {
        self.allowed = allowed;
        if !allowed {
            // Drain queued transfers first: finish must not open the next file.
            while let Some(next) = self.pending.pop_front() {
                self.done(next.file.transfer_id, FileStatus::Cancelled, Path::new(""));
            }
            self.finish(FileStatus::Cancelled);
        }
    }

    pub fn handle(&mut self, record: FileRecord) {
        match record {
            FileRecord::Batch(batch) => self.announced = Some(batch),
            FileRecord::Drop { files } => self.queue(files),
            FileRecord::Chunk {
                transfer_id,
                offset,
                data,
            } => self.receive_chunk(transfer_id, offset, &data),
            FileRecord::Cancel { transfer_id } => self.cancel(transfer_id),
            FileRecord::Pause { transfer_id } => {
                if self.active.as_ref().is_some_and(|a| a.id == transfer_id) {
                    self.pause();
                    self.done(transfer_id, FileStatus::Cancelled, Path::new(""));
                    self.open_next();
                } else {
                    self.cancel(transfer_id);
                }
            }
        }
    }

    fn queue(&mut self, files: Vec<DroppedFile>) {
        let batch = self.announced.take().map(Arc::new);
        let refused = !self.allowed
            || batch
                .as_ref()
                .is_some_and(|batch| !self.accepts(batch, &files));
        if refused {
            for file in files {
                self.done(file.transfer_id, FileStatus::Failed, Path::new(""));
            }
            return;
        }
        if let Some(batch) = &batch {
            received::begin(&batch.key, batch.target);
            self.batches.push(batch.key.clone());
        }
        let count = files.len();
        self.pending
            .extend(files.into_iter().enumerate().map(|(index, file)| Queued {
                file,
                place: batch.clone().map(|batch| Place {
                    batch,
                    index,
                    count,
                }),
            }));
        self.open_next();
    }

    /// Whether the batch can be received here; tells the KVM why not.
    fn accepts(&self, batch: &Batch, files: &[DroppedFile]) -> bool {
        let refuse = |status| {
            (self.notify)(ExchangeReply::Placed {
                batch: batch.id,
                status,
            });
            false
        };
        let size = files
            .iter()
            .fold(0_u64, |sum, file| sum.saturating_add(file.size));
        if batch.target == Target::Text {
            return (files.len() == 1 && size <= LONG_TEXT as u64) || refuse(Placed::Failed);
        }
        let Some(folder) = self.folder(batch) else {
            return refuse(Placed::Failed);
        };
        let have = files.iter().enumerate().fold(0, |sum, (index, file)| {
            sum + received::find(&batch.key, index, file.size).map_or(0, |slot| slot.received)
        });
        match received::free_space(&folder) {
            Some(free) if free < size - have => refuse(Placed::NoSpace),
            _ => true,
        }
    }

    fn folder(&self, batch: &Batch) -> Option<PathBuf> {
        match batch.target {
            Target::Files => received::folder(&batch.key),
            _ => self.destination.clone(),
        }
    }

    fn done(&self, transfer_id: u32, status: FileStatus, path: &Path) {
        let path = match status {
            FileStatus::Ok => path.to_string_lossy().into_owned(),
            _ => String::new(),
        };
        (self.reply)(FileReply::Done {
            transfer_id,
            status,
            path,
        });
    }

    /// Creates the next queued file once no file is being written.
    fn open_next(&mut self) {
        while self.active.is_none() {
            let Some(next) = self.pending.pop_front() else {
                return;
            };
            let Queued { file, place } = next;
            let transfer_id = file.transfer_id;
            let (sink, received) = match self.open(&file, place.as_ref()) {
                Ok(Opened::At(sink, received)) => (sink, received),
                Ok(Opened::Whole(path)) => {
                    (self.notify)(ExchangeReply::Resume {
                        transfer_id,
                        offset: file.size,
                    });
                    self.done(transfer_id, FileStatus::Ok, &path);
                    self.place(place, None);
                    continue;
                }
                Err(err) => {
                    eprintln!("nanokvm-agent: could not create {}: {err}", file.name);
                    self.done(transfer_id, FileStatus::Failed, Path::new(""));
                    continue;
                }
            };
            if received > 0 {
                (self.notify)(ExchangeReply::Resume {
                    transfer_id,
                    offset: received,
                });
            }
            (self.reply)(FileReply::Ready {
                transfer_id,
                credit: WINDOW,
            });
            self.active = Some(Active {
                id: transfer_id,
                name: file.name,
                size: file.size,
                sink,
                received,
                credit: Credit::after(received),
                place,
            });
            if file.size == 0 {
                // Nothing will arrive; the file is complete as created.
                self.finish(FileStatus::Ok);
            }
        }
    }

    fn open(&self, file: &DroppedFile, place: Option<&Place>) -> Result<Opened, String> {
        let destination = match place {
            Some(place) if place.batch.target == Target::Text => {
                return Ok(Opened::At(Sink::Text(Vec::new()), 0));
            }
            Some(place) => {
                if let Some(slot) = received::find(&place.batch.key, place.index, file.size) {
                    if slot.received == slot.size {
                        return Ok(Opened::Whole(slot.path));
                    }
                    if let Ok(partial) = reopen(&slot) {
                        return Ok(Opened::At(Sink::File(partial, slot.path), slot.received));
                    }
                }
                self.folder(&place.batch)
            }
            None => self.destination.clone(),
        };
        let folder = destination.ok_or("no Downloads or home folder is available")?;
        let (created, path) = create_unique(&folder, &file.name)?;
        mark_as_received(&path);
        Ok(Opened::At(Sink::File(created, path), 0))
    }

    fn receive_chunk(&mut self, transfer_id: u32, offset: u64, data: &[u8]) {
        // A chunk for a transfer that ended is the KVM draining its credit.
        let Some(active) = self.active.as_mut().filter(|a| a.id == transfer_id) else {
            return;
        };
        let end = active.received + data.len() as u64;
        if offset != active.received || !active.credit.covers(end) || end > active.size {
            eprintln!(
                "nanokvm-agent: file chunk for {} is out of sequence or exceeds credit",
                active.name
            );
            return self.finish(FileStatus::Failed);
        }
        if let Err(err) = active.sink.write(data) {
            eprintln!("nanokvm-agent: writing {} failed: {err}", active.name);
            return self.finish(FileStatus::Failed);
        }
        active.received = end;
        if end == active.size {
            self.finish(FileStatus::Ok);
        } else if let Some(bytes) = active.credit.consume(data.len()) {
            (self.reply)(FileReply::Credit { transfer_id, bytes });
        }
    }

    fn cancel(&mut self, transfer_id: u32) {
        if self.active.as_ref().is_some_and(|a| a.id == transfer_id) {
            self.finish(FileStatus::Cancelled);
        } else if let Some(at) = self
            .pending
            .iter()
            .position(|next| next.file.transfer_id == transfer_id)
        {
            self.pending.remove(at);
            self.done(transfer_id, FileStatus::Cancelled, Path::new(""));
        }
    }

    /// Ends the active transfer: keeps a complete file, deletes a partial
    /// one, reports it, and starts the next file in the queue.
    fn finish(&mut self, status: FileStatus) {
        let Some(active) = self.active.take() else {
            return;
        };
        let path = active.sink.path().to_owned();
        let text = match active.sink {
            Sink::File(file, path) => {
                drop(file);
                if status != FileStatus::Ok {
                    let _ = fs::remove_file(&path);
                }
                None
            }
            Sink::Text(text) => Some(text),
        };
        if let Some(Place { batch, index, .. }) = &active.place {
            if status != FileStatus::Ok {
                received::forget(&batch.key, *index);
            } else if text.is_none() {
                let slot = Slot {
                    path: path.clone(),
                    size: active.size,
                    received: active.size,
                };
                received::keep(&batch.key, *index, slot);
            }
        }
        self.done(active.id, status, &path);
        if status == FileStatus::Ok {
            self.place(active.place, text);
        }
        self.open_next();
    }

    /// Closes the active file as far as it is. One that arrived in part
    /// waits for the rest when the KVM can name it again, and goes otherwise.
    fn pause(&mut self) {
        let Some(active) = self.active.take() else {
            return;
        };
        let Sink::File(file, path) = active.sink else {
            return;
        };
        drop(file);
        let Some(Place { batch, index, .. }) = active.place else {
            let _ = fs::remove_file(path);
            return;
        };
        let slot = Slot {
            path,
            size: active.size,
            received: active.received,
        };
        received::keep(&batch.key, index, slot);
        received::pause(&batch.key);
    }

    /// Puts a batch into the clipboard once all of it is here. A clipboard
    /// that does not answer must not keep the USB link waiting.
    fn place(&self, place: Option<Place>, text: Option<Vec<u8>>) {
        let Some(Place { batch, count, .. }) = place else {
            return;
        };
        let set: Box<dyn FnOnce() -> bool + Send> = match text {
            Some(text) => Box::new(|| String::from_utf8(text).is_ok_and(clipboard::place_text)),
            None => match received::complete(&batch.key, count) {
                Some(files) if batch.target == Target::Files => {
                    Box::new(|| clipboard::place_files(files))
                }
                _ => return,
            },
        };
        let notify = self.notify.clone();
        thread::spawn(move || {
            let status = if set() { Placed::Ok } else { Placed::Failed };
            notify(ExchangeReply::Placed {
                batch: batch.id,
                status,
            });
        });
    }
}

impl Drop for Files {
    /// The session ended: nothing more arrives in it.
    fn drop(&mut self) {
        self.pause();
        for key in &self.batches {
            received::pause(key);
        }
    }
}

/// Opens a file that arrived in part, after its last received byte.
fn reopen(slot: &Slot) -> std::io::Result<File> {
    let mut file = OpenOptions::new().write(true).open(&slot.path)?;
    file.set_len(slot.received)?;
    file.seek(SeekFrom::End(0))?;
    Ok(file)
}

fn receive_dir() -> Option<PathBuf> {
    // Respect redirected Windows known folders and Linux XDG user directories.
    existing_destination(dirs::download_dir(), dirs::home_dir())
}

fn existing_destination(downloads: Option<PathBuf>, home: Option<PathBuf>) -> Option<PathBuf> {
    downloads
        .filter(|path| path.is_dir())
        .or_else(|| home.filter(|path| path.is_dir()))
}

/// Marks the file as one that came from another computer, as a browser
/// marks a download, so that the OS checks it before it opens or runs it.
/// Windows and macOS have such a mark. A file system that cannot store the
/// mark leaves the file without it.
#[cfg(windows)]
fn mark_as_received(path: &Path) {
    let mut stream = path.as_os_str().to_owned();
    stream.push(":Zone.Identifier");
    // Zone 3 is the Internet zone.
    let _ = fs::write(stream, "[ZoneTransfer]\r\nZoneId=3\r\n");
}

#[cfg(target_os = "macos")]
fn mark_as_received(path: &Path) {
    use std::{
        os::unix::ffi::OsStrExt,
        time::{SystemTime, UNIX_EPOCH},
    };
    let Ok(path) = std::ffi::CString::new(path.as_os_str().as_bytes()) else {
        return;
    };
    let seconds = SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map_or(0, |since| since.as_secs());
    // The flags of a download that the user has not opened yet, the time,
    // and the program that stored the file.
    let quarantine = format!("0081;{seconds:08x};NanoKVM OS Agent;");
    unsafe {
        libc::setxattr(
            path.as_ptr(),
            c"com.apple.quarantine".as_ptr(),
            quarantine.as_ptr().cast(),
            quarantine.len(),
            0,
            0,
        );
    }
}

#[cfg(not(any(windows, target_os = "macos")))]
fn mark_as_received(_: &Path) {}

/// Whether this computer stores `name` as a file with exactly that name in
/// the destination folder. The protocol makes the name one path component;
/// this refuses what the OS or a file manager reads differently.
fn storable(name: &str) -> bool {
    let mut components = Path::new(name).components();
    // Embeddings, overrides and isolates make a file manager show the name
    // in another order than it is stored, which can hide the extension.
    let reorders = |c| matches!(c, '\u{202A}'..='\u{202E}' | '\u{2066}'..='\u{2069}');
    matches!(
        (components.next(), components.next()),
        (Some(Component::Normal(_)), None)
    ) && !name.chars().any(reorders)
        && (!cfg!(windows) || storable_on_windows(name))
}

/// Windows reads a colon as a drive or as a stream of another file, drops
/// trailing dots and spaces, and opens a device for a reserved name, with
/// or without an extension.
fn storable_on_windows(name: &str) -> bool {
    let stem = name.split('.').next().unwrap_or(name).trim_end_matches(' ');
    let stem = stem.to_ascii_uppercase();
    let port = |prefix| {
        stem.strip_prefix(prefix)
            .is_some_and(|number| number.chars().count() == 1 && "0123456789¹²³".contains(number))
    };
    let device = matches!(
        stem.as_str(),
        "CON" | "PRN" | "AUX" | "NUL" | "CONIN$" | "CONOUT$"
    ) || port("COM")
        || port("LPT");
    !name.contains(':') && !name.ends_with(['.', ' ']) && !device
}

/// Creates `name` in `dir`, or the first "name (n)" that does not exist yet.
fn create_unique(dir: &Path, name: &str) -> Result<(File, PathBuf), String> {
    if !storable(name) {
        return Err("this computer cannot store a file with that name".into());
    }
    let (stem, extension) = match name.rsplit_once('.') {
        Some((stem, ext)) if !stem.is_empty() => (stem, Some(ext)),
        _ => (name, None),
    };
    for attempt in 0..1000u32 {
        let candidate = match (attempt, extension) {
            (0, _) => name.to_owned(),
            (n, Some(ext)) => format!("{stem} ({}).{ext}", n + 1),
            (n, None) => format!("{stem} ({})", n + 1),
        };
        let path = dir.join(candidate);
        match OpenOptions::new().write(true).create_new(true).open(&path) {
            Ok(file) => return Ok((file, path)),
            Err(err) if err.kind() == std::io::ErrorKind::AlreadyExists => continue,
            Err(err) => return Err(format!("{}: {err}", path.display())),
        }
    }
    Err(format!("too many files named {name}"))
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::services::credit::STEP as CREDIT_STEP;
    use std::sync::{Arc, Mutex};

    type Replies = Arc<Mutex<Vec<FileReply>>>;

    fn files_in_temp_dir(tag: &str) -> (Files, Replies, PathBuf) {
        let dir = std::env::temp_dir().join(format!("file-{tag}-{}", std::process::id()));
        let _ = fs::remove_dir_all(&dir);
        fs::create_dir_all(&dir).unwrap();
        let replies: Replies = Arc::default();
        let sink = replies.clone();
        let files = session(&dir, &sink).0;
        (files, replies, dir)
    }

    /// A session that writes to `dir`, and what it says about batches.
    fn session(dir: &Path, replies: &Replies) -> (Files, Arc<Mutex<Vec<ExchangeReply>>>) {
        let (sink, notices) = (replies.clone(), Arc::<Mutex<Vec<_>>>::default());
        let notes = notices.clone();
        let files = Files::in_dir(
            Some(dir.to_owned()),
            move |reply| sink.lock().unwrap().push(reply),
            move |notice| notes.lock().unwrap().push(notice),
        );
        (files, notices)
    }

    fn take(replies: &Replies) -> Vec<FileReply> {
        std::mem::take(&mut *replies.lock().unwrap())
    }

    fn dropped(transfer_id: u32, size: u64, name: &str) -> DroppedFile {
        DroppedFile {
            transfer_id,
            size,
            name: name.into(),
        }
    }

    fn chunk(transfer_id: u32, offset: u64, data: &[u8]) -> FileRecord {
        FileRecord::Chunk {
            transfer_id,
            offset,
            data: data.to_vec(),
        }
    }

    #[test]
    fn downloads_are_preferred_with_home_as_the_fallback() {
        let (_, _, home) = files_in_temp_dir("destination");
        let downloads = home.join("custom-downloads");
        assert_eq!(
            existing_destination(None, Some(home.clone())),
            Some(home.clone())
        );
        assert_eq!(
            existing_destination(Some(downloads.clone()), Some(home.clone())),
            Some(home.clone())
        );
        fs::write(&downloads, b"not a directory").unwrap();
        assert_eq!(
            existing_destination(Some(downloads.clone()), Some(home.clone())),
            Some(home.clone())
        );
        fs::remove_file(&downloads).unwrap();
        fs::create_dir(&downloads).unwrap();
        assert_eq!(
            existing_destination(Some(downloads.clone()), Some(home.clone())),
            Some(downloads.clone())
        );
        assert_eq!(
            existing_destination(Some(downloads), None),
            Some(home.join("custom-downloads"))
        );
        assert_eq!(existing_destination(None, None), None);
        assert_eq!(existing_destination(None, Some(home.join("missing"))), None);
        fs::remove_dir_all(home).unwrap();
    }

    #[test]
    fn missing_destination_refuses_the_transfer() {
        let replies: Replies = Arc::default();
        let sink = replies.clone();
        let mut files = Files::in_dir(None, move |reply| sink.lock().unwrap().push(reply), |_| {});
        files.handle(FileRecord::Drop {
            files: vec![dropped(1, 0, "no-destination.txt")],
        });
        assert_eq!(
            take(&replies),
            vec![FileReply::Done {
                transfer_id: 1,
                status: FileStatus::Failed,
                path: String::new(),
            }]
        );
    }

    #[test]
    fn disabling_files_cancels_active_and_queued_transfers_and_can_resume() {
        let (mut files, replies, dir) = files_in_temp_dir("permission");
        files.handle(FileRecord::Drop {
            files: vec![dropped(1, 8, "active.bin"), dropped(2, 8, "queued.bin")],
        });
        files.handle(chunk(1, 0, b"data"));
        take(&replies);
        files.set_allowed(false);
        assert!(!dir.join("active.bin").exists());
        assert!(!dir.join("queued.bin").exists());
        let cancelled = take(&replies);
        assert_eq!(cancelled.len(), 2);
        assert!(cancelled.iter().all(|r| matches!(
            r,
            FileReply::Done {
                status: FileStatus::Cancelled,
                ..
            }
        )));
        files.handle(chunk(1, 4, b"data"));
        files.handle(FileRecord::Drop {
            files: vec![dropped(3, 0, "blocked.txt")],
        });
        assert!(!dir.join("blocked.txt").exists());
        assert!(matches!(
            take(&replies)[0],
            FileReply::Done {
                status: FileStatus::Failed,
                ..
            }
        ));
        files.set_allowed(true);
        files.handle(FileRecord::Drop {
            files: vec![dropped(4, 0, "allowed.txt")],
        });
        assert!(dir.join("allowed.txt").exists());
        drop(files);
        fs::remove_dir_all(dir).unwrap();
    }

    #[test]
    fn unique_names_step_past_existing_files() {
        let (_, _, dir) = files_in_temp_dir("unique");
        let (_, first) = create_unique(&dir, "report.pdf").unwrap();
        let (_, second) = create_unique(&dir, "report.pdf").unwrap();
        let (_, third) = create_unique(&dir, "report.pdf").unwrap();
        assert_eq!(first.file_name().unwrap(), "report.pdf");
        assert_eq!(second.file_name().unwrap(), "report (2).pdf");
        assert_eq!(third.file_name().unwrap(), "report (3).pdf");
        let (_, dotfile) = create_unique(&dir, ".env").unwrap();
        let (_, dotfile2) = create_unique(&dir, ".env").unwrap();
        assert_eq!(dotfile.file_name().unwrap(), ".env");
        assert_eq!(dotfile2.file_name().unwrap(), ".env (2)");
        let _ = fs::remove_dir_all(&dir);
    }

    #[cfg(windows)]
    #[test]
    fn a_received_file_has_the_mark_of_a_download() {
        let (mut files, _, dir) = files_in_temp_dir("mark");
        files.handle(FileRecord::Drop {
            files: vec![dropped(1, 4, "tool.exe")],
        });
        files.handle(chunk(1, 0, b"data"));
        assert_eq!(fs::read(dir.join("tool.exe")).unwrap(), b"data");
        let zone = fs::read_to_string(dir.join("tool.exe:Zone.Identifier")).unwrap();
        assert_eq!(zone, "[ZoneTransfer]\r\nZoneId=3\r\n");
        let _ = fs::remove_dir_all(&dir);
    }

    #[cfg(target_os = "macos")]
    #[test]
    fn a_received_file_is_in_quarantine() {
        use std::os::unix::ffi::OsStrExt;
        let (mut files, _, dir) = files_in_temp_dir("mark");
        files.handle(FileRecord::Drop {
            files: vec![dropped(1, 4, "tool.command")],
        });
        files.handle(chunk(1, 0, b"data"));
        let path = std::ffi::CString::new(dir.join("tool.command").as_os_str().as_bytes()).unwrap();
        let mut value = [0u8; 128];
        let length = unsafe {
            libc::getxattr(
                path.as_ptr(),
                c"com.apple.quarantine".as_ptr(),
                value.as_mut_ptr().cast(),
                value.len(),
                0,
                0,
            )
        };
        assert!(length > 0, "no quarantine attribute");
        let value = std::str::from_utf8(&value[..length as usize]).unwrap();
        assert!(value.starts_with("0081;"), "{value}");
        assert!(value.ends_with(";NanoKVM OS Agent;"), "{value}");
        let _ = fs::remove_dir_all(&dir);
    }

    /// Drops one empty file and returns whether the transfer ended Ok.
    fn drop_stores(files: &mut Files, replies: &Replies, name: &str) -> bool {
        files.handle(FileRecord::Drop {
            files: vec![dropped(1, 0, name)],
        });
        take(replies).iter().any(|reply| {
            matches!(
                reply,
                FileReply::Done {
                    status: FileStatus::Ok,
                    ..
                }
            )
        })
    }

    #[test]
    fn a_name_that_shows_in_another_order_is_refused() {
        let (mut files, replies, dir) = files_in_temp_dir("reorder");
        assert!(!drop_stores(&mut files, &replies, "invoice\u{202e}fdp.exe"));
        assert!(!drop_stores(&mut files, &replies, "a\u{2066}b.txt"));
        assert_eq!(fs::read_dir(&dir).unwrap().count(), 0);
        // A joiner inside an emoji is part of an ordinary name.
        assert!(drop_stores(
            &mut files,
            &replies,
            "family \u{1f468}\u{200d}\u{1f469}.txt"
        ));
        let _ = fs::remove_dir_all(&dir);
    }

    #[test]
    fn windows_refuses_drives_streams_devices_and_trailing_dots() {
        for name in [
            "C:escape.txt",
            "victim.txt:hidden",
            "victim.txt::$DATA",
            "NUL",
            "nul.txt",
            "Con",
            "AUX.tar.gz",
            "PRN ",
            "COM1",
            "com9.log",
            "LPT\u{b2}",
            "CONOUT$",
            "trail.txt.",
            "trail.txt ",
        ] {
            assert!(!storable_on_windows(name), "{name:?} accepted");
        }
        for name in [
            "report.pdf",
            ".hidden",
            "a b.txt",
            "console.txt",
            "COM10",
            "nullable",
            "auxiliary.md",
        ] {
            assert!(storable_on_windows(name), "{name:?} refused");
        }
    }

    /// The names go through the service on a real Windows file system: none
    /// of them leaves the folder, adds a stream to a file in it, or changes
    /// on the way to the disk.
    #[cfg(windows)]
    #[test]
    fn windows_writes_nothing_for_a_name_it_reads_differently() {
        let (mut files, replies, dir) = files_in_temp_dir("windows-names");
        fs::write(dir.join("victim.txt"), b"original").unwrap();
        // A drive-relative name resolves against the current directory of
        // that drive.
        let drive = dir.to_string_lossy()[..2].to_owned();
        let escape = format!("nanokvm-agent-escape-{}.txt", std::process::id());
        let escaped = std::env::current_dir().unwrap().join(&escape);
        for name in [
            format!("{drive}{escape}"),
            "victim.txt:hidden".into(),
            "NUL".into(),
            "trail.txt.".into(),
            "trail.txt ".into(),
        ] {
            assert!(!drop_stores(&mut files, &replies, &name), "{name:?} stored");
        }
        let left_the_folder = fs::remove_file(&escaped).is_ok();
        assert!(!left_the_folder, "{escaped:?} was written");
        let names: Vec<_> = fs::read_dir(&dir)
            .unwrap()
            .map(|entry| entry.unwrap().file_name())
            .collect();
        assert_eq!(names, ["victim.txt"]);
        assert!(fs::read(dir.join("victim.txt:hidden")).is_err());
        let _ = fs::remove_dir_all(&dir);
    }

    #[test]
    fn files_are_written_one_at_a_time_in_drop_order() {
        let (mut files, replies, dir) = files_in_temp_dir("queue");
        files.handle(FileRecord::Drop {
            files: vec![
                dropped(1, 4, "first.bin"),
                dropped(2, 0, "empty.bin"),
                dropped(3, 4, "third.bin"),
            ],
        });
        // The first file is open and offered credit; the empty one is
        // complete as created; the third waits its turn.
        assert_eq!(
            take(&replies),
            vec![FileReply::Ready {
                transfer_id: 1,
                credit: WINDOW
            }]
        );
        assert_eq!(files.active.as_ref().unwrap().id, 1);

        files.handle(chunk(1, 0, b"data"));
        let after_first = take(&replies);
        assert_eq!(after_first.len(), 4, "{after_first:?}");
        assert!(matches!(
            after_first[0],
            FileReply::Done {
                transfer_id: 1,
                status: FileStatus::Ok,
                ..
            }
        ));
        assert!(matches!(
            after_first[1],
            FileReply::Ready { transfer_id: 2, .. }
        ));
        assert!(matches!(
            after_first[2],
            FileReply::Done {
                transfer_id: 2,
                status: FileStatus::Ok,
                ..
            }
        ));
        assert!(matches!(
            after_first[3],
            FileReply::Ready { transfer_id: 3, .. }
        ));
        assert_eq!(fs::read(dir.join("first.bin")).unwrap(), b"data");
        assert!(dir.join("empty.bin").exists());
        let _ = fs::remove_dir_all(&dir);
    }

    #[test]
    fn credit_follows_consumption() {
        let (mut files, replies, dir) = files_in_temp_dir("credit");
        files.handle(FileRecord::Drop {
            files: vec![dropped(5, u64::from(WINDOW) * 2, "big.bin")],
        });
        take(&replies);
        let half_step = vec![0u8; CREDIT_STEP as usize / 2];
        // Consuming less than a step grants nothing; reaching it grants
        // exactly what was consumed.
        files.handle(chunk(5, 0, &half_step));
        assert!(take(&replies).is_empty());
        files.handle(chunk(5, CREDIT_STEP / 2, &half_step));
        assert_eq!(
            take(&replies),
            vec![FileReply::Credit {
                transfer_id: 5,
                bytes: CREDIT_STEP as u32
            }]
        );
        assert_eq!(
            files.active.as_ref().unwrap().credit.granted(),
            u64::from(WINDOW) + CREDIT_STEP
        );
        let _ = fs::remove_dir_all(&dir);
    }

    #[test]
    fn a_cancelled_or_misordered_transfer_leaves_no_partial_file() {
        let (mut files, replies, dir) = files_in_temp_dir("cancel");
        files.handle(FileRecord::Drop {
            files: vec![
                dropped(1, 8, "a.bin"),
                dropped(2, 8, "b.bin"),
                dropped(3, 8, "c.bin"),
            ],
        });
        files.handle(chunk(1, 0, b"data"));
        take(&replies);
        // Cancelling the active transfer deletes its partial file and opens
        // the next; cancelling a queued transfer only reports it.
        files.handle(FileRecord::Cancel { transfer_id: 1 });
        assert!(!dir.join("a.bin").exists());
        assert!(dir.join("b.bin").exists());
        files.handle(FileRecord::Cancel { transfer_id: 3 });
        let ended = take(&replies);
        assert!(matches!(
            ended[0],
            FileReply::Done {
                transfer_id: 1,
                status: FileStatus::Cancelled,
                ..
            }
        ));
        assert!(matches!(ended[1], FileReply::Ready { transfer_id: 2, .. }));
        assert!(matches!(
            ended[2],
            FileReply::Done {
                transfer_id: 3,
                status: FileStatus::Cancelled,
                ..
            }
        ));
        // A chunk at the wrong offset fails the transfer.
        files.handle(chunk(2, 4, b"data"));
        assert!(matches!(
            take(&replies)[0],
            FileReply::Done {
                transfer_id: 2,
                status: FileStatus::Failed,
                ..
            }
        ));
        assert!(!dir.join("b.bin").exists());
        let _ = fs::remove_dir_all(&dir);
    }

    #[test]
    fn dropping_the_session_removes_the_partial_file() {
        let (mut files, _, dir) = files_in_temp_dir("session");
        files.handle(FileRecord::Drop {
            files: vec![dropped(1, 8, "a.bin")],
        });
        assert!(dir.join("a.bin").exists());
        drop(files);
        assert!(!dir.join("a.bin").exists());
        let _ = fs::remove_dir_all(&dir);
    }

    /// The same files in a new session: the one that is there is not sent
    /// again, and the one that arrived in part goes on where it stopped.
    #[test]
    fn a_batch_goes_on_after_a_break() {
        let (_, replies, dir) = files_in_temp_dir("resume");
        let start = |id: u32| {
            let (mut files, notices) = session(&dir, &replies);
            files.handle(FileRecord::Batch(Batch {
                id,
                key: "test-resume".into(),
                target: Target::Downloads,
            }));
            files.handle(FileRecord::Drop {
                files: vec![dropped(id, 4, "a.bin"), dropped(id + 1, 8, "b.bin")],
            });
            (files, notices)
        };
        let (mut files, notices) = start(1);
        files.handle(chunk(1, 0, b"1234"));
        files.handle(chunk(2, 0, b"567"));
        drop(files);
        assert!(notices.lock().unwrap().is_empty());
        take(&replies);

        let (mut files, notices) = start(11);
        let resumed = |transfer_id, offset| ExchangeReply::Resume {
            transfer_id,
            offset,
        };
        assert_eq!(*notices.lock().unwrap(), [resumed(11, 4), resumed(12, 3)]);
        let done = |transfer_id, name: &str| FileReply::Done {
            transfer_id,
            status: FileStatus::Ok,
            path: dir.join(name).to_string_lossy().into_owned(),
        };
        let ready = FileReply::Ready {
            transfer_id: 12,
            credit: WINDOW,
        };
        assert_eq!(take(&replies), [done(11, "a.bin"), ready]);
        files.handle(chunk(12, 3, b"89abc"));
        assert_eq!(take(&replies), [done(12, "b.bin")]);
        assert_eq!(fs::read(dir.join("b.bin")).unwrap(), b"56789abc");

        // A page that goes away keeps the file, a cancelled one does not.
        for (id, pause) in [(21, true), (31, false)] {
            let (mut files, _) = session(&dir, &replies);
            files.handle(FileRecord::Batch(Batch {
                id,
                key: format!("test-pause-{pause}"),
                target: Target::Downloads,
            }));
            files.handle(FileRecord::Drop {
                files: vec![dropped(id, 8, "c.bin")],
            });
            files.handle(chunk(id, 0, b"1"));
            files.handle(match pause {
                true => FileRecord::Pause { transfer_id: id },
                false => FileRecord::Cancel { transfer_id: id },
            });
            drop(files);
            assert_eq!(dir.join("c.bin").exists(), pause);
            let _ = fs::remove_file(dir.join("c.bin"));
        }
        let _ = fs::remove_dir_all(&dir);
    }

    #[test]
    fn a_batch_that_does_not_fit_is_refused_at_once() {
        let (_, replies, dir) = files_in_temp_dir("space");
        let (mut files, notices) = session(&dir, &replies);
        files.handle(FileRecord::Batch(Batch {
            id: 5,
            key: "test-space".into(),
            target: Target::Downloads,
        }));
        files.handle(FileRecord::Drop {
            files: vec![dropped(1, u64::MAX, "huge.bin")],
        });
        let refused = ExchangeReply::Placed {
            batch: 5,
            status: Placed::NoSpace,
        };
        assert_eq!(*notices.lock().unwrap(), [refused]);
        assert!(!dir.join("huge.bin").exists());
        let _ = fs::remove_dir_all(&dir);
    }
}
