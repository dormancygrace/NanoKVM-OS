//! What the NanoKVM takes from the clipboard beyond a short text: a long
//! text, and copied files. It asks what is there, gets an answer with an
//! offer, and opens the offer as a stream of bytes, which it paces with
//! credit. One file goes as it is, several files or a folder as one ZIP that
//! is written while it is sent.

use super::clipboard::{self, GetResult, Held};
use crate::protocol::{ExchangeReply, ExchangeRequest, STREAM_CHUNK};
use std::{
    collections::{HashMap, HashSet, VecDeque},
    error::Error,
    fs::{self, File, Metadata},
    hash::{DefaultHasher, Hash, Hasher},
    io::{self, Read, Seek, SeekFrom, Write},
    path::{Path, PathBuf},
    sync::{mpsc, Arc, Condvar, Mutex, MutexGuard},
    thread,
    time::{Duration, Instant, SystemTime, UNIX_EPOCH},
};
use zip::{write::SimpleFileOptions, CompressionMethod, ZipWriter};

/// The longest text in the answer itself; as JSON it can take six times that.
const INLINE_TEXT: usize = 8 << 10;
/// Offers that a stream can still open: the page downloads one while its user
/// copies something else.
const OFFERS_KEPT: usize = 4;
const MAX_STREAMS: usize = 4;
/// The names in an answer, for the page to show.
const NAMES_SHOWN: usize = 20;
/// How long the answer may wait for the size of folders.
const MEASURE_LIMIT: Duration = Duration::from_millis(500);

/// How long a file may take to open before the Mac is taken to ask its user.
const ACCESS_WAIT: Duration = Duration::from_millis(400);
/// A file written this recently may be written again without a new time: some
/// file systems keep it in steps of two seconds.
const SETTLED: Duration = Duration::from_secs(3);

type Reply = Arc<dyn Fn(ExchangeReply) + Send + Sync>;

enum Offer {
    Text(String),
    File(PathBuf),
    /// Several files or a folder.
    Archive(Vec<PathBuf>),
}

#[derive(Default)]
struct Offers {
    last: u32,
    kept: VecDeque<(u32, Arc<Offer>)>,
}

impl Offers {
    fn add(&mut self, offer: Offer) -> u32 {
        self.last = self.last.wrapping_add(1);
        self.kept.push_back((self.last, Arc::new(offer)));
        if self.kept.len() > OFFERS_KEPT {
            self.kept.pop_front();
        }
        self.last
    }

    fn get(&self, id: u32) -> Option<Arc<Offer>> {
        let found = self.kept.iter().find(|(kept, _)| *kept == id);
        found.map(|(_, offer)| offer.clone())
    }
}

/// One session's exchange. It ends with the session, and its streams with it.
pub struct Exchange {
    offers: Arc<Mutex<Offers>>,
    streams: HashMap<u32, Arc<Flow>>,
    reply: Reply,
}

impl Exchange {
    pub fn new(reply: impl Fn(ExchangeReply) + Send + Sync + 'static) -> Self {
        Self {
            offers: Arc::default(),
            streams: HashMap::new(),
            reply: Arc::new(reply),
        }
    }

    /// `files`: whether the KVM may take files, not only text.
    pub fn handle(&mut self, request: ExchangeRequest, files: bool) {
        match request {
            ExchangeRequest::Look { request_id } => self.look(request_id, files),
            ExchangeRequest::Open {
                stream,
                offer,
                offset,
                version,
            } => self.open(stream, offer, offset, version),
            ExchangeRequest::Credit { stream, bytes } => {
                if let Some(flow) = self.streams.get(&stream) {
                    flow.add(bytes);
                }
            }
            ExchangeRequest::Stop { stream } => {
                if let Some(flow) = self.streams.remove(&stream) {
                    flow.stop();
                }
            }
        }
    }

    /// Ends the streams, when the KVM may no longer read the clipboard.
    pub fn stop(&mut self) {
        for (_, flow) in self.streams.drain() {
            flow.stop();
        }
        lock(&self.offers).kept.clear();
    }

    /// The clipboard's owner can take its time, so a thread asks it.
    fn look(&self, request_id: u32, files: bool) {
        let (offers, reply) = (self.offers.clone(), self.reply.clone());
        thread::spawn(move || {
            let answer = match clipboard::look() {
                Held::Files(_) if !files => serde_json::json!({ "status": 1 }),
                Held::Files(files) => describe_files(files, &offers),
                Held::Text(text) => describe_text(text, &offers),
            };
            reply(ExchangeReply::Content {
                request_id,
                json: answer.to_string(),
            });
        });
    }

    fn open(&mut self, stream: u32, offer: u32, offset: u64, version: u64) {
        self.streams.retain(|_, flow| !flow.over());
        let offer = lock(&self.offers).get(offer);
        let (Some(offer), true) = (offer, self.streams.len() < MAX_STREAMS) else {
            return (self.reply)(ExchangeReply::End { stream, ok: false });
        };
        let flow = Arc::new(Flow::default());
        self.streams.insert(stream, flow.clone());
        let reply = self.reply.clone();
        thread::spawn(move || {
            let mut out = Outlet {
                stream,
                flow: flow.clone(),
                reply: reply.clone(),
                chunk: Vec::with_capacity(STREAM_CHUNK),
            };
            let sent = send(&offer, (offset, version), &mut out).and_then(|()| Ok(out.flush()?));
            if let Err(error) = &sent {
                if !flow.over() {
                    eprintln!("nanokvm-agent: could not send the copied files: {error}");
                }
            }
            flow.stop();
            reply(ExchangeReply::End {
                stream,
                ok: sent.is_ok(),
            });
        });
    }
}

impl Drop for Exchange {
    fn drop(&mut self) {
        self.stop();
    }
}

fn lock<T>(mutex: &Mutex<T>) -> MutexGuard<'_, T> {
    mutex
        .lock()
        .unwrap_or_else(|poisoned| poisoned.into_inner())
}

fn describe_text(result: GetResult, offers: &Mutex<Offers>) -> serde_json::Value {
    let mut answer = serde_json::json!({
        "status": result.status as u8,
        "kind": "text",
        "size": result.text.len(),
        "truncated": result.truncated,
    });
    if result.text.len() <= INLINE_TEXT {
        answer["text"] = result.text.into();
    } else {
        answer["offer"] = lock(offers).add(Offer::Text(result.text)).into();
    }
    answer
}

/// `size` is the length of the stream, and is known for one file only;
/// `total` is that of the files, unless counting them takes too long;
/// `access` says what keeps the agent from reading them.
fn describe_files(files: Vec<PathBuf>, offers: &Mutex<Offers>) -> serde_json::Value {
    let single = single_file(&files);
    let access = if cfg!(target_os = "macos") {
        access(&files)
    } else {
        Access::Open
    };
    let deadline = Instant::now() + MEASURE_LIMIT;
    let total = single.or_else(|| {
        // A look into a folder would wait for the user's answer too.
        (access == Access::Open).then_some(())?;
        files
            .iter()
            .try_fold(0, |sum, file| Some(sum + measure(file, deadline)?))
    });
    let names: Vec<String> = files.iter().take(NAMES_SHOWN).map(|f| name_of(f)).collect();
    let name = match (single, files.as_slice()) {
        (Some(_), [file]) => name_of(file),
        (_, [folder]) => name_of(folder) + ".zip",
        _ => "files.zip".into(),
    };
    serde_json::json!({
        "status": 0,
        "kind": "files",
        "name": name,
        "size": single,
        "total": total,
        "count": files.len(),
        "names": names,
        "access": match access {
            Access::Open => "",
            Access::Asked => "asked",
            Access::Refused => "refused",
        },
        "offer": lock(offers).add(match files.as_slice() {
            [file] if single.is_some() => Offer::File(file.clone()),
            _ => Offer::Archive(files),
        }),
    })
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
enum Access {
    Open,
    /// macOS asks the user whether this program may open files of that folder.
    Asked,
    Refused,
}

/// Opens the files, so that macOS asks when they are copied and not when they
/// are read. The call returns only with the user's answer.
fn access(files: &[PathBuf]) -> Access {
    let (answer, answered) = mpsc::channel();
    let files = files[..files.len().min(NAMES_SHOWN)].to_vec();
    thread::spawn(move || {
        let refused = files.iter().any(|file| {
            let opened = fs::metadata(file).and_then(|metadata| {
                if metadata.is_dir() {
                    fs::read_dir(file).map(drop)
                } else if metadata.is_file() {
                    File::open(file).map(drop)
                } else {
                    // The archive skips special files. Opening a FIFO could wait forever.
                    Ok(())
                }
            });
            opened.is_err_and(|error| error.kind() == io::ErrorKind::PermissionDenied)
        });
        let _ = answer.send(refused);
    });
    access_answer(answered, ACCESS_WAIT)
}

fn access_answer(answered: mpsc::Receiver<bool>, wait: Duration) -> Access {
    match answered.recv_timeout(wait) {
        Ok(false) => Access::Open,
        Ok(true) => Access::Refused,
        Err(_) => Access::Asked,
    }
}

/// The size of the one plain file that was copied.
fn single_file(files: &[PathBuf]) -> Option<u64> {
    let [file] = files else { return None };
    let metadata = fs::metadata(file).ok()?;
    metadata.is_file().then_some(metadata.len())
}

/// Differs when the file was changed or replaced. 0: it may still change
/// unnoticed.
fn version(file: &File, metadata: &Metadata, now: SystemTime) -> u64 {
    let Ok(modified) = metadata.modified() else {
        return 0;
    };
    if !now.duration_since(modified).is_ok_and(|age| age > SETTLED) {
        return 0;
    }
    let Some(identity) = identity(file, metadata) else {
        return 0;
    };
    let mut hasher = DefaultHasher::new();
    (metadata.len(), modified, metadata.created().ok()).hash(&mut hasher);
    identity.hash(&mut hasher);
    hasher.finish().max(1)
}

/// The disk, the file on it, and when anything about the file changed.
#[cfg(unix)]
fn identity(_file: &File, metadata: &Metadata) -> Option<(u64, u64, (i64, i64))> {
    use std::os::unix::fs::MetadataExt;
    let changed = (metadata.ctime(), metadata.ctime_nsec());
    Some((metadata.dev(), metadata.ino(), changed))
}

/// The same on Windows, where the time of creation is not enough: a file that
/// takes the name of another one within 15 seconds gets that one's time.
#[cfg(windows)]
fn identity(file: &File, _metadata: &Metadata) -> Option<(u32, [u32; 2], i64)> {
    use std::{mem, os::windows::io::AsRawHandle};
    use winapi::um::{
        fileapi::{GetFileInformationByHandle, BY_HANDLE_FILE_INFORMATION, FILE_BASIC_INFO},
        minwinbase::FileBasicInfo,
        winbase::GetFileInformationByHandleEx,
    };
    let handle = file.as_raw_handle().cast();
    // SAFETY: the handle is open while `file` is borrowed, both structures are
    // plain integers, and each call gets the size of the one it fills.
    unsafe {
        let mut place: BY_HANDLE_FILE_INFORMATION = mem::zeroed();
        let mut times: FILE_BASIC_INFO = mem::zeroed();
        let size = mem::size_of::<FILE_BASIC_INFO>() as u32;
        let filled = GetFileInformationByHandle(handle, &mut place) != 0
            && GetFileInformationByHandleEx(handle, FileBasicInfo, (&raw mut times).cast(), size)
                != 0;
        filled.then(|| {
            (
                place.dwVolumeSerialNumber,
                [place.nFileIndexHigh, place.nFileIndexLow],
                *times.ChangeTime.QuadPart(),
            )
        })
    }
}

fn name_of(file: &Path) -> String {
    file.file_name()
        .map_or_else(|| "disk".into(), |name| name.to_string_lossy().into_owned())
}

fn measure(path: &Path, deadline: Instant) -> Option<u64> {
    if Instant::now() > deadline {
        return None;
    }
    let metadata = fs::metadata(path).ok()?;
    if !metadata.is_dir() {
        return Some(metadata.len());
    }
    fs::read_dir(path).ok()?.try_fold(0, |sum, entry| {
        let entry = entry.ok()?;
        if entry.file_type().ok()?.is_symlink() {
            return Some(sum);
        }
        Some(sum + measure(&entry.path(), deadline)?)
    })
}

/// `from`: the first byte, and the version of what the browser has before it.
fn send(offer: &Offer, from: (u64, u64), out: &mut Outlet) -> Result<(), Box<dyn Error>> {
    match offer {
        Offer::Text(text) => {
            let offset = out.start(from, text.len() as u64, 1);
            out.write_all(&text.as_bytes()[usize::try_from(offset)?..])?;
        }
        Offer::File(path) => {
            let mut file = File::open(path)?;
            let metadata = file.metadata()?;
            if !metadata.is_file() {
                return Err("it is not a file any more".into());
            }
            let offset = out.start(
                from,
                metadata.len(),
                version(&file, &metadata, SystemTime::now()),
            );
            file.seek(SeekFrom::Start(offset))?;
            // What is added to the file meanwhile is not part of this version.
            let rest = metadata.len() - offset;
            if io::copy(&mut file.take(rest), out)? != rest {
                return Err("the file became shorter".into());
            }
        }
        Offer::Archive(files) => {
            let mut archive = ZipWriter::new_stream(&mut *out);
            // Keep generated folders clear of all the real top-level names,
            // including files that come later in the list.
            let reserved: HashSet<_> = files.iter().map(|file| name_of(file)).collect();
            let mut seen = HashSet::new();
            let mut folder = 0;
            for (index, file) in files.iter().enumerate() {
                let mut name = name_of(file);
                if !seen.insert(name.clone()) {
                    folder = (folder + 1).max(index + 1);
                    while reserved.contains(&folder.to_string()) {
                        folder += 1;
                    }
                    name = format!("{folder}/{name}");
                }
                add(&mut archive, file, &name)?;
            }
            archive.finish()?;
        }
    }
    Ok(())
}

/// Adds a file, or a folder with what is in it. A link inside a folder is
/// left out: it can lead anywhere, and back to the folder.
fn add<W: Write + Seek>(
    archive: &mut ZipWriter<W>,
    path: &Path,
    name: &str,
) -> Result<(), Box<dyn Error>> {
    let metadata = fs::metadata(path)?;
    let options = SimpleFileOptions::default()
        .compression_method(CompressionMethod::Stored)
        .last_modified_time(modified(&metadata).unwrap_or_default());
    if metadata.is_file() {
        // The size can grow meanwhile, so every file gets the long fields.
        archive.start_file(name, options.large_file(true))?;
        io::copy(&mut File::open(path)?, archive)?;
        return Ok(());
    }
    if !metadata.is_dir() {
        return Ok(());
    }
    archive.add_directory(name, options)?;
    let mut entries = fs::read_dir(path)?.collect::<Result<Vec<_>, _>>()?;
    entries.sort_by_key(|entry| entry.file_name());
    for entry in entries {
        if !entry.file_type()?.is_symlink() {
            let inner = format!("{name}/{}", entry.file_name().to_string_lossy());
            add(archive, &entry.path(), &inner)?;
        }
    }
    Ok(())
}

/// The time of the file as a ZIP has it, in UTC.
fn modified(metadata: &fs::Metadata) -> Option<zip::DateTime> {
    let since = metadata.modified().ok()?.duration_since(UNIX_EPOCH).ok()?;
    let (days, second) = (since.as_secs() / 86_400, since.as_secs() % 86_400);
    let (year, month, day) = date_of(days);
    zip::DateTime::from_date_and_time(
        u16::try_from(year).ok()?,
        month as u8,
        day as u8,
        (second / 3600) as u8,
        (second / 60 % 60) as u8,
        (second % 60) as u8,
    )
    .ok()
}

/// The date that many days after 1970-01-01, by the method of Howard
/// Hinnant's `civil_from_days`: the year starts in March.
fn date_of(days: u64) -> (u64, u64, u64) {
    let days = days + 719_468;
    let (era, day_of_era) = (days / 146_097, days % 146_097);
    let year = (day_of_era - day_of_era / 1460 + day_of_era / 36_524 - day_of_era / 146_096) / 365;
    let day_of_year = day_of_era - (365 * year + year / 4 - year / 100);
    let shifted = (5 * day_of_year + 2) / 153;
    let day = day_of_year - (153 * shifted + 2) / 5 + 1;
    let month = if shifted < 10 {
        shifted + 3
    } else {
        shifted - 9
    };
    (era * 400 + year + u64::from(month <= 2), month, day)
}

/// How much the KVM takes of a stream.
#[derive(Default)]
struct Flow {
    state: Mutex<(u64, bool)>,
    changed: Condvar,
}

impl Flow {
    fn add(&self, bytes: u32) {
        lock(&self.state).0 += u64::from(bytes);
        self.changed.notify_all();
    }

    fn stop(&self) {
        lock(&self.state).1 = true;
        self.changed.notify_all();
    }

    fn over(&self) -> bool {
        lock(&self.state).1
    }

    /// Waits until the KVM takes this many bytes more.
    fn take(&self, bytes: usize) -> io::Result<()> {
        let mut state = lock(&self.state);
        while state.0 < bytes as u64 && !state.1 {
            state = self
                .changed
                .wait(state)
                .unwrap_or_else(|poisoned| poisoned.into_inner());
        }
        if state.1 {
            return Err(io::Error::other("the KVM stopped"));
        }
        state.0 -= bytes as u64;
        Ok(())
    }
}

/// Sends what is written to it as messages of the stream.
struct Outlet {
    stream: u32,
    flow: Arc<Flow>,
    reply: Reply,
    chunk: Vec<u8>,
}

impl Outlet {
    /// Says what comes, and returns the byte it starts at.
    fn start(&self, (offset, known): (u64, u64), size: u64, version: u64) -> u64 {
        let offset = if known == version && version != 0 && offset < size {
            offset
        } else {
            0
        };
        (self.reply)(ExchangeReply::Start {
            stream: self.stream,
            offset,
            size,
            version,
        });
        offset
    }
}

impl Write for Outlet {
    fn write(&mut self, data: &[u8]) -> io::Result<usize> {
        let fits = data.len().min(STREAM_CHUNK - self.chunk.len());
        self.chunk.extend_from_slice(&data[..fits]);
        if self.chunk.len() == STREAM_CHUNK {
            self.flush()?;
        }
        Ok(fits)
    }

    fn flush(&mut self) -> io::Result<()> {
        if self.chunk.is_empty() {
            return Ok(());
        }
        self.flow.take(self.chunk.len())?;
        let data = std::mem::replace(&mut self.chunk, Vec::with_capacity(STREAM_CHUNK));
        (self.reply)(ExchangeReply::Data {
            stream: self.stream,
            data,
        });
        Ok(())
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::io::Read;

    fn exchange() -> (Exchange, mpsc::Receiver<ExchangeReply>) {
        let (replies, received) = mpsc::channel();
        let exchange = Exchange::new(move |reply| {
            let _ = replies.send(reply);
        });
        (exchange, received)
    }

    fn folder(name: &str) -> PathBuf {
        let folder = std::env::temp_dir().join(format!("exchange-{name}-{}", std::process::id()));
        let _ = fs::remove_dir_all(&folder);
        fs::create_dir_all(&folder).unwrap();
        folder
    }

    fn write_long_ago(file: &Path, content: &[u8]) {
        fs::write(file, content).unwrap();
        let time = UNIX_EPOCH + Duration::from_secs(1_800_000_000 / 2);
        let file = File::options().write(true).open(file).unwrap();
        file.set_modified(time).unwrap();
    }

    /// The stream of an offer, taken a window at a time: its first byte, its
    /// version and the data.
    fn download(
        exchange: &mut Exchange,
        received: &mpsc::Receiver<ExchangeReply>,
        offer: u32,
        from: (u64, u64),
    ) -> (u64, u64, Vec<u8>) {
        const WINDOW: u32 = 128 << 10;
        exchange.open(1, offer, from.0, from.1);
        exchange.handle(
            ExchangeRequest::Credit {
                stream: 1,
                bytes: WINDOW,
            },
            true,
        );
        let (mut start, mut all) = ((0, 0, None), Vec::new());
        loop {
            match received.recv_timeout(Duration::from_secs(5)).unwrap() {
                ExchangeReply::Start {
                    stream: 1,
                    offset,
                    size,
                    version,
                } => start = (offset, version, Some(size)),
                ExchangeReply::Data { stream: 1, data } => {
                    assert!(data.len() <= STREAM_CHUNK);
                    let bytes = data.len() as u32;
                    all.extend(data);
                    exchange.handle(ExchangeRequest::Credit { stream: 1, bytes }, true);
                }
                ExchangeReply::End { stream: 1, ok } => {
                    assert!(ok);
                    let (offset, version, size) = start;
                    assert!(size.is_none_or(|size| size == offset + all.len() as u64));
                    return (offset, version, all);
                }
                other => panic!("{other:?}"),
            }
        }
    }

    #[test]
    fn one_file_goes_as_it_is_and_from_any_byte() {
        let folder = folder("single");
        let file = folder.join("отчёт.bin");
        let content: Vec<u8> = (0..1_000_000_u32).map(|i| (i % 251) as u8).collect();
        write_long_ago(&file, &content);
        let (mut exchange, received) = exchange();
        let answer = describe_files(vec![file], &exchange.offers);
        assert_eq!(answer["name"], "отчёт.bin");
        assert_eq!(
            (&answer["size"], &answer["total"]),
            (&1_000_000.into(), &1_000_000.into())
        );
        let offer = answer["offer"].as_u64().unwrap() as u32;
        let (start, version, all) = download(&mut exchange, &received, offer, (0, 0));
        assert!(start == 0 && version != 0 && all == content);
        let rest = download(&mut exchange, &received, offer, (900_000, version));
        assert!(rest == (900_000, version, content[900_000..].to_vec()));
        exchange.open(2, offer + 1, 0, 0);
        assert_eq!(
            received.recv().unwrap(),
            ExchangeReply::End {
                stream: 2,
                ok: false
            }
        );
        fs::remove_dir_all(folder).unwrap();
    }

    #[test]
    fn file_access_answers() {
        for (refused, expected) in [
            (Some(false), Access::Open),
            (Some(true), Access::Refused),
            (None, Access::Asked),
        ] {
            let (tx, rx) = mpsc::channel();
            if let Some(value) = refused {
                tx.send(value).unwrap();
            }
            assert_eq!(access_answer(rx, Duration::ZERO), expected);
        }
    }

    #[test]
    fn a_changed_file_starts_over() {
        let folder = folder("changed");
        let file = folder.join("a.txt");
        write_long_ago(&file, b"AAAA");
        let (mut exchange, received) = exchange();
        let answer = describe_files(vec![file.clone()], &exchange.offers);
        let offer = answer["offer"].as_u64().unwrap() as u32;
        let mut read = |from| download(&mut exchange, &received, offer, from);
        let (_, first, _) = read((0, 0));
        // The same size and time, and still another file.
        write_long_ago(&folder.join("b.txt"), b"BBBB");
        fs::rename(folder.join("b.txt"), &file).unwrap();
        let (start, second, all) = read((2, first));
        assert_eq!((start, all.as_slice()), (0, b"BBBB".as_slice()));
        assert!(second != 0 && second != first);
        let opened = File::open(&file).unwrap();
        let metadata = opened.metadata().unwrap();
        let cutoff = metadata.modified().unwrap() + SETTLED;
        assert_eq!(version(&opened, &metadata, cutoff), 0);
        assert_eq!(
            version(&opened, &metadata, cutoff + Duration::from_millis(1)),
            second
        );
        drop(opened);
        // An unsettled modification time precludes resumption. Use a future
        // time so a slow run cannot age the file out of the three-second window.
        fs::write(&file, b"CCCCCC").unwrap();
        File::options()
            .write(true)
            .open(&file)
            .unwrap()
            .set_modified(SystemTime::now() + Duration::from_secs(86_400))
            .unwrap();
        assert_eq!(read((2, second)), (0, 0, b"CCCCCC".to_vec()));
        assert_eq!(read((2, 0)), (0, 0, b"CCCCCC".to_vec()));
        fs::remove_dir_all(folder).unwrap();
    }

    #[test]
    fn a_folder_goes_as_an_archive() {
        let folder = folder("archive");
        let inner = folder.join("Проект");
        fs::create_dir_all(inner.join("empty")).unwrap();
        fs::write(inner.join("a.txt"), "hello").unwrap();
        fs::write(inner.join("b.bin"), vec![7; 200_000]).unwrap();
        fs::write(folder.join("a.txt"), "another").unwrap();
        let (mut exchange, received) = exchange();
        let answer = describe_files(
            vec![inner.clone(), inner.join("a.txt"), folder.join("a.txt")],
            &exchange.offers,
        );
        assert_eq!(
            (&answer["name"], &answer["count"]),
            (&"files.zip".into(), &3.into())
        );
        assert_eq!(answer["total"], 200_005 + 5 + 7);
        assert!(answer["size"].is_null());
        let archive = download(
            &mut exchange,
            &received,
            answer["offer"].as_u64().unwrap() as u32,
            (0, 0),
        )
        .2;
        let mut archive = zip::ZipArchive::new(io::Cursor::new(archive)).unwrap();
        let mut names: Vec<_> = archive
            .file_names()
            .map(|name| name.unwrap().into_owned())
            .collect();
        names.sort();
        assert_eq!(
            names,
            [
                "3/a.txt",
                "a.txt",
                "Проект/",
                "Проект/a.txt",
                "Проект/b.bin",
                "Проект/empty/"
            ]
        );
        let mut text = String::new();
        archive
            .by_name("3/a.txt")
            .unwrap()
            .read_to_string(&mut text)
            .unwrap();
        assert_eq!(text, "another");
        assert_eq!(archive.by_name("Проект/b.bin").unwrap().size(), 200_000);
        let one = describe_files(vec![inner], &exchange.offers);
        assert_eq!(one["name"], "Проект.zip");
        fs::remove_dir_all(folder).unwrap();
    }

    #[test]
    fn a_stream_waits_for_credit_and_ends_with_the_session() {
        let (mut exchange, received) = exchange();
        let text = GetResult {
            status: crate::protocol::ClipboardStatus::Ok,
            truncated: false,
            text: "я".repeat(100_000),
        };
        let answer = describe_text(text, &exchange.offers);
        assert!(answer["text"].is_null());
        exchange.open(1, answer["offer"].as_u64().unwrap() as u32, 0, 0);
        assert!(matches!(
            received.recv().unwrap(),
            ExchangeReply::Start { size: 200_000, .. }
        ));
        // No credit was issued. The next reply must be End, never Data.
        drop(exchange);
        assert_eq!(
            received.recv().unwrap(),
            ExchangeReply::End {
                stream: 1,
                ok: false
            }
        );
    }

    #[test]
    fn dates_follow_the_calendar() {
        for (days, date) in [
            (0, (1970, 1, 1)),
            (59, (1970, 3, 1)),
            (11_016, (2000, 2, 29)),
            (20_811, (2026, 12, 24)),
        ] {
            assert_eq!(date_of(days), date);
        }
    }
}
