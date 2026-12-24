//! The concealed-content check on Linux. Password managers such as
//! KeePassXC offer the type `x-kde-passwordManagerHint` next to the text of
//! a secret, on X11 and on Wayland. On X11 the check reads only the list of
//! types, and arboard reads the text. On Wayland the check also reads the
//! text, from the seat whose types it checked: wl-clipboard-rs picks an
//! unspecified seat anew for each call, so with several seats a separate
//! read could see another clipboard.

use super::Checked;
use std::{
    error::Error,
    io::Read,
    os::unix::ffi::OsStrExt,
    path::{Path, PathBuf},
    sync::{
        atomic::{AtomicU64, Ordering},
        Once,
    },
    thread,
    time::{Duration, Instant},
};
use wayland_client::{
    protocol::{wl_registry, wl_seat},
    Dispatch, QueueHandle,
};
use wl_clipboard_rs::{
    copy,
    paste::{self, ClipboardType, Seat},
    utils,
    watch::{self, Watcher},
};
use x11rb::{
    connection::Connection,
    protocol::{
        xfixes::{ConnectionExt as _, SelectionEventMask},
        xproto::{
            AtomEnum, ConnectionExt, CreateWindowAux, EventMask, PropMode, SelectionNotifyEvent,
            SelectionRequestEvent, WindowClass, SELECTION_NOTIFY_EVENT,
        },
        Event,
    },
    rust_connection::RustConnection,
    wrapper::ConnectionExt as _,
    COPY_DEPTH_FROM_PARENT, COPY_FROM_PARENT, CURRENT_TIME, NONE,
};

const HINT: &str = "x-kde-passwordManagerHint";

/// How long the X11 clipboard owner has to list its types.
const TARGETS_TIMEOUT: Duration = Duration::from_millis(1000);

/// The Wayland read takes one more character from the clipboard's owner than
/// its limit, so that the caller sees that it cut the text.
const ONE_MORE: usize = 4;

/// Asks the backend that arboard reads from, chosen as arboard chooses it:
/// Wayland data control when wl-clipboard-rs's check of the compositor
/// succeeds, and X11 (Xwayland on GNOME) when it fails, also for a
/// compositor without seats.
pub fn concealed(limit: usize) -> Result<Checked, Box<dyn Error>> {
    if std::env::var_os("WAYLAND_DISPLAY").is_some()
        && utils::is_primary_selection_supported().is_ok()
    {
        return wayland_check(limit);
    }
    Ok(if x11_offers(HINT)? {
        Checked::Secret
    } else {
        Checked::Clear
    })
}

/// Whether arboard may ask for copied files. X11 programs exist that answer
/// a request for any type with their text (xclip), so their list is asked
/// first; on Wayland arboard does that itself.
pub fn offers_files() -> bool {
    if std::env::var_os("WAYLAND_DISPLAY").is_some()
        && utils::is_primary_selection_supported().is_ok()
    {
        return true;
    }
    x11_offers("text/uri-list").unwrap_or(false)
}

/// Whether the backend that arboard opens now has a primary selection.
/// arboard takes Wayland data control when the compositor has it, and
/// otherwise X11, which always has a primary selection. The check waits
/// for the compositor without a time limit, so only the clipboard worker
/// calls it.
pub fn primary_supported() -> bool {
    if std::env::var_os("WAYLAND_DISPLAY").is_none() {
        return true;
    }
    match utils::is_primary_selection_supported() {
        Ok(supported) => supported,
        // No data control, so arboard took X11.
        Err(utils::PrimarySelectionCheckError::MissingProtocol) => true,
        // Any other failure does not say which backend arboard took. A
        // wrong "yes" makes each paste fail, a wrong "no" only keeps the
        // KVM on its own paste shortcut.
        Err(_) => false,
    }
}

/// Checks the types of one seat's clipboard and, when it holds no secret,
/// reads its text from the same seat.
fn wayland_check(limit: usize) -> Result<Checked, Box<dyn Error>> {
    let seats = seats()?;
    let seat = match chosen_seat(&seats)? {
        Some(name) => Seat::Specific(name),
        None => Seat::Unspecified,
    };
    match paste::get_mime_types(ClipboardType::Regular, seat) {
        Ok(types) if types.contains(HINT) => return Ok(Checked::Secret),
        Ok(_) => {}
        Err(paste::Error::ClipboardEmpty) => return Ok(Checked::Read(None)),
        Err(err) => return Err(err.into()),
    }
    match paste::get_contents(ClipboardType::Regular, seat, paste::MimeType::Text) {
        Ok((pipe, _)) => Ok(Checked::Read(Some(read_text(pipe, limit + ONE_MORE)?))),
        Err(paste::Error::ClipboardEmpty | paste::Error::NoMimeType) => Ok(Checked::Read(None)),
        Err(err) => Err(err.into()),
    }
}

/// Reads the text that the clipboard's owner writes, up to `limit` bytes. An
/// owner can write without end.
fn read_text(pipe: impl Read, limit: usize) -> Result<String, Box<dyn Error>> {
    let mut bytes = Vec::new();
    pipe.take(limit as u64).read_to_end(&mut bytes)?;
    let cut = bytes.len() == limit;
    match String::from_utf8(bytes) {
        // The limit can fall inside the last character.
        Err(error) if cut && error.utf8_error().error_len().is_none() => {
            let end = error.utf8_error().valid_up_to();
            let mut bytes = error.into_bytes();
            bytes.truncate(end);
            Ok(String::from_utf8(bytes)?)
        }
        text => Ok(text?),
    }
}

/// The compositor's seats: how many there are, and the names of those that
/// sent one, sorted.
#[derive(Default)]
struct Seats {
    count: usize,
    names: Vec<String>,
}

/// The seat to check and read: none to name when there is one seat or
/// none, else the first name in sorted order, so that every request picks
/// the same seat. Several seats of which one has no name cannot be told
/// apart, which is an error.
fn chosen_seat(seats: &Seats) -> Result<Option<&str>, Box<dyn Error>> {
    if seats.count <= 1 {
        return Ok(None);
    }
    if seats.names.len() < seats.count {
        return Err(format!(
            "{} seats, of which only {} have a name",
            seats.count,
            seats.names.len()
        )
        .into());
    }
    Ok(seats.names.first().map(String::as_str))
}

fn seats() -> Result<Seats, Box<dyn Error>> {
    let connection = wayland_client::Connection::connect_to_env()?;
    let mut queue = connection.new_event_queue();
    connection.display().get_registry(&queue.handle(), ());
    let mut seats = Seats::default();
    // The first round trip lists the globals, the second the seat names.
    queue.roundtrip(&mut seats)?;
    queue.roundtrip(&mut seats)?;
    seats.names.sort();
    Ok(seats)
}

impl Dispatch<wl_registry::WlRegistry, ()> for Seats {
    fn event(
        seats: &mut Self,
        registry: &wl_registry::WlRegistry,
        event: wl_registry::Event,
        _: &(),
        _: &wayland_client::Connection,
        queue: &QueueHandle<Self>,
    ) {
        if let wl_registry::Event::Global {
            name,
            interface,
            version,
        } = event
        {
            if interface == "wl_seat" {
                seats.count += 1;
                // Seats report their name from version 2 on.
                if version >= 2 {
                    registry.bind::<wl_seat::WlSeat, _, _>(name, 2, queue, ());
                }
            }
        }
    }
}

impl Dispatch<wl_seat::WlSeat, ()> for Seats {
    fn event(
        seats: &mut Self,
        _: &wl_seat::WlSeat,
        event: wl_seat::Event,
        _: &(),
        _: &wayland_client::Connection,
        _: &QueueHandle<Self>,
    ) {
        if let wl_seat::Event::Name { name } = event {
            seats.names.push(name);
        }
    }
}

/// A connection with a window that is never shown.
fn x11_window() -> Result<(RustConnection, u32), Box<dyn Error>> {
    let (conn, screen) = RustConnection::connect(None)?;
    let window = conn.generate_id()?;
    let root = conn.setup().roots[screen].root;
    conn.create_window(
        COPY_DEPTH_FROM_PARENT,
        window,
        root,
        0,
        0,
        1,
        1,
        0,
        WindowClass::INPUT_OUTPUT,
        COPY_FROM_PARENT,
        &CreateWindowAux::new(),
    )?;
    Ok((conn, window))
}

/// Converts the CLIPBOARD selection to TARGETS, which yields the owner's
/// list of types as atoms.
fn x11_offers(name: &str) -> Result<bool, Box<dyn Error>> {
    let (conn, window) = x11_window()?;
    let clipboard = conn.intern_atom(false, b"CLIPBOARD")?.reply()?.atom;
    if conn.get_selection_owner(clipboard)?.reply()?.owner == NONE {
        return Ok(false);
    }
    let targets = conn.intern_atom(false, b"TARGETS")?.reply()?.atom;
    conn.convert_selection(window, clipboard, targets, targets, CURRENT_TIME)?;
    conn.flush()?;
    if !owner_answered(&conn)? {
        return Ok(false);
    }
    // The owner interns each type it lists, so a hint atom that does not
    // exist after the answer is not in the list.
    let hint = conn.intern_atom(true, name.as_bytes())?.reply()?.atom;
    if hint == NONE {
        return Ok(false);
    }
    let list = conn
        .get_property(true, window, targets, AtomEnum::ANY, 0, 4096)?
        .reply()?;
    let mut atoms = list.value32().into_iter().flatten();
    Ok(atoms.any(|atom| atom == hint))
}

/// Waits for the owner's SelectionNotify. False when the owner refuses to
/// list its types.
fn owner_answered(conn: &RustConnection) -> Result<bool, Box<dyn Error>> {
    let deadline = Instant::now() + TARGETS_TIMEOUT;
    loop {
        match conn.poll_for_event()? {
            Some(Event::SelectionNotify(event)) => return Ok(event.property != NONE),
            Some(_) => {}
            None if Instant::now() < deadline => thread::sleep(Duration::from_millis(5)),
            None => return Err("the clipboard owner did not list its types".into()),
        }
    }
}

/// What file managers offer for copied files: the common type, which the
/// new ones take, and the one that Thunar, Nemo and Caja take.
fn file_types(files: &[PathBuf]) -> [(&'static str, String); 2] {
    let list: Vec<String> = files.iter().map(|file| file_uri(file)).collect();
    [
        ("text/uri-list", list.join("\r\n") + "\r\n"),
        (
            "x-special/gnome-copied-files",
            format!("copy\n{}", list.join("\n")),
        ),
    ]
}

fn file_uri(file: &Path) -> String {
    let mut uri = String::from("file://");
    for &byte in file.as_os_str().as_bytes() {
        if byte.is_ascii_alphanumeric() || b"/-._~".contains(&byte) {
            uri.push(byte.into());
        } else {
            uri.push_str(&format!("%{byte:02X}"));
        }
    }
    uri
}

/// Offers the files on the backend that arboard uses: Wayland data control
/// where the compositor has it, and X11 otherwise.
pub fn place_files(files: &[PathBuf]) -> Result<(), Box<dyn Error>> {
    let types = file_types(files);
    if std::env::var_os("WAYLAND_DISPLAY").is_some() {
        let sources = types
            .iter()
            .map(|(name, data)| copy::MimeSource {
                source: copy::Source::Bytes(data.as_bytes().into()),
                mime_type: copy::MimeType::Specific((*name).into()),
            })
            .collect();
        match copy::Options::new().copy_multi(sources) {
            Err(copy::Error::MissingProtocol { .. }) => {}
            result => return Ok(result?),
        }
    }
    let selection = X11Files::offer(types)?;
    thread::Builder::new()
        .name("clipboard-files".into())
        .spawn(move || {
            if let Err(error) = selection.serve() {
                eprintln!("nanokvm-agent: the copied files are no longer offered: {error}");
            }
        })?;
    Ok(())
}

/// The X11 selection with copied files. arboard offers one type only.
struct X11Files {
    conn: RustConnection,
    window: u32,
    clipboard: u32,
    targets: u32,
    /// Each type as an atom, and its data.
    types: Vec<(u32, String)>,
}

impl X11Files {
    fn offer(types: [(&str, String); 2]) -> Result<Self, Box<dyn Error>> {
        let (conn, window) = x11_window()?;
        let atom = |name: &str| -> Result<u32, Box<dyn Error>> {
            Ok(conn.intern_atom(false, name.as_bytes())?.reply()?.atom)
        };
        let (clipboard, targets) = (atom("CLIPBOARD")?, atom("TARGETS")?);
        let types = types
            .into_iter()
            .map(|(name, data)| Ok((atom(name)?, data)))
            .collect::<Result<_, Box<dyn Error>>>()?;
        conn.set_selection_owner(window, clipboard, CURRENT_TIME)?;
        if conn.get_selection_owner(clipboard)?.reply()?.owner != window {
            return Err("another program holds the clipboard".into());
        }
        Ok(Self {
            conn,
            window,
            clipboard,
            targets,
            types,
        })
    }

    /// Answers until another program takes the selection.
    fn serve(&self) -> Result<(), Box<dyn Error>> {
        loop {
            match self.conn.wait_for_event()? {
                Event::SelectionRequest(request) => self.answer(&request)?,
                Event::SelectionClear(event) if event.selection == self.clipboard => {
                    self.conn.destroy_window(self.window)?;
                    return Ok(());
                }
                _ => {}
            }
        }
    }

    fn answer(&self, request: &SelectionRequestEvent) -> Result<(), Box<dyn Error>> {
        // An old client names no property and means the target's.
        let property = if request.property == NONE {
            request.target
        } else {
            request.property
        };
        let data = self.types.iter().find(|(atom, _)| *atom == request.target);
        let written = if request.target == self.targets {
            let mut list = vec![self.targets];
            list.extend(self.types.iter().map(|(atom, _)| *atom));
            self.conn.change_property32(
                PropMode::REPLACE,
                request.requestor,
                property,
                AtomEnum::ATOM,
                &list,
            )?;
            true
        } else if let Some((atom, data)) = data {
            self.conn.change_property8(
                PropMode::REPLACE,
                request.requestor,
                property,
                *atom,
                data.as_bytes(),
            )?;
            true
        } else {
            false
        };
        let notify = SelectionNotifyEvent {
            response_type: SELECTION_NOTIFY_EVENT,
            sequence: 0,
            time: request.time,
            requestor: request.requestor,
            selection: request.selection,
            target: request.target,
            property: if written { property } else { NONE },
        };
        self.conn
            .send_event(false, request.requestor, EventMask::NO_EVENT, notify)?;
        self.conn.flush()?;
        Ok(())
    }
}

/// How often the clipboard got another owner or content, since the first
/// call. A thread counts.
pub fn changes() -> u64 {
    /// A compositor that is starting, or restarts.
    const RETRY: Duration = Duration::from_secs(10);
    static COUNT: AtomicU64 = AtomicU64::new(0);
    static COUNTER: Once = Once::new();
    COUNTER.call_once(|| {
        thread::spawn(|| loop {
            // Ends only with the connection.
            let _ = count_changes(&COUNT);
            thread::sleep(RETRY);
        });
    });
    COUNT.load(Ordering::Relaxed)
}

fn count_changes(count: &AtomicU64) -> Result<(), Box<dyn Error>> {
    if std::env::var_os("WAYLAND_DISPLAY").is_some() {
        if let Ok(mut watcher) = Watcher::new(watch::ClipboardType::Regular, Seat::Unspecified) {
            // The first event is what the clipboard has already.
            let mut first = true;
            while watcher.next_event()?.is_some() {
                if !std::mem::take(&mut first) {
                    count.fetch_add(1, Ordering::Relaxed);
                }
            }
            return Ok(());
        }
    }
    let (conn, window) = x11_window()?;
    conn.xfixes_query_version(5, 0)?.reply()?;
    let clipboard = conn.intern_atom(false, b"CLIPBOARD")?.reply()?.atom;
    conn.xfixes_select_selection_input(window, clipboard, SelectionEventMask::SET_SELECTION_OWNER)?;
    conn.flush()?;
    loop {
        if let Event::XfixesSelectionNotify(_) = conn.wait_for_event()? {
            count.fetch_add(1, Ordering::Relaxed);
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::protocol::CLIPBOARD_MAX_TEXT;

    const READ_LIMIT: usize = CLIPBOARD_MAX_TEXT + ONE_MORE;

    #[test]
    fn copied_files_have_escaped_addresses() {
        let [(_, list), (_, gnome)] = file_types(&["/tmp/a b.txt".into(), "/tmp/50%/é#1".into()]);
        assert_eq!(
            list,
            "file:///tmp/a%20b.txt\r\nfile:///tmp/50%25/%C3%A9%231\r\n"
        );
        assert_eq!(
            gnome,
            "copy\nfile:///tmp/a%20b.txt\nfile:///tmp/50%25/%C3%A9%231"
        );
    }

    fn seats(count: usize, names: &[&str]) -> Seats {
        Seats {
            count,
            names: names.iter().map(|name| name.to_string()).collect(),
        }
    }

    #[test]
    fn the_read_stops_at_an_owner_that_writes_without_end() {
        let text = read_text(std::io::repeat(b'a'), READ_LIMIT).unwrap();
        assert_eq!(text.len(), READ_LIMIT);
        let (_, truncated) = super::super::truncate(text, CLIPBOARD_MAX_TEXT);
        assert!(truncated);
    }

    #[test]
    fn the_read_limit_keeps_whole_characters() {
        // The limit falls inside a three-byte character.
        let long = format!("a{}", "\u{20ac}".repeat(READ_LIMIT));
        let text = read_text(long.as_bytes(), READ_LIMIT).unwrap();
        assert_eq!(text.len(), READ_LIMIT - (READ_LIMIT - 1) % 3);
        assert!(long.starts_with(&text));
        assert!(text.len() > CLIPBOARD_MAX_TEXT);
    }

    #[test]
    fn text_below_the_limit_that_ends_inside_a_character_is_an_error() {
        assert!(read_text(b"cut \xe2\x82".as_slice(), READ_LIMIT).is_err());
    }

    #[test]
    fn one_seat_needs_no_name() {
        assert_eq!(chosen_seat(&seats(1, &[])).unwrap(), None);
        assert_eq!(chosen_seat(&seats(1, &["seat0"])).unwrap(), None);
    }

    #[test]
    fn several_seats_use_the_first_name() {
        assert_eq!(
            chosen_seat(&seats(2, &["seat0", "seat1"])).unwrap(),
            Some("seat0")
        );
    }

    #[test]
    fn several_seats_without_all_names_fail() {
        assert!(chosen_seat(&seats(2, &["seat1"])).is_err());
    }
}
