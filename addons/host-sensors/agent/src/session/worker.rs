//! The OUT endpoint side of a session. One thread owns the endpoint: it
//! writes registrations, service replies and liveness pings, and closes the
//! session at the end. The rest of the process reaches the wire through
//! `Worker`.

use crate::protocol::{codec, CloseReason, Registration, ServiceReply, TerminalReply, Transmit};
use std::{
    error::Error,
    sync::{
        atomic::{AtomicBool, AtomicUsize, Ordering},
        mpsc, Arc, Mutex,
    },
    thread,
    time::{Duration, Instant},
};

/// A killed sender produces no USB event on the KVM. The ping keeps messages
/// flowing, so the KVM can treat a long silence as a dead sender.
const PING_INTERVAL: Duration = Duration::from_secs(2);
/// How long the writer waits for a command before it looks at the session
/// again.
const COMMAND_POLL: Duration = Duration::from_millis(50);
/// Shell output taken from the shells per control pass, or queued for the
/// worker but not yet written. Past this the control thread stops draining
/// the shells, which then block on their own writes, so a fast printer
/// cannot outrun USB or starve the control records.
const TERMINAL_OUTPUT_IN_FLIGHT: usize = 256 << 10;

enum Command {
    Register(Registration),
    Reply(ServiceReply),
    /// Sends session.close, then exits. Dropping the command sender instead
    /// exits without a close, and the KVM treats the session as failed.
    Close,
}

/// The OUT endpoint with what every write shares: the first wire failure
/// ends the session, and the time of the last write paces the pings.
struct Wire {
    tx: Box<dyn Transmit>,
    commands: mpsc::Receiver<Command>,
    failure: Arc<Mutex<Option<String>>>,
    last_write: Instant,
    queued_output: Arc<AtomicUsize>,
    /// The owner closes the session at once: nothing more goes out but
    /// session.close.
    closing: Arc<AtomicBool>,
}

impl Wire {
    fn failed(&self) -> bool {
        self.failure.lock().expect("failure lock").is_some()
    }

    /// Writes one message. The first failure ends the session; after it
    /// nothing more goes out.
    fn send(&mut self, message: std::io::Result<codec::Message>) {
        if self.failed() {
            return;
        }
        let written = message
            .map_err(Into::into)
            .and_then(|message| self.tx.send(&message));
        match written {
            Ok(()) => self.last_write = Instant::now(),
            Err(error) => {
                eprintln!("nanokvm-agent: USB writer failed: {error}");
                *self.failure.lock().expect("failure lock") = Some(error.to_string());
            }
        }
    }

    /// Serves commands until the close, or until the owner dropped its
    /// handle or cancelled the session.
    fn run(&mut self) {
        while !self.tx.is_cancelled() {
            if self.closing.load(Ordering::Acquire) {
                return self.close();
            }
            match self.commands.recv_timeout(COMMAND_POLL) {
                Ok(Command::Close) => return self.close(),
                Ok(Command::Register(registration)) => {
                    self.send(codec::registration(&registration))
                }
                Ok(Command::Reply(reply)) => self.write_reply(&reply),
                Err(mpsc::RecvTimeoutError::Timeout) => {}
                Err(mpsc::RecvTimeoutError::Disconnected) => return,
            }
            if self.last_write.elapsed() >= PING_INTERVAL {
                self.send(Ok(codec::ping()));
            }
        }
    }

    fn close(&mut self) {
        if let Err(error) = self.tx.send(&codec::close(CloseReason::Shutdown)) {
            eprintln!("nanokvm-agent: could not close the session cleanly: {error}");
        }
    }

    /// The in-flight accounting settles also after a wire failure, so the
    /// shells drain.
    fn write_reply(&mut self, reply: &ServiceReply) {
        self.send(codec::service_reply(reply));
        self.queued_output
            .fetch_sub(terminal_output_len(reply), Ordering::Relaxed);
    }
}

/// Shell output bytes a reply carries, for the in-flight accounting.
fn terminal_output_len(reply: &ServiceReply) -> usize {
    match reply {
        ServiceReply::Terminal(TerminalReply::Output { data, .. }) => data.len(),
        _ => 0,
    }
}

/// Answers a service message on the worker's wire, from any thread.
#[derive(Clone)]
pub struct ServiceReplier {
    commands: mpsc::Sender<Command>,
    queued_output: Arc<AtomicUsize>,
}

impl ServiceReplier {
    pub fn reply(&self, reply: ServiceReply) {
        self.queued_output
            .fetch_add(terminal_output_len(&reply), Ordering::Relaxed);
        let _ = self.commands.send(Command::Reply(reply));
    }
}

/// The owner's handle on the worker thread.
pub struct Worker {
    replier: ServiceReplier,
    failure: Arc<Mutex<Option<String>>>,
    cancelled: Arc<AtomicBool>,
    closing: Arc<AtomicBool>,
    handle: Option<thread::JoinHandle<()>>,
}

impl Worker {
    pub fn spawn(tx: impl Transmit + 'static) -> Self {
        let cancelled = tx.cancellation().clone();
        let (commands, command_rx) = mpsc::channel();
        let failure = Arc::new(Mutex::new(None));
        let queued_output = Arc::new(AtomicUsize::new(0));
        let closing = Arc::new(AtomicBool::new(false));
        let mut wire = Wire {
            tx: Box::new(tx),
            commands: command_rx,
            failure: failure.clone(),
            last_write: Instant::now(),
            queued_output: queued_output.clone(),
            closing: closing.clone(),
        };
        let handle = thread::Builder::new()
            .name("usb-writer".into())
            .spawn(move || wire.run())
            .expect("spawn the USB writer");
        Self {
            replier: ServiceReplier {
                commands,
                queued_output,
            },
            failure,
            cancelled,
            closing,
            handle: Some(handle),
        }
    }

    pub fn register(&self, registration: Registration) {
        let _ = self.replier.commands.send(Command::Register(registration));
    }

    pub fn reply(&self, reply: ServiceReply) {
        self.replier.reply(reply);
    }

    pub fn replier(&self) -> ServiceReplier {
        self.replier.clone()
    }

    /// How much more shell output the control thread may hand over now.
    pub fn terminal_output_budget(&self) -> usize {
        let queued = self.replier.queued_output.load(Ordering::Relaxed);
        TERMINAL_OUTPUT_IN_FLIGHT.saturating_sub(queued)
    }

    /// Fails when the wire has failed: the session is over.
    pub fn check(&self) -> Result<(), Box<dyn Error>> {
        match self.failure.lock().expect("failure lock").clone() {
            Some(failure) => Err(failure.into()),
            None => Ok(()),
        }
    }

    /// Closes the session cleanly while the reader still drains replies.
    pub fn stop(&mut self) {
        let _ = self.replier.commands.send(Command::Close);
        self.join();
    }

    /// Closes the session at once, for a KVM that must get nothing more:
    /// the writer sends session.close ahead of the replies that wait.
    pub fn stop_now(&mut self) {
        self.closing.store(true, Ordering::Release);
        self.stop();
    }

    pub fn cancel_and_join(&mut self) {
        self.cancelled.store(true, Ordering::Release);
        self.join();
    }

    fn join(&mut self) {
        if let Some(handle) = self.handle.take() {
            let _ = handle.join();
        }
    }
}

impl Drop for Worker {
    fn drop(&mut self) {
        self.cancel_and_join();
    }
}
