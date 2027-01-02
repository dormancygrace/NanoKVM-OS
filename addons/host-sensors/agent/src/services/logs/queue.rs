//! What a log's reader has for the KVM.

use super::{Batch, Entry, MAX_BATCH, MAX_ENTRIES};
use std::{
    collections::VecDeque,
    sync::{Arc, Condvar, Mutex},
    thread,
    time::Duration,
};

/// What waits for the KVM. Of more, the oldest are left out: what happened
/// last says most about a crash.
pub const MAX_WAITING: usize = 2000;
/// Entries that come together go together.
const GATHER: Duration = Duration::from_millis(200);

#[derive(Default)]
struct Waiting {
    /// Each with the place in the log after it.
    entries: VecDeque<(String, Entry)>,
    skipped: u32,
    ended: bool,
}

/// Between the thread that reads the log and the one that answers the KVM.
#[derive(Clone, Default)]
pub struct Queue(Arc<(Mutex<Waiting>, Condvar)>);

impl Queue {
    pub fn push(&self, cursor: String, entry: Entry) {
        let (waiting, added) = &*self.0;
        let mut waiting = waiting.lock().expect("the entries' lock");
        if waiting.entries.len() >= MAX_WAITING {
            waiting.entries.pop_front();
            waiting.skipped = waiting.skipped.saturating_add(1);
        }
        waiting.entries.push_back((cursor, entry));
        added.notify_one();
    }

    /// So many were left out before they came here.
    #[cfg(any(target_os = "macos", test))]
    pub fn skip(&self, count: u32) {
        let mut waiting = self.0 .0.lock().expect("the entries' lock");
        waiting.skipped = waiting.skipped.saturating_add(count);
    }

    /// No more will come.
    pub fn end(&self) {
        let (waiting, added) = &*self.0;
        waiting.lock().expect("the entries' lock").ended = true;
        added.notify_one();
    }

    pub fn ended(&self) -> bool {
        let waiting = self.0 .0.lock().expect("the entries' lock");
        waiting.ended && waiting.entries.is_empty()
    }

    /// Fills a batch, after at most this wait for the first entry. False
    /// without any.
    pub fn take(&self, batch: &mut Batch, wait: Duration) -> bool {
        let (entries, added) = &*self.0;
        let waiting = entries.lock().expect("the entries' lock");
        let (waiting, _) = added
            .wait_timeout_while(waiting, wait, |w| w.entries.is_empty() && !w.ended)
            .expect("the entries' lock");
        if waiting.entries.is_empty() {
            return false;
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
            batch.cursor = cursor;
            batch.entries.push(entry);
        }
        batch.skipped = std::mem::take(&mut waiting.skipped);
        true
    }
}
