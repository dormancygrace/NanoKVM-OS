//! What a break of the connection or a second paste finds again: the files
//! of each batch that the KVM names with a key. A file that arrived in part
//! waits here for the rest, and the files for the clipboard are in a folder
//! of the agent's cache until something else has been in the clipboard for a
//! while. All of it goes when the agent ends.

use crate::protocol::Target;
use std::{
    collections::BTreeMap,
    fs,
    path::{Path, PathBuf},
    sync::{Mutex, MutexGuard, Once},
    thread,
    time::{Duration, Instant},
};

/// How long a batch without a connection waits for the rest. The KVM's page
/// tries for as long.
const PARTIAL_KEPT: Duration = Duration::from_secs(10 * 60);
/// Files that left the clipboard: a file manager may still copy them.
const REPLACED_KEPT: Duration = Duration::from_secs(60 * 60);
const PASTED_KEPT: Duration = Duration::from_secs(24 * 60 * 60);
const CHECK_INTERVAL: Duration = Duration::from_secs(60);

/// A file of a batch, and how much of it has arrived.
#[derive(Clone, Debug)]
pub struct Slot {
    pub path: PathBuf,
    pub size: u64,
    pub received: u64,
}

impl Slot {
    fn whole(&self) -> bool {
        self.received == self.size
    }
}

struct Entry {
    target: Target,
    slots: BTreeMap<usize, Slot>,
    /// A session receives it now.
    active: bool,
    placed: bool,
    touched: Instant,
}

#[derive(Default)]
struct Store(BTreeMap<String, Entry>);

static STORE: Mutex<Store> = Mutex::new(Store(BTreeMap::new()));

fn store() -> MutexGuard<'static, Store> {
    STORE
        .lock()
        .unwrap_or_else(std::sync::PoisonError::into_inner)
}

/// The folder of the files for the clipboard.
fn root() -> Option<PathBuf> {
    Some(dirs::cache_dir()?.join("nanokvm-agent").join("pasted"))
}

/// The folder for one batch.
pub fn folder(key: &str) -> Option<PathBuf> {
    let folder = root()?.join(key);
    fs::create_dir_all(&folder).ok()?;
    Some(folder)
}

/// Starts to receive a batch, or goes on with it.
pub fn begin(key: &str, target: Target) {
    static CLEANER: Once = Once::new();
    CLEANER.call_once(|| {
        thread::spawn(|| loop {
            thread::sleep(CHECK_INTERVAL);
            store().purge(Instant::now());
        });
    });
    let mut store = store();
    let entry = store.0.entry(key.to_owned()).or_insert_with(|| Entry {
        target,
        slots: BTreeMap::new(),
        active: true,
        placed: false,
        touched: Instant::now(),
    });
    entry.active = true;
    entry.touched = Instant::now();
}

/// The file as an earlier connection left it, if it is still there.
pub fn find(key: &str, index: usize, size: u64) -> Option<Slot> {
    let slot = store().0.get(key)?.slots.get(&index)?.clone();
    let length = fs::metadata(&slot.path).ok()?.len();
    let there = if slot.whole() {
        length == size
    } else {
        length >= slot.received
    };
    (slot.size == size && there).then_some(slot)
}

pub fn keep(key: &str, index: usize, slot: Slot) {
    if let Some(entry) = store().0.get_mut(key) {
        entry.slots.insert(index, slot);
        entry.touched = Instant::now();
    }
}

pub fn forget(key: &str, index: usize) {
    if let Some(entry) = store().0.get_mut(key) {
        entry.slots.remove(&index);
    }
}

/// The session ended: what is not whole waits for the next one.
pub fn pause(key: &str) {
    if let Some(entry) = store().0.get_mut(key) {
        entry.active = false;
        entry.touched = Instant::now();
    }
}

/// The files of a batch once all of `count` have arrived.
pub fn complete(key: &str, count: usize) -> Option<Vec<PathBuf>> {
    let mut store = store();
    let entry = store.0.get_mut(key)?;
    if entry.slots.len() != count || !entry.slots.values().all(Slot::whole) {
        return None;
    }
    entry.active = false;
    entry.placed = entry.target == Target::Files;
    entry.touched = Instant::now();
    Some(entry.slots.values().map(|slot| slot.path.clone()).collect())
}

/// Deletes everything that is not the user's: at the start, what an agent
/// that was killed left, and at the end.
pub fn discard() {
    for (_, entry) in std::mem::take(&mut store().0) {
        entry.delete_partial();
    }
    if let Some(root) = root() {
        let _ = fs::remove_dir_all(&root);
        // Its parent too, when nothing else is in it.
        let _ = root.parent().map(fs::remove_dir);
    }
}

impl Entry {
    fn delete_partial(&self) {
        for slot in self.slots.values().filter(|slot| !slot.whole()) {
            let _ = fs::remove_file(&slot.path);
        }
    }
}

impl Store {
    fn purge(&mut self, now: Instant) {
        let newest = self
            .0
            .values()
            .filter(|entry| entry.placed)
            .map(|entry| entry.touched)
            .max();
        self.0.retain(|key, entry| {
            let age = now.saturating_duration_since(entry.touched);
            let limit = match (entry.placed, newest) {
                (true, Some(newest)) if entry.touched < newest => REPLACED_KEPT,
                (true, _) => PASTED_KEPT,
                (false, _) => PARTIAL_KEPT,
            };
            if entry.active || age < limit {
                return true;
            }
            entry.delete_partial();
            if entry.target == Target::Files {
                remove_batch(key);
            }
            false
        });
    }
}

fn remove_batch(key: &str) {
    if let Some(root) = root() {
        let _ = fs::remove_dir_all(root.join(key));
    }
}

/// The free bytes that this user may fill on the disk of `folder`.
#[cfg(unix)]
pub fn free_space(folder: &Path) -> Option<u64> {
    use std::os::unix::ffi::OsStrExt;
    let path = std::ffi::CString::new(folder.as_os_str().as_bytes()).ok()?;
    let mut stats: libc::statvfs = unsafe { std::mem::zeroed() };
    if unsafe { libc::statvfs(path.as_ptr(), &mut stats) } != 0 {
        return None;
    }
    // The fields have other widths on macOS.
    #[allow(clippy::unnecessary_cast, clippy::useless_conversion)]
    Some(u64::from(stats.f_bavail) * u64::from(stats.f_frsize))
}

#[cfg(windows)]
pub fn free_space(folder: &Path) -> Option<u64> {
    use std::os::windows::ffi::OsStrExt;
    let path: Vec<u16> = folder.as_os_str().encode_wide().chain([0]).collect();
    let mut free = 0_u64;
    let done = unsafe {
        winapi::um::fileapi::GetDiskFreeSpaceExW(
            path.as_ptr(),
            (&mut free as *mut u64).cast(),
            std::ptr::null_mut(),
            std::ptr::null_mut(),
        )
    };
    (done != 0).then_some(free)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn entry(placed: bool, active: bool, touched: Instant) -> Entry {
        Entry {
            target: if placed {
                Target::Files
            } else {
                Target::Downloads
            },
            slots: BTreeMap::new(),
            active,
            placed,
            touched,
        }
    }

    #[test]
    fn batches_go_when_nobody_can_want_them_any_more() {
        let start = Instant::now();
        let mut store = Store::default();
        for (key, placed, active) in [
            ("broken", false, false),
            ("receiving", false, true),
            ("replaced", true, false),
        ] {
            store.0.insert(key.into(), entry(placed, active, start));
        }
        let later = start + Duration::from_secs(1);
        store
            .0
            .insert("in the clipboard".into(), entry(true, false, later));
        let mut left = |minutes: u64| {
            store.purge(start + Duration::from_secs(minutes * 60 + 2));
            store.0.keys().cloned().collect::<Vec<_>>().join(", ")
        };
        assert_eq!(left(9), "broken, in the clipboard, receiving, replaced");
        assert_eq!(left(10), "in the clipboard, receiving, replaced");
        assert_eq!(left(60), "in the clipboard, receiving");
        assert_eq!(left(24 * 60), "receiving");
    }

    #[test]
    fn a_disk_has_free_space() {
        assert!(free_space(&std::env::temp_dir()).is_some_and(|bytes| bytes > 0));
        assert_eq!(free_space(Path::new("/no such folder")), None);
    }
}
