//! The protocol between the agent (the sender) and the KVM: the records that
//! the services exchange, their wire encoding (`codec`), and the USB link that
//! carries them (`usb`). It is version 5 of the open IP-KVM OS Services
//! protocol, so another KVM that speaks it can serve this agent, and the
//! NanoKVM serves another program that does. Services of the NanoKVM's own,
//! such as the sensors and the agent's removal, are added to it: see
//! docs/COMPUTER-AGENT.md.

pub mod codec;
pub mod identity;
mod usb;

pub use codec::truncate_utf8;
pub use identity::Fingerprint;
pub use usb::{attached_interfaces, find_and_negotiate, Transmit, UsbRx};

use crate::services::logs;
use std::{fmt, time::Duration};

/// The version the sender reports in session.info: that of the package it
/// comes in, which the build passes in `NANOKVM_AGENT_VERSION`. The KVM
/// compares it with the version it carries.
pub const SENDER_VERSION: &str = match option_env!("NANOKVM_AGENT_VERSION") {
    Some(version) if !version.is_empty() => version,
    _ => env!("CARGO_PKG_VERSION"),
};

/// The protocol version this sender speaks. The sender accepts a
/// session.ready only when it carries this version.
const PROTOCOL_MAJOR: u16 = 5;
const PROTOCOL_MINOR: u16 = 0;

const SESSION_SERVICE: u16 = 0;
const CLIPBOARD_SERVICE: u16 = 2;
const TERMINAL_SERVICE: u16 = 3;
const FILE_SERVICE: u16 = 4;
/// A NanoKVM's own service, with a number far from those the protocol
/// assigns: the computer's sensors. The KVM asks for it with
/// `nanokvm_sensors` in session.config, so another KVM never sees it.
const SENSORS_SERVICE: u16 = 0x4e01;
/// Another one: the agent itself as a program on this computer. The KVM
/// uses it only when session.info says `nanokvm_remove`.
const AGENT_SERVICE: u16 = 0x4e02;

const SESSION_HELLO: u16 = 1;
const SESSION_READY: u16 = 2;
const SESSION_PING: u16 = 3;
const SESSION_CLOSE: u16 = 4;
const SESSION_CONFIG: u16 = 5;
const SESSION_INFO: u16 = 6;

const CLIPBOARD_CAPABILITIES: u16 = 1;
const CLIPBOARD_GET: u16 = 2;
const CLIPBOARD_CONTENT: u16 = 3;
const CLIPBOARD_SET: u16 = 4;
const CLIPBOARD_STATUS: u16 = 5;
const CLIPBOARD_CONFIG: u16 = 7;

const TERMINAL_CAPABILITIES: u16 = 1;
const TERMINAL_OPEN: u16 = 2;
const TERMINAL_OPENED: u16 = 3;
const TERMINAL_INPUT: u16 = 4;
const TERMINAL_OUTPUT: u16 = 5;
const TERMINAL_RESIZE: u16 = 6;
const TERMINAL_CLOSE: u16 = 7;
const TERMINAL_EXITED: u16 = 8;
const TERMINAL_CREDIT: u16 = 9;

const FILE_CAPABILITIES: u16 = 1;
const FILE_DROP: u16 = 2;
const FILE_READY: u16 = 3;
const FILE_CHUNK: u16 = 4;
const FILE_CREDIT: u16 = 5;
const FILE_DONE: u16 = 6;
const FILE_CANCEL: u16 = 7;

/// One report of the computer's sensors, as JSON (see docs/HOST-SENSORS.md).
const SENSORS_REPORT: u16 = 1;

/// Asks the agent to remove itself from the computer; without a payload.
const AGENT_REMOVE: u16 = 1;
/// How far the removal is: one byte (see `RemovalStatus`).
const AGENT_REMOVAL_STATUS: u16 = 2;

/// What the clipboard and files need beyond the protocol: long text, files
/// put into the clipboard and taken from it, and a transfer that goes on
/// after a break. The KVM uses it only when session.info says
/// `nanokvm_exchange`.
const EXCHANGE_SERVICE: u16 = 0x4e03;
/// From the agent.
const EXCHANGE_CHANGED: u16 = 1;
const EXCHANGE_CONTENT: u16 = 2;
const EXCHANGE_RESUME: u16 = 3;
const EXCHANGE_PLACED: u16 = 4;
const EXCHANGE_DATA: u16 = 5;
const EXCHANGE_END: u16 = 6;
const EXCHANGE_START: u16 = 7;
/// From the KVM.
const EXCHANGE_LOOK: u16 = 16;
const EXCHANGE_BATCH: u16 = 17;
const EXCHANGE_OPEN: u16 = 18;
const EXCHANGE_CREDIT: u16 = 19;
const EXCHANGE_STOP: u16 = 20;
const EXCHANGE_PAUSE: u16 = 21;

/// The computer's own log (see `services::logs`). The KVM asks for it only
/// when session.info says `nanokvm_logs`. Each question has one answer.
const LOGS_SERVICE: u16 = 0x4e04;
const LOGS_READ: u16 = 1;
const LOGS_BATCH: u16 = 2;
const LOGS_STOP: u16 = 3;

/// Every message starts with service, kind and payload length.
const ENVELOPE_LEN: usize = 8;
const MAX_CONTROL_PAYLOAD: usize = 64 << 10;
/// The largest USB bulk transfer the sender submits.
const TRANSFER_CHUNK: usize = 64 << 10;

/// clipboard.content carries eight fixed bytes before the text; clipboard.set
/// shares the limit so one number describes both directions.
pub const CLIPBOARD_MAX_TEXT: usize = MAX_CONTROL_PAYLOAD - 8;
/// terminal.input and terminal.output carry the session id before the bytes.
pub const TERMINAL_MAX_DATA: usize = MAX_CONTROL_PAYLOAD - 4;
/// Shell output per terminal.output that still fits one USB transfer with
/// its envelope and session id.
pub const TERMINAL_OUTPUT_CHUNK: usize = TRANSFER_CHUNK - 12;
/// Shell output a terminal session may send beyond the credit the KVM
/// returned: what the KVM holds for a browser that has not taken it yet.
pub const TERMINAL_OUTPUT_WINDOW: usize = 128 << 10;
/// The longest text that goes through the clipboard with the exchange.
pub const LONG_TEXT: usize = 16 << 20;
/// Data of one message that still fits one USB transfer.
pub const STREAM_CHUNK: usize = TRANSFER_CHUNK - 12;
/// file.chunk carries twelve fixed bytes before the data.
pub const FILE_MAX_CHUNK: usize = MAX_CONTROL_PAYLOAD - 12;

/// How long the KVM has to reset, answer the hello and send session.config.
const NEGOTIATION_TIMEOUT: Duration = Duration::from_secs(15);

/// Why the sender ends a session with session.close.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum CloseReason {
    Shutdown = 0,
    /// The KVM's key is not in the user's approved list.
    NotApproved = 3,
}

/// The session ended because the user has not approved the KVM's key.
#[derive(Debug)]
pub struct NotApproved(pub Fingerprint);

impl fmt::Display for NotApproved {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        write!(f, "the KVM {} is not approved on this computer", self.0)
    }
}

impl std::error::Error for NotApproved {}

/// The sender found the KVM but may not open its USB device. On Linux this
/// is the missing USB access rule. Holds each device's name and USB ID.
#[derive(Debug)]
pub struct UsbAccessDenied(pub Vec<String>);

impl fmt::Display for UsbAccessDenied {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        write!(
            f,
            "{HANDSHAKE_FAILED}: {}: {ACCESS_DENIED}",
            self.0.join(", ")
        )
    }
}

const HANDSHAKE_FAILED: &str = "no KVM completed the handshake";

/// On Linux the USB access rule gives the user the KVM's device.
#[cfg(target_os = "linux")]
const ACCESS_DENIED: &str =
    "permission denied opening the KVM; install the USB access rule and reconnect it";
#[cfg(not(target_os = "linux"))]
const ACCESS_DENIED: &str = "permission denied opening the KVM";

impl std::error::Error for UsbAccessDenied {}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum GuestOs {
    Windows = 1,
    MacOs = 2,
    Linux = 3,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct ClipboardCapabilities {
    pub read: bool,
    pub write: bool,
    /// A write also sets the primary selection, which a Linux terminal
    /// pastes with Shift+Insert. Only for a KVM whose session.config has
    /// `clipboard_primary`: another KVM takes the flag for an error.
    pub primary: bool,
    pub os: GuestOs,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum ClipboardStatus {
    Ok = 0,
    Unsupported = 1,
    Empty = 2,
    Denied = 3,
    Failed = 4,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub enum ClipboardReply {
    Content {
        request_id: u32,
        status: ClipboardStatus,
        truncated: bool,
        text: String,
    },
    Status {
        request_id: u32,
        status: ClipboardStatus,
    },
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum TerminalOpenStatus {
    Ok = 0,
    Unsupported = 1,
    Busy = 2,
    Failed = 3,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum TerminalExitReason {
    Exited = 0,
    Closed = 1,
    Failed = 2,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct TerminalSize {
    pub rows: u16,
    pub cols: u16,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub enum TerminalReply {
    Capabilities {
        shell: bool,
    },
    Opened {
        session_id: u32,
        status: TerminalOpenStatus,
    },
    Output {
        session_id: u32,
        data: Vec<u8>,
    },
    Exited {
        session_id: u32,
        reason: TerminalExitReason,
    },
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct FileCapabilities {
    pub receive: bool,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum FileStatus {
    Ok = 0,
    Failed = 1,
    Cancelled = 2,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct DroppedFile {
    pub transfer_id: u32,
    pub size: u64,
    pub name: String,
}

/// Where the files of a batch go.
#[derive(Clone, Copy, Debug, Eq, PartialEq, serde::Deserialize)]
#[serde(rename_all = "lowercase")]
pub enum Target {
    /// The user's Downloads folder.
    Downloads,
    /// The clipboard, as files that a file manager pastes.
    Files,
    /// The clipboard, as text: the one file is the text.
    Text,
}

/// What the KVM says about the files of the next file.drop.
#[derive(Clone, Debug, Eq, PartialEq, serde::Deserialize)]
pub struct Batch {
    pub id: u32,
    /// Names the same files again after a break.
    pub key: String,
    pub target: Target,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub enum FileRecord {
    Batch(Batch),
    Drop {
        files: Vec<DroppedFile>,
    },
    Chunk {
        transfer_id: u32,
        offset: u64,
        data: Vec<u8>,
    },
    Cancel {
        transfer_id: u32,
    },
    /// The page that sends the file is gone, and may come back.
    Pause {
        transfer_id: u32,
    },
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub enum FileReply {
    Ready {
        transfer_id: u32,
        credit: u32,
    },
    Credit {
        transfer_id: u32,
        bytes: u32,
    },
    Done {
        transfer_id: u32,
        status: FileStatus,
        path: String,
    },
}

/// How a batch for the clipboard ended.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum Placed {
    Ok = 0,
    Failed = 1,
    /// The disk has no room for the files.
    NoSpace = 2,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub enum ExchangeReply {
    /// Somebody at the computer copied something. Only that, not what.
    Changed,
    /// What the clipboard has now, as JSON (see `services::exchange`).
    Content {
        request_id: u32,
        json: String,
    },
    /// The computer has the first `offset` bytes of this file already.
    Resume {
        transfer_id: u32,
        offset: u64,
    },
    Placed {
        batch: u32,
        status: Placed,
    },
    /// Comes before the data of a stream whose length is known: it starts at
    /// `offset`, or at 0 when what was read before is of another version.
    /// `version` is 0 for a file that may still be changing.
    Start {
        stream: u32,
        offset: u64,
        size: u64,
        version: u64,
    },
    Data {
        stream: u32,
        data: Vec<u8>,
    },
    End {
        stream: u32,
        ok: bool,
    },
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub enum ExchangeRequest {
    /// What is in the clipboard?
    Look {
        request_id: u32,
    },
    /// Sends what an answer offered, from `offset` if it still is `version`.
    Open {
        stream: u32,
        offer: u32,
        offset: u64,
        version: u64,
    },
    /// The browser took this many bytes, or offers the first ones.
    Credit {
        stream: u32,
        bytes: u32,
    },
    Stop {
        stream: u32,
    },
}

/// How far the removal is that the KVM asked for. After `Started` the
/// session ends when the removal succeeds.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum RemovalStatus {
    Started = 1,
    /// Somebody at the computer has to agree.
    #[cfg_attr(unix, allow(dead_code))]
    Asked = 2,
    #[cfg_attr(unix, allow(dead_code))]
    Declined = 3,
    Failed = 4,
}

/// One answer from the sender's services.
#[derive(Clone, Debug, Eq, PartialEq)]
pub enum ServiceReply {
    SessionInfo {
        /// The agent can remove itself (see `supervisor::removal`).
        removable: bool,
    },
    Clipboard(ClipboardReply),
    Terminal(TerminalReply),
    File(FileReply),
    /// A report of the computer's sensors.
    Sensors(String),
    Exchange(ExchangeReply),
    Removal(RemovalStatus),
    /// A part of the computer's log, as JSON.
    Logs(String),
}

/// A service registering itself with the KVM, or withdrawing. A service
/// registers by sending its capabilities at any time after session.ready; a
/// repeated record re-registers, and an all-zero record withdraws.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum Registration {
    Clipboard(ClipboardCapabilities),
    Terminal { shell: bool },
    File(FileCapabilities),
}

/// The session policy from session.config.
#[derive(Debug, Clone, Default, PartialEq, Eq, serde::Deserialize)]
pub struct SessionSettings {
    pub terminal_enabled: bool,
    pub files_enabled: bool,
    /// The KVM accepts the primary-selection flag in clipboard.capabilities
    /// and then pastes with Shift+Insert on Linux.
    #[serde(default)]
    pub clipboard_primary: bool,
    /// The KVM takes the reports of the computer's sensors.
    #[serde(default)]
    pub nanokvm_sensors: bool,
}

/// A record the KVM sends to the sender.
#[derive(Clone, Debug, Eq, PartialEq)]
pub enum ControlRecord {
    SessionConfig(SessionSettings),
    ClipboardGet {
        request_id: u32,
    },
    ClipboardSet {
        request_id: u32,
        text: String,
    },
    /// The KVM's clipboard-sharing setting: the answer to a clipboard
    /// registration, sent again on every change.
    ClipboardConfig {
        enabled: bool,
    },
    TerminalOpen {
        session_id: u32,
        size: TerminalSize,
    },
    TerminalInput {
        session_id: u32,
        data: Vec<u8>,
    },
    TerminalResize {
        session_id: u32,
        size: TerminalSize,
    },
    TerminalClose {
        session_id: u32,
    },
    /// The browser took this many more bytes of the session's output.
    TerminalCredit {
        session_id: u32,
        bytes: u32,
    },
    File(FileRecord),
    Exchange(ExchangeRequest),
    /// The next part of the computer's log, or none any more.
    Logs(Option<logs::Request>),
    /// An administrator of the KVM removes the agent from this computer.
    RemoveAgent,
}

impl ControlRecord {
    pub fn is_terminal(&self) -> bool {
        matches!(
            self,
            Self::TerminalOpen { .. }
                | Self::TerminalInput { .. }
                | Self::TerminalResize { .. }
                | Self::TerminalClose { .. }
                | Self::TerminalCredit { .. }
        )
    }
}
