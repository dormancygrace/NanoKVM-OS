//! Byte layout of every message: the envelope, the payloads the sender
//! writes, and the records it reads. Pure functions; the USB link moves the
//! bytes.

use super::*;
use std::io;

/// One message: the envelope fields and the payload.
#[derive(Clone, Debug, Eq, PartialEq)]
pub struct Message {
    pub service: u16,
    pub kind: u16,
    pub payload: Vec<u8>,
}

impl Message {
    fn new(service: u16, kind: u16, payload: Vec<u8>) -> Self {
        Self {
            service,
            kind,
            payload,
        }
    }

    /// The envelope and payload as one buffer.
    pub fn encode(&self) -> io::Result<Vec<u8>> {
        if self.payload.len() > MAX_CONTROL_PAYLOAD {
            return Err(invalid(format!(
                "control payload is too large: {}",
                self.payload.len()
            )));
        }
        let mut bytes = Vec::with_capacity(ENVELOPE_LEN + self.payload.len());
        bytes.extend_from_slice(&self.service.to_le_bytes());
        bytes.extend_from_slice(&self.kind.to_le_bytes());
        bytes.extend_from_slice(&(self.payload.len() as u32).to_le_bytes());
        bytes.extend_from_slice(&self.payload);
        Ok(bytes)
    }
}

/// Removes the first complete message from `buffer`, or returns None while
/// the message is still arriving.
pub fn take_message(buffer: &mut Vec<u8>) -> io::Result<Option<Message>> {
    let Some(header) = buffer.get(..ENVELOPE_LEN) else {
        return Ok(None);
    };
    let mut fields = Fields::new(header);
    let (service, kind) = (fields.u16()?, fields.u16()?);
    let size = fields.u32()? as usize;
    if size > MAX_CONTROL_PAYLOAD {
        return Err(invalid(format!("KVM message payload is too large: {size}")));
    }
    if buffer.len() < ENVELOPE_LEN + size {
        return Ok(None);
    }
    let payload = buffer[ENVELOPE_LEN..ENVELOPE_LEN + size].to_vec();
    buffer.drain(..ENVELOPE_LEN + size);
    Ok(Some(Message::new(service, kind, payload)))
}

/// session.hello with the token from the reset and a fresh nonce, which
/// the KVM's signature in session.ready must cover.
pub fn hello(token: &[u8; 16], nonce: &[u8; 32]) -> Message {
    let payload = [&version_bytes()[..], token, nonce].concat();
    Message::new(SESSION_SERVICE, SESSION_HELLO, payload)
}

pub fn ping() -> Message {
    Message::new(SESSION_SERVICE, SESSION_PING, Vec::new())
}

pub fn close(reason: CloseReason) -> Message {
    Message::new(SESSION_SERVICE, SESSION_CLOSE, vec![reason as u8])
}

pub fn registration(registration: &Registration) -> io::Result<Message> {
    Ok(match registration {
        Registration::Clipboard(capabilities) => {
            let flags = u32::from(capabilities.read)
                | u32::from(capabilities.write) << 1
                | u32::from(capabilities.primary) << 2;
            let mut payload = flags.to_le_bytes().to_vec();
            payload.extend_from_slice(&[capabilities.os as u8, 0, 0, 0]);
            Message::new(CLIPBOARD_SERVICE, CLIPBOARD_CAPABILITIES, payload)
        }
        Registration::Terminal { shell } => {
            terminal_reply(&TerminalReply::Capabilities { shell: *shell })?
        }
        Registration::File(capabilities) => Message::new(
            FILE_SERVICE,
            FILE_CAPABILITIES,
            u32::from(capabilities.receive).to_le_bytes().to_vec(),
        ),
    })
}

pub fn service_reply(reply: &ServiceReply) -> io::Result<Message> {
    match reply {
        ServiceReply::SessionInfo { removable } => {
            // The KVM requires `displays`; this program shows none.
            let info = serde_json::json!({
                "version": SENDER_VERSION,
                "displays": [],
                "nanokvm_agent": true,
                "nanokvm_remove": removable,
                "nanokvm_exchange": true,
                "nanokvm_logs": logs::AVAILABLE,
            });
            Ok(Message::new(
                SESSION_SERVICE,
                SESSION_INFO,
                serde_json::to_vec(&info)?,
            ))
        }
        ServiceReply::Clipboard(reply) => clipboard_reply(reply),
        ServiceReply::Terminal(reply) => terminal_reply(reply),
        ServiceReply::File(reply) => Ok(file_reply(reply)),
        ServiceReply::Sensors(report) => {
            if report.is_empty() || report.len() > MAX_CONTROL_PAYLOAD {
                return Err(invalid(format!(
                    "invalid sensors report size: {}",
                    report.len()
                )));
            }
            Ok(Message::new(
                SENSORS_SERVICE,
                SENSORS_REPORT,
                report.as_bytes().to_vec(),
            ))
        }
        ServiceReply::Exchange(reply) => exchange_reply(reply),
        ServiceReply::Removal(status) => Ok(Message::new(
            AGENT_SERVICE,
            AGENT_REMOVAL_STATUS,
            vec![*status as u8],
        )),
        ServiceReply::Logs(batch) => {
            if batch.len() > MAX_CONTROL_PAYLOAD {
                return Err(invalid(format!("invalid log size: {}", batch.len())));
            }
            Ok(Message::new(
                LOGS_SERVICE,
                LOGS_BATCH,
                batch.as_bytes().to_vec(),
            ))
        }
    }
}

fn exchange_reply(reply: &ExchangeReply) -> io::Result<Message> {
    let mut payload = Vec::new();
    let kind = match reply {
        ExchangeReply::Changed => EXCHANGE_CHANGED,
        ExchangeReply::Content { request_id, json } => {
            payload.extend_from_slice(&request_id.to_le_bytes());
            payload.extend_from_slice(json.as_bytes());
            EXCHANGE_CONTENT
        }
        ExchangeReply::Resume {
            transfer_id,
            offset,
        } => {
            payload.extend_from_slice(&transfer_id.to_le_bytes());
            payload.extend_from_slice(&offset.to_le_bytes());
            EXCHANGE_RESUME
        }
        ExchangeReply::Placed { batch, status } => {
            payload.extend_from_slice(&batch.to_le_bytes());
            payload.push(*status as u8);
            EXCHANGE_PLACED
        }
        ExchangeReply::Start {
            stream,
            offset,
            size,
            version,
        } => {
            payload.extend_from_slice(&stream.to_le_bytes());
            for number in [offset, size, version] {
                payload.extend_from_slice(&number.to_le_bytes());
            }
            EXCHANGE_START
        }
        ExchangeReply::Data { stream, data } => {
            payload.reserve_exact(4 + data.len());
            payload.extend_from_slice(&stream.to_le_bytes());
            payload.extend_from_slice(data);
            EXCHANGE_DATA
        }
        ExchangeReply::End { stream, ok } => {
            payload.extend_from_slice(&stream.to_le_bytes());
            payload.push(u8::from(*ok));
            EXCHANGE_END
        }
    };
    if payload.len() > MAX_CONTROL_PAYLOAD {
        return Err(invalid("an exchange message is too long"));
    }
    Ok(Message::new(EXCHANGE_SERVICE, kind, payload))
}

fn exchange_request(kind: u16, payload: &[u8]) -> io::Result<Option<ControlRecord>> {
    let mut fields = Fields::new(payload);
    let request = match kind {
        EXCHANGE_BATCH => {
            let batch: Batch =
                serde_json::from_slice(payload).map_err(|err| invalid(err.to_string()))?;
            // The key names a folder.
            let plain = |c: u8| c.is_ascii_alphanumeric() || c == b'-';
            if batch.id == 0
                || !(8..=64).contains(&batch.key.len())
                || !batch.key.bytes().all(plain)
            {
                return Err(invalid("invalid batch of files"));
            }
            return Ok(Some(ControlRecord::File(FileRecord::Batch(batch))));
        }
        EXCHANGE_PAUSE => {
            let transfer_id = fields.u32()?;
            fields.end()?;
            return Ok(Some(ControlRecord::File(FileRecord::Pause { transfer_id })));
        }
        EXCHANGE_LOOK => ExchangeRequest::Look {
            request_id: fields.u32()?,
        },
        EXCHANGE_OPEN => ExchangeRequest::Open {
            stream: fields.u32()?,
            offer: fields.u32()?,
            offset: fields.u64()?,
            version: fields.u64()?,
        },
        EXCHANGE_CREDIT => ExchangeRequest::Credit {
            stream: fields.u32()?,
            bytes: fields.u32()?,
        },
        EXCHANGE_STOP => ExchangeRequest::Stop {
            stream: fields.u32()?,
        },
        _ => return Ok(None),
    };
    fields.end()?;
    Ok(Some(ControlRecord::Exchange(request)))
}

fn clipboard_reply(reply: &ClipboardReply) -> io::Result<Message> {
    match reply {
        ClipboardReply::Content {
            request_id,
            status,
            truncated,
            text,
        } => {
            if text.len() > CLIPBOARD_MAX_TEXT {
                return Err(invalid(format!(
                    "clipboard text is too large: {}",
                    text.len()
                )));
            }
            let mut payload = request_id.to_le_bytes().to_vec();
            payload.extend_from_slice(&[*status as u8, u8::from(*truncated), 0, 0]);
            payload.extend_from_slice(text.as_bytes());
            Ok(Message::new(CLIPBOARD_SERVICE, CLIPBOARD_CONTENT, payload))
        }
        ClipboardReply::Status { request_id, status } => Ok(Message::new(
            CLIPBOARD_SERVICE,
            CLIPBOARD_STATUS,
            id_and_byte(*request_id, *status as u8),
        )),
    }
}

fn terminal_reply(reply: &TerminalReply) -> io::Result<Message> {
    let (kind, payload) = match reply {
        TerminalReply::Capabilities { shell } => (
            TERMINAL_CAPABILITIES,
            u32::from(*shell).to_le_bytes().to_vec(),
        ),
        TerminalReply::Opened { session_id, status } => {
            (TERMINAL_OPENED, id_and_byte(*session_id, *status as u8))
        }
        TerminalReply::Output { session_id, data } => {
            if data.is_empty() || data.len() > TERMINAL_MAX_DATA {
                return Err(invalid(format!(
                    "invalid terminal output size: {}",
                    data.len()
                )));
            }
            let mut payload = session_id.to_le_bytes().to_vec();
            payload.extend_from_slice(data);
            (TERMINAL_OUTPUT, payload)
        }
        TerminalReply::Exited { session_id, reason } => {
            (TERMINAL_EXITED, id_and_byte(*session_id, *reason as u8))
        }
    };
    Ok(Message::new(TERMINAL_SERVICE, kind, payload))
}

fn file_reply(reply: &FileReply) -> Message {
    let (kind, payload) = match reply {
        FileReply::Ready {
            transfer_id,
            credit,
        } => (FILE_READY, two_u32(*transfer_id, *credit)),
        FileReply::Credit { transfer_id, bytes } => (FILE_CREDIT, two_u32(*transfer_id, *bytes)),
        FileReply::Done {
            transfer_id,
            status,
            path,
        } => {
            // A path longer than the wire allows is cut: the file is written
            // either way, and the path is only shown to the user.
            let path = truncate_utf8(path, MAX_CONTROL_PAYLOAD - 8);
            let mut payload = transfer_id.to_le_bytes().to_vec();
            payload.extend_from_slice(&[*status as u8, 0, 0, 0]);
            payload.extend_from_slice(path.as_bytes());
            (FILE_DONE, payload)
        }
    };
    Message::new(FILE_SERVICE, kind, payload)
}

fn id_and_byte(id: u32, byte: u8) -> Vec<u8> {
    let mut payload = id.to_le_bytes().to_vec();
    payload.push(byte);
    payload
}

fn two_u32(first: u32, second: u32) -> Vec<u8> {
    let mut payload = first.to_le_bytes().to_vec();
    payload.extend_from_slice(&second.to_le_bytes());
    payload
}

/// The longest prefix of `text` that fits `limit` bytes and ends on a
/// character boundary.
pub fn truncate_utf8(text: &str, limit: usize) -> &str {
    if text.len() <= limit {
        return text;
    }
    let mut end = limit;
    while !text.is_char_boundary(end) {
        end -= 1;
    }
    &text[..end]
}

/// The record a message carries. Messages for other services and kinds this
/// sender does not know are skipped by their envelope and yield None.
pub fn decode(message: &Message) -> io::Result<Option<ControlRecord>> {
    let payload = message.payload.as_slice();
    let record = match (message.service, message.kind) {
        (SESSION_SERVICE, SESSION_CONFIG) => ControlRecord::SessionConfig(
            serde_json::from_slice(payload).map_err(|err| invalid(err.to_string()))?,
        ),
        (CLIPBOARD_SERVICE, kind) => return clipboard_request(kind, payload),
        (TERMINAL_SERVICE, kind) => return terminal_request(kind, payload),
        (FILE_SERVICE, kind) => return Ok(file_record(kind, payload)?.map(ControlRecord::File)),
        (EXCHANGE_SERVICE, kind) => return exchange_request(kind, payload),
        (AGENT_SERVICE, AGENT_REMOVE) => {
            if !payload.is_empty() {
                return Err(invalid("invalid agent.remove payload length"));
            }
            ControlRecord::RemoveAgent
        }
        (LOGS_SERVICE, LOGS_READ) => {
            let request: logs::Request = serde_json::from_slice(payload)
                .map_err(|error| invalid(format!("invalid logs.read: {error}")))?;
            if !request.is_valid() {
                return Err(invalid("invalid logs.read"));
            }
            ControlRecord::Logs(Some(request))
        }
        (LOGS_SERVICE, LOGS_STOP) => ControlRecord::Logs(None),
        _ => return Ok(None),
    };
    Ok(Some(record))
}

fn clipboard_request(kind: u16, payload: &[u8]) -> io::Result<Option<ControlRecord>> {
    let record = match kind {
        CLIPBOARD_GET => {
            if payload.len() != 4 {
                return Err(invalid("invalid clipboard.get payload length"));
            }
            ControlRecord::ClipboardGet {
                request_id: Fields::new(payload).u32()?,
            }
        }
        CLIPBOARD_SET => {
            let mut fields = Fields::new(payload);
            let request_id = fields.u32()?;
            let text = fields.rest();
            if text.len() > CLIPBOARD_MAX_TEXT {
                return Err(invalid(format!(
                    "clipboard.set text is too large: {}",
                    text.len()
                )));
            }
            let text = std::str::from_utf8(text)
                .map_err(|_| invalid("clipboard.set text is not UTF-8"))?;
            ControlRecord::ClipboardSet {
                request_id,
                text: text.to_owned(),
            }
        }
        CLIPBOARD_CONFIG => match payload {
            [enabled] => ControlRecord::ClipboardConfig {
                enabled: parse_bool(*enabled, "clipboard.config enabled")?,
            },
            _ => return Err(invalid("invalid clipboard.config payload length")),
        },
        _ => return Ok(None),
    };
    Ok(Some(record))
}

/// Every terminal request starts with a non-zero session id; open and resize
/// carry a size, which resize requires to be non-zero because the shell has
/// no size of its own.
fn terminal_request(kind: u16, payload: &[u8]) -> io::Result<Option<ControlRecord>> {
    if !matches!(
        kind,
        TERMINAL_OPEN | TERMINAL_INPUT | TERMINAL_RESIZE | TERMINAL_CLOSE | TERMINAL_CREDIT
    ) {
        return Ok(None);
    }
    let mut fields = Fields::new(payload);
    let session_id = fields.u32()?;
    if session_id == 0 {
        return Err(invalid("terminal session id must be non-zero"));
    }
    let record = match kind {
        TERMINAL_OPEN => ControlRecord::TerminalOpen {
            session_id,
            size: terminal_size(fields)?,
        },
        TERMINAL_INPUT if !fields.is_empty() => ControlRecord::TerminalInput {
            session_id,
            data: fields.rest().to_vec(),
        },
        TERMINAL_INPUT => return Err(invalid("terminal.input carries no data")),
        TERMINAL_RESIZE => match terminal_size(fields)? {
            size if size.rows != 0 && size.cols != 0 => {
                ControlRecord::TerminalResize { session_id, size }
            }
            _ => return Err(invalid("terminal.resize needs non-zero rows and columns")),
        },
        TERMINAL_CREDIT => match (fields.u32()?, fields.is_empty()) {
            (bytes, true) => ControlRecord::TerminalCredit { session_id, bytes },
            _ => return Err(invalid("invalid terminal.credit payload length")),
        },
        _ if fields.is_empty() => ControlRecord::TerminalClose { session_id },
        _ => return Err(invalid("invalid terminal.close payload length")),
    };
    Ok(Some(record))
}

fn terminal_size(mut fields: Fields) -> io::Result<TerminalSize> {
    let size = TerminalSize {
        rows: fields.u16()?,
        cols: fields.u16()?,
    };
    fields.end()?;
    Ok(size)
}

fn file_record(kind: u16, payload: &[u8]) -> io::Result<Option<FileRecord>> {
    let mut fields = Fields::new(payload);
    let record = match kind {
        FILE_DROP => file_drop(fields)?,
        FILE_CHUNK => {
            if payload.len() > 12 + FILE_MAX_CHUNK {
                return Err(invalid("invalid file.chunk payload length"));
            }
            let transfer_id = fields.u32()?;
            let offset = fields.u64()?;
            if transfer_id == 0 {
                return Err(invalid("file.chunk without a transfer id"));
            }
            FileRecord::Chunk {
                transfer_id,
                offset,
                data: fields.rest().to_vec(),
            }
        }
        FILE_CANCEL => {
            let transfer_id = fields.u32()?;
            fields.end()?;
            FileRecord::Cancel { transfer_id }
        }
        _ => return Ok(None),
    };
    Ok(Some(record))
}

fn file_drop(mut fields: Fields) -> io::Result<FileRecord> {
    let count = fields.u32()? as usize;
    if count == 0 {
        return Err(invalid("file.drop names no files"));
    }
    let mut files = Vec::with_capacity(count.min(1024));
    for _ in 0..count {
        let transfer_id = fields.u32()?;
        let size = fields.u64()?;
        let name_len = fields.u16()? as usize;
        let name = std::str::from_utf8(fields.bytes(name_len)?)
            .map_err(|_| invalid("file.drop name is not UTF-8"))?;
        if transfer_id == 0 || !valid_file_name(name) {
            return Err(invalid("file.drop entry has an invalid id or name"));
        }
        files.push(DroppedFile {
            transfer_id,
            size,
            name: name.to_owned(),
        });
    }
    fields.end()?;
    Ok(FileRecord::Drop { files })
}

/// A name is one path component: nothing that could leave the destination
/// folder and nothing a file system refuses outright.
fn valid_file_name(name: &str) -> bool {
    !name.is_empty()
        && name != "."
        && name != ".."
        && !name
            .chars()
            .any(|c| c == '/' || c == '\\' || c.is_control())
}

/// The session token from the answer to the vendor RESET or STATUS request,
/// with the reset phase: 0 in progress, 1 done, 2 in use, 3 stuck.
pub fn reset_status(payload: &[u8]) -> io::Result<(u8, [u8; 16])> {
    let mut fields = Fields::new(payload);
    let magic = fields.bytes(4)?;
    let phase = fields.u8()?;
    let reserved = fields.bytes(3)?;
    let token: [u8; 16] = fields.bytes(16)?.try_into().expect("16 bytes");
    fields.end()?;
    if magic != b"JKV5" || phase > 3 || reserved != [0; 3] {
        return Err(invalid("invalid KVM USB reset status"));
    }
    if token == [0; 16] {
        return Err(invalid("the KVM returned an empty session token"));
    }
    Ok((phase, token))
}

/// The start of the session.ready answering the hello with `token`, as it
/// appears on the wire: the envelope, the version and the token.
fn session_ready(token: &[u8; 16]) -> [u8; ENVELOPE_LEN + 20] {
    let mut ready = [0; ENVELOPE_LEN + 20];
    ready[0..2].copy_from_slice(&SESSION_SERVICE.to_le_bytes());
    ready[2..4].copy_from_slice(&SESSION_READY.to_le_bytes());
    ready[4..8].copy_from_slice(&(identity::READY_PAYLOAD_LEN as u32).to_le_bytes());
    ready[8..12].copy_from_slice(&version_bytes());
    ready[12..].copy_from_slice(token);
    ready
}

/// Where the session.ready for `token` starts in `bytes`. The KVM's reply
/// to an earlier session can precede it, so the stream is searched rather
/// than parsed until the new session is synchronized.
pub fn ready_offset(bytes: &[u8], token: &[u8; 16]) -> Option<usize> {
    let expected = session_ready(token);
    bytes
        .windows(expected.len())
        .position(|window| window == expected)
}

/// Bytes kept while searching for session.ready: a prefix of it can end
/// the buffer.
pub const READY_SEARCH_KEEP: usize = ENVELOPE_LEN + 19;

fn version_bytes() -> [u8; 4] {
    let mut bytes = [0; 4];
    bytes[..2].copy_from_slice(&PROTOCOL_MAJOR.to_le_bytes());
    bytes[2..].copy_from_slice(&PROTOCOL_MINOR.to_le_bytes());
    bytes
}

fn parse_bool(value: u8, field: &str) -> io::Result<bool> {
    match value {
        0 => Ok(false),
        1 => Ok(true),
        _ => Err(invalid(format!("invalid {field} value: {value}"))),
    }
}

pub fn invalid(message: impl Into<String>) -> io::Error {
    io::Error::new(io::ErrorKind::InvalidData, message.into())
}

/// Reads little-endian fields from the front of a payload.
struct Fields<'a> {
    bytes: &'a [u8],
}

impl<'a> Fields<'a> {
    fn new(bytes: &'a [u8]) -> Self {
        Self { bytes }
    }

    fn bytes(&mut self, len: usize) -> io::Result<&'a [u8]> {
        if self.bytes.len() < len {
            return Err(invalid("message payload is truncated"));
        }
        let (field, rest) = self.bytes.split_at(len);
        self.bytes = rest;
        Ok(field)
    }

    fn u8(&mut self) -> io::Result<u8> {
        Ok(self.bytes(1)?[0])
    }

    fn u16(&mut self) -> io::Result<u16> {
        Ok(u16::from_le_bytes(
            self.bytes(2)?.try_into().expect("2 bytes"),
        ))
    }

    fn u32(&mut self) -> io::Result<u32> {
        Ok(u32::from_le_bytes(
            self.bytes(4)?.try_into().expect("4 bytes"),
        ))
    }

    fn u64(&mut self) -> io::Result<u64> {
        Ok(u64::from_le_bytes(
            self.bytes(8)?.try_into().expect("8 bytes"),
        ))
    }

    fn rest(&mut self) -> &'a [u8] {
        std::mem::take(&mut self.bytes)
    }

    fn is_empty(&self) -> bool {
        self.bytes.is_empty()
    }

    fn end(self) -> io::Result<()> {
        if !self.bytes.is_empty() {
            return Err(invalid("message payload has trailing bytes"));
        }
        Ok(())
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn message(service: u16, kind: u16, payload: &[u8]) -> Message {
        Message::new(service, kind, payload.to_vec())
    }

    fn record(service: u16, kind: u16, payload: &[u8]) -> io::Result<Option<ControlRecord>> {
        decode(&message(service, kind, payload))
    }

    #[test]
    fn envelope_round_trips_and_waits_for_the_whole_message() {
        let bytes = message(TERMINAL_SERVICE, TERMINAL_OUTPUT, b"abc")
            .encode()
            .unwrap();
        assert_eq!(bytes, [3, 0, 5, 0, 3, 0, 0, 0, b'a', b'b', b'c']);
        let mut buffer = bytes[..10].to_vec();
        assert_eq!(take_message(&mut buffer).unwrap(), None);
        buffer.extend_from_slice(&bytes[10..]);
        buffer.extend_from_slice(&[0, 0]);
        assert_eq!(
            take_message(&mut buffer).unwrap(),
            Some(message(TERMINAL_SERVICE, TERMINAL_OUTPUT, b"abc"))
        );
        assert_eq!(buffer, [0, 0], "the next message's bytes stay buffered");
    }

    #[test]
    fn envelope_rejects_oversized_payloads() {
        let mut header = vec![3, 0, 5, 0];
        header.extend_from_slice(&(MAX_CONTROL_PAYLOAD as u32 + 1).to_le_bytes());
        assert!(take_message(&mut header).is_err());
        let oversized = message(
            SESSION_SERVICE,
            SESSION_INFO,
            &vec![0; MAX_CONTROL_PAYLOAD + 1],
        );
        assert!(oversized.encode().is_err());
    }

    #[test]
    fn only_a_kvm_that_says_so_takes_the_primary_selection_flag() {
        let config = |json: &str| match record(SESSION_SERVICE, SESSION_CONFIG, json.as_bytes()) {
            Ok(Some(ControlRecord::SessionConfig(settings))) => settings,
            other => panic!("not a session.config: {other:?}"),
        };
        let policy = r#""terminal_enabled":true,"files_enabled":false,"capture_display":"""#;
        assert!(!config(&format!("{{{policy}}}")).clipboard_primary);
        assert!(config(&format!(r#"{{{policy},"clipboard_primary":true}}"#)).clipboard_primary);
    }

    #[test]
    fn writes_registrations() {
        let clipboard = registration(&Registration::Clipboard(ClipboardCapabilities {
            read: true,
            write: false,
            primary: false,
            os: GuestOs::Linux,
        }))
        .unwrap();
        assert_eq!(clipboard.payload, [1, 0, 0, 0, 3, 0, 0, 0]);
        let with_primary = registration(&Registration::Clipboard(ClipboardCapabilities {
            read: true,
            write: true,
            primary: true,
            os: GuestOs::Linux,
        }))
        .unwrap();
        assert_eq!(with_primary.payload, [7, 0, 0, 0, 3, 0, 0, 0]);
        let files = registration(&Registration::File(FileCapabilities { receive: true })).unwrap();
        assert_eq!(files.payload, [1, 0, 0, 0]);
    }

    #[test]
    fn writes_service_replies() {
        let done = service_reply(&ServiceReply::File(FileReply::Done {
            transfer_id: 9,
            status: FileStatus::Ok,
            path: "/tmp/a".into(),
        }))
        .unwrap();
        assert_eq!(
            done.payload,
            [9, 0, 0, 0, 0, 0, 0, 0, b'/', b't', b'm', b'p', b'/', b'a']
        );
        let opened = service_reply(&ServiceReply::Terminal(TerminalReply::Opened {
            session_id: 2,
            status: TerminalOpenStatus::Busy,
        }))
        .unwrap();
        assert_eq!(opened.payload, [2, 0, 0, 0, 2]);
        let empty_output = ServiceReply::Terminal(TerminalReply::Output {
            session_id: 2,
            data: Vec::new(),
        });
        assert!(service_reply(&empty_output).is_err());
        let content = service_reply(&ServiceReply::Clipboard(ClipboardReply::Content {
            request_id: 5,
            status: ClipboardStatus::Ok,
            truncated: true,
            text: "hi".into(),
        }))
        .unwrap();
        assert_eq!(content.payload, [5, 0, 0, 0, 0, 1, 0, 0, b'h', b'i']);
        let report = service_reply(&ServiceReply::Sensors("{}".into())).unwrap();
        assert_eq!(
            (report.service, report.kind, report.payload),
            (SENSORS_SERVICE, SENSORS_REPORT, b"{}".to_vec())
        );
        let too_long = "x".repeat(MAX_CONTROL_PAYLOAD + 1);
        assert!(service_reply(&ServiceReply::Sensors(too_long)).is_err());
    }

    #[test]
    fn reads_exchange_requests() {
        let exchange = |kind, payload: &[u8]| record(EXCHANGE_SERVICE, kind, payload);
        let batch = br#"{"id":3,"key":"0123abcd-1","target":"files"}"#;
        assert_eq!(
            exchange(EXCHANGE_BATCH, batch).unwrap(),
            Some(ControlRecord::File(FileRecord::Batch(Batch {
                id: 3,
                key: "0123abcd-1".into(),
                target: Target::Files,
            })))
        );
        for key in ["short", "../../../etc", "a key with spaces", ""] {
            let batch = format!(r#"{{"id":3,"key":"{key}","target":"files"}}"#);
            assert!(exchange(EXCHANGE_BATCH, batch.as_bytes()).is_err(), "{key}");
        }
        let mut open = 1_u32.to_le_bytes().to_vec();
        open.extend_from_slice(&2_u32.to_le_bytes());
        open.extend_from_slice(&(5_u64 << 32).to_le_bytes());
        open.extend_from_slice(&9_u64.to_le_bytes());
        assert_eq!(
            exchange(EXCHANGE_OPEN, &open).unwrap(),
            Some(ControlRecord::Exchange(ExchangeRequest::Open {
                stream: 1,
                offer: 2,
                offset: 5 << 32,
                version: 9,
            }))
        );
        assert!(exchange(EXCHANGE_OPEN, &open[1..]).is_err());
        assert!(exchange(EXCHANGE_LOOK, &open).is_err());
        assert_eq!(exchange(99, &[]).unwrap(), None);
    }

    #[test]
    fn a_removal_is_asked_for_and_answered() {
        let ask = record(AGENT_SERVICE, AGENT_REMOVE, &[]).unwrap();
        assert_eq!(ask, Some(ControlRecord::RemoveAgent));
        assert!(record(AGENT_SERVICE, AGENT_REMOVE, &[0]).is_err());
        assert_eq!(record(AGENT_SERVICE, 9, &[]).unwrap(), None);
        let declined = service_reply(&ServiceReply::Removal(RemovalStatus::Declined)).unwrap();
        assert_eq!(
            (declined.service, declined.kind, declined.payload),
            (AGENT_SERVICE, AGENT_REMOVAL_STATUS, vec![3])
        );
    }

    #[test]
    fn the_log_is_asked_for_and_answered() {
        let read = |payload: &str| record(LOGS_SERVICE, LOGS_READ, payload.as_bytes());
        assert_eq!(
            read(r#"{"level":4,"after":"s=1;i=2"}"#).unwrap(),
            Some(ControlRecord::Logs(Some(logs::Request {
                level: 4,
                after: "s=1;i=2".into(),
            })))
        );
        assert!(read(r#"{"level":4,"after":"a b"}"#).is_err());
        assert!(read(r#"{"level":9,"after":""}"#).is_err());
        assert!(read("").is_err());
        let stop = record(LOGS_SERVICE, LOGS_STOP, &[]).unwrap();
        assert_eq!(stop, Some(ControlRecord::Logs(None)));
        let batch = service_reply(&ServiceReply::Logs("{}".into())).unwrap();
        assert_eq!(
            (batch.service, batch.kind, batch.payload),
            (LOGS_SERVICE, LOGS_BATCH, b"{}".to_vec())
        );
    }

    #[test]
    fn reads_clipboard_requests() {
        let mut set = 7_u32.to_le_bytes().to_vec();
        set.extend_from_slice("héllo".as_bytes());
        assert_eq!(
            record(CLIPBOARD_SERVICE, CLIPBOARD_SET, &set).unwrap(),
            Some(ControlRecord::ClipboardSet {
                request_id: 7,
                text: "héllo".to_owned(),
            })
        );
        assert!(record(CLIPBOARD_SERVICE, CLIPBOARD_SET, &[1, 2, 3]).is_err());
        let mut broken = 1_u32.to_le_bytes().to_vec();
        broken.extend_from_slice(&[0xff, 0xfe]);
        assert!(record(CLIPBOARD_SERVICE, CLIPBOARD_SET, &broken).is_err());
        let mut oversized = 1_u32.to_le_bytes().to_vec();
        oversized.resize(4 + CLIPBOARD_MAX_TEXT + 1, b'a');
        assert!(record(CLIPBOARD_SERVICE, CLIPBOARD_SET, &oversized).is_err());

        assert_eq!(
            record(CLIPBOARD_SERVICE, CLIPBOARD_CONFIG, &[1]).unwrap(),
            Some(ControlRecord::ClipboardConfig { enabled: true })
        );
        for bad in [&[][..], &[2], &[1, 0]] {
            assert!(record(CLIPBOARD_SERVICE, CLIPBOARD_CONFIG, bad).is_err());
        }
        assert_eq!(
            record(CLIPBOARD_SERVICE, CLIPBOARD_GET, &3_u32.to_le_bytes()).unwrap(),
            Some(ControlRecord::ClipboardGet { request_id: 3 })
        );
    }

    #[test]
    fn reads_terminal_requests() {
        let with = |bytes: &[u8]| {
            let mut payload = 9_u32.to_le_bytes().to_vec();
            payload.extend_from_slice(bytes);
            payload
        };
        assert_eq!(
            record(TERMINAL_SERVICE, TERMINAL_OPEN, &with(&[0, 0, 0, 0])).unwrap(),
            Some(ControlRecord::TerminalOpen {
                session_id: 9,
                size: TerminalSize { rows: 0, cols: 0 },
            })
        );
        assert_eq!(
            record(TERMINAL_SERVICE, TERMINAL_INPUT, &with(b"ls\r")).unwrap(),
            Some(ControlRecord::TerminalInput {
                session_id: 9,
                data: b"ls\r".to_vec(),
            })
        );
        assert_eq!(
            record(TERMINAL_SERVICE, TERMINAL_RESIZE, &with(&[40, 0, 132, 0])).unwrap(),
            Some(ControlRecord::TerminalResize {
                session_id: 9,
                size: TerminalSize {
                    rows: 40,
                    cols: 132
                },
            })
        );
        assert_eq!(
            record(TERMINAL_SERVICE, TERMINAL_CLOSE, &with(&[])).unwrap(),
            Some(ControlRecord::TerminalClose { session_id: 9 })
        );
        assert_eq!(
            record(TERMINAL_SERVICE, TERMINAL_CREDIT, &with(&[0, 64, 0, 0])).unwrap(),
            Some(ControlRecord::TerminalCredit {
                session_id: 9,
                bytes: 16384
            })
        );
        // A kind this sender does not know is skipped, whatever it carries.
        assert_eq!(record(TERMINAL_SERVICE, 99, &[]).unwrap(), None);

        assert!(record(TERMINAL_SERVICE, TERMINAL_OPEN, &[1, 2]).is_err());
        assert!(record(TERMINAL_SERVICE, TERMINAL_OPEN, &[0; 8]).is_err());
        assert!(record(TERMINAL_SERVICE, TERMINAL_INPUT, &with(&[])).is_err());
        assert!(record(TERMINAL_SERVICE, TERMINAL_RESIZE, &with(&[0; 4])).is_err());
        assert!(record(TERMINAL_SERVICE, TERMINAL_CLOSE, &with(&[0; 4])).is_err());
        assert!(record(TERMINAL_SERVICE, TERMINAL_CREDIT, &with(&[0; 2])).is_err());
        assert!(record(TERMINAL_SERVICE, TERMINAL_CREDIT, &with(&[0; 5])).is_err());
    }

    #[test]
    fn reads_file_drop() {
        let mut payload = 2_u32.to_le_bytes().to_vec();
        for (id, name) in [(7_u32, "a.txt"), (8, "résumé.pdf")] {
            payload.extend_from_slice(&id.to_le_bytes());
            payload.extend_from_slice(&1234_u64.to_le_bytes());
            payload.extend_from_slice(&(name.len() as u16).to_le_bytes());
            payload.extend_from_slice(name.as_bytes());
        }
        let file = |transfer_id, name: &str| DroppedFile {
            transfer_id,
            size: 1234,
            name: name.to_owned(),
        };
        assert_eq!(
            file_record(FILE_DROP, &payload).unwrap(),
            Some(FileRecord::Drop {
                files: vec![file(7, "a.txt"), file(8, "résumé.pdf")],
            })
        );
        assert!(file_record(FILE_DROP, &payload[..payload.len() - 1]).is_err());
        let mut trailing = payload.clone();
        trailing.push(0);
        assert!(file_record(FILE_DROP, &trailing).is_err());
        let mut escaped = payload.clone();
        let at = escaped.len() - "résumé.pdf".len();
        escaped[at] = b'/';
        assert!(file_record(FILE_DROP, &escaped).is_err());
    }

    #[test]
    fn reads_file_chunk_and_cancel() {
        let mut payload = 9_u32.to_le_bytes().to_vec();
        payload.extend_from_slice(&65536_u64.to_le_bytes());
        payload.extend_from_slice(b"data");
        assert_eq!(
            file_record(FILE_CHUNK, &payload).unwrap(),
            Some(FileRecord::Chunk {
                transfer_id: 9,
                offset: 65536,
                data: b"data".to_vec(),
            })
        );
        assert!(file_record(FILE_CHUNK, &payload[..11]).is_err());
        assert_eq!(
            file_record(FILE_CANCEL, &9_u32.to_le_bytes()).unwrap(),
            Some(FileRecord::Cancel { transfer_id: 9 })
        );
        assert!(file_record(FILE_CANCEL, &payload).is_err());
        assert_eq!(file_record(99, &[]).unwrap(), None);
    }

    #[test]
    fn validates_file_names() {
        assert!(valid_file_name("report.pdf"));
        assert!(valid_file_name(".hidden"));
        for bad in ["", ".", "..", "a/b", "a\\b", "tab\tname"] {
            assert!(!valid_file_name(bad), "{bad:?} accepted");
        }
    }

    #[test]
    fn ready_search_skips_an_earlier_session_and_partial_records() {
        let token = [7; 16];
        let ready = session_ready(&token);
        let mut stale = ready;
        stale[27] = 8;
        assert_eq!(ready_offset(&stale, &token), None);
        let mut stream = vec![0xff; 13];
        stream.extend_from_slice(&stale);
        let offset = stream.len();
        stream.extend_from_slice(&ready);
        assert_eq!(ready_offset(&stream, &token), Some(offset));
        assert_eq!(ready_offset(&ready[..READY_SEARCH_KEEP], &token), None);
    }

    #[test]
    fn reset_status_requires_magic_phase_and_token() {
        let mut status = [0_u8; 24];
        status[..4].copy_from_slice(b"JKV5");
        status[4] = 1;
        status[8..].fill(7);
        assert_eq!(reset_status(&status).unwrap(), (1, [7; 16]));
        assert!(reset_status(&status[..23]).is_err());
        status[4] = 9;
        assert!(reset_status(&status).is_err());
        status[4] = 1;
        status[8..].fill(0);
        assert!(reset_status(&status).is_err());
    }
}
