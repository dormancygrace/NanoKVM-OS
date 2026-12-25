//! One USB session with the KVM. The session opens with a reset and a hello,
//! registers its services with the policy the KVM sends, and serves them
//! until one side ends.
//!
//! Two threads own the link: the worker writes the OUT endpoint
//! (`worker`), and the control reader drains the IN endpoint (`control`).
//! The thread that runs the session serves the records.

pub mod control;
pub mod worker;

use crate::approval::{Approval, PinStore};
use crate::protocol;
use crate::services::file_transfer;
use control::{ControlLink, ControlReader};
use std::{error::Error, sync::atomic::AtomicBool, time::Duration};
use worker::Worker;

/// How long the session waits for a record before it checks itself again; a
/// record ends the wait at once.
pub const CONTROL_POLL: Duration = Duration::from_millis(50);

/// Both USB threads. Teardown completes before `run` returns, so the next
/// session cannot claim the interface while this one still holds it.
struct Session<'a> {
    worker: Worker,
    link: ControlLink<'a>,
}

impl<'a> Session<'a> {
    fn open(shutdown: &'a AtomicBool) -> Result<Self, Box<dyn Error>> {
        let store = PinStore::for_user()?;
        let negotiated = protocol::find_and_negotiate(&store.load()?)?;
        eprintln!("nanokvm-agent: connected to {}", negotiated.device);
        let approval = Approval::of(store, negotiated.kvm);
        let worker = Worker::spawn(negotiated.tx);
        let settings = negotiated.settings;
        let (replier, notifier) = (worker.replier(), worker.replier());
        let files = file_transfer::Files::new(
            settings.files_enabled,
            move |reply| replier.reply(protocol::ServiceReply::File(reply)),
            move |notice| notifier.reply(protocol::ServiceReply::Exchange(notice)),
        );
        let reader = ControlReader::spawn(negotiated.rx, files);
        let mut link = ControlLink::new(reader, &settings, shutdown, approval);
        link.register_services(&worker);
        Ok(Self { worker, link })
    }
}

impl Drop for Session<'_> {
    fn drop(&mut self) {
        self.worker.cancel_and_join();
        self.link.stop_reader();
    }
}

/// Runs one session until the KVM or the user ends it. Ok means a clean
/// stop, Err a wire failure. A session that ends because the user removed
/// its KVM from the approved list closes cleanly too, and the next handshake
/// refuses the KVM. Its services end before the close: the close waits for
/// the KVM to read it, and a KVM that does not read must have no access
/// meanwhile.
pub fn run(shutdown: &AtomicBool) -> Result<(), Box<dyn Error>> {
    let mut session = Session::open(shutdown)?;
    let Session { worker, link } = &mut session;
    match link.serve(worker) {
        Err(error) if !error.is::<protocol::NotApproved>() => return Err(error),
        _ => {}
    }
    if link.approval_withdrawn() {
        link.end_services();
        worker.stop_now();
    } else {
        worker.stop();
    }
    Ok(())
}
