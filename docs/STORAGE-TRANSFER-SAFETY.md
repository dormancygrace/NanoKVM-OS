# Image transfer safety

Image ownership, transfer limits, restart cleanup and read-only ISO mounts from
the browser, HTTP(S) and SMB. Upload/download hardening is based on the design
of [sipeed/NanoKVM#957](https://github.com/sipeed/NanoKVM/pull/957).

## Image ownership

Deletion and publication of a replacement image check every LUN of the storage
function and the persistent USB disk markers. They refuse an unreadable state,
case aliases and hard links to an attached image. The check and filesystem
mutation share the HID lock with USB composition changes and local, remote and
network-boot media transitions. Long downloads do not hold that lock; the final
destination is checked again when the completed file is published.

The separate FAT32 user disk retains its own exclusive mount/transfer lock.
NanoKVM does not export the raw data partition or add live browsing of a
filesystem owned by the connected computer. Root shell scripts that directly
modify configfs must still coordinate with the application.

## File page

The page Files works on `/data` and, on a NanoKVM Pro that runs from its eMMC, on
the memory card in the slot ([SD card](../soc/ax630c/sd-card.md#a-card-for-files)).

- An upload or a copy is written to the hidden folder `.nanokvm-uploads` of the
  volume it goes to and gets its name by a rename that replaces nothing. The next
  upload or copy removes what a crash or a power cut left there.
- Copying, moving and deleting several files and folders is one job on the
  NanoKVM, which goes on when the page is closed. One job runs at a time.
- A move within a volume is a rename. A move between the volumes copies and syncs
  a file or a folder, publishes it, and only then removes what it copied: a file
  that is still the one it read or has the same bytes as the copy, and a folder
  that is still the same one and empty. Anything else stays where it was, and the
  page says so. exFAT and FAT do not number their folders, so the job keeps them
  open to know them again, up to half of the files the server may have open. The
  folders beyond that stay, empty.
- A job works on the card that the page showed. It keeps that card open until it
  ends, and never reaches another one that is put in meanwhile.
- A folder with more than 100,000 entries in it and below it, or whose names need
  more than 32 MiB of memory, is not copied or moved to the other volume. It can be
  deleted, unless its folders are nested more than 256 deep.
- An image in a virtual drive, and a folder with one below it, is not moved,
  renamed or deleted. The check and the change share the HID lock.
- Symbolic links are neither followed nor copied. Deleting removes the link.
- 16 MiB of the volume stay free.
- A shutdown waits for a running job up to 30 seconds and is then refused.

## Storage health

Settings, System, Device lists the disks of the NanoKVM: the SD card on the boards
with an SG2002, the eMMC and a memory card on a NanoKVM Pro.

- An eMMC reports the used part of its life in steps of 10 % and how many of its
  spare blocks are left. SD cards report neither, so nothing is shown for them.
- The speed test writes and reads 64 MiB in a file that has no name, so nothing is
  left behind after a crash of the server. After a power cut the 64 MiB may stay
  taken until the volume is checked. It needs 128 MiB of free space. Each half
  ends after 15 seconds on a slow card. The result is in Mbit/s.
- The check for errors reads every sector and writes nothing. It counts the areas of
  1 MiB that the disk reports as unreadable, and stops at 100 of them. Any other
  trouble ends the check with an error. While a memory card is checked it cannot
  be ejected, given to the computer, formatted or rewritten, and one that is
  ejected or that the computer has is not checked.
- Both tests run only on the disk that the page showed, never on a card that took
  its place. The speed test is offered where NanoKVM OS has a file system to write
  to, so not for the eMMC of a Pro that runs from its card.
- One test runs at a time. A shutdown or a restart does not wait for it to finish:
  it is stopped.

## Transfer limits and formats

Uploads, curl downloads and resumed downloads
reserve 128 MiB of the destination filesystem's available space. A resumed
download needs room for its remaining bytes, not the already stored prefix.
The limit also applies when HTTP does not announce Content-Length. The budget
is a snapshot, not a reservation against unrelated applications writing to the
same filesystem; filesystem write errors still abort the transfer.

Native transfers retain curl/OpenSSL, direct-to-file output without an optional
checksum, and the optimized SHA-256 path when verification is requested.
The curl streaming limit requires curl 8.4 or newer (the Alpine base supplies
a newer version). A browser request has an additional bounded allowance for
multipart headers. Rejected transfers do not publish a destination image.

Browser uploads accept .iso (ISO 9660 or UDF volume recognition descriptors)
and .img (nonempty raw images made of complete 512-byte sectors). Detection is
a format check, not a guarantee that an image boots on a particular computer.

### Compressed images

An upload or a URL whose name ends in .iso or .img and then .gz, .xz or .zst
(`openwrt.img.gz`) is unpacked as it arrives and saved under the name without
the last ending. Neither the packed file nor a second copy is written to the
card. The first bytes of the file tell which of the three formats it is.

- The 128 MiB reserve and the available space bound the unpacked size, whatever
  the file announces. The format check above runs on the unpacked image.
- The decoder may take half of the memory available when it starts, or up to
  66 MiB as long as 32 MiB remain available. The second rule admits what
  `xz -9` makes: it needs 65 MiB, as do the official Raspberry Pi OS images. For
  such an .xz (a window of more than 34 and up to 66 MiB) the video recorder
  gives up its oldest part when that is enough, unless the recording is kept.
  An .xz or .zst that asks for a larger window is refused before the memory is
  allocated. `xz -6` needs 9 MiB and `zstd -19` 8 MiB.
- A SHA-256 is that of the packed file, as projects publish it.
- A file that ends early or is damaged is refused. Data after the last gzip
  member is ignored, as gzip does (OpenWrt appends a signature there).
- A lost connection continues the download with a range request. A restart of
  the server does not continue it, since the decoder's state is gone.
- The decoder runs at nice 10 on the transfer's own thread.
- Cancel ends the unpacking at once. An upload can be cancelled until its answer,
  also when the browser has sent all of it. A closed page does the same as soon as
  the server sees its connection closed. The page names each upload, so a cancel
  that arrives late does not stop the transfer that came after it.

bzip2 and archives (.zip, .7z, .tar) are not unpacked.

## Restart cleanup

At service startup, cleanup examines only the data directory's immediate
children, removing regular files with the exact reserved numeric names
.nanokvm-upload-N and .nanokvm-download-N. It skips symbolic links,
directories, unrelated similarly named files and a partial download referenced
by valid resume metadata and with a valid partial size. Cleanup completes
before new transfers or automatic resumption start. In .nanokvm of the data
directory it removes .user-disk-N, what an interrupted creation of the USB file
disk left.

A crash can leave a checkpoint for automatic ETag/Range-validated resumption;
a completed failed or cancelled attempt cleans up its temporary file.
The resumable metadata remains runtime-only and does not survive a reboot.

## BitTorrent downloads

The image downloader also takes a magnet link (in the URL field) or a .torrent file (in the file box). The server
runs `nkos-torrent`, a helper on Transmission's libtransmission, as a child process like curl: at nice 10, killed
with the server, and gone when the download ends. A torrent that crashes the engine does not take the server down.

- Image data reaches the card only after the selection and space checks. A magnet link's metadata arrives in a session of its own on the
  tmpfs (`/run/nanokvm-torrent`); the helper keeps a copy of it in memory, closes that session and opens the
  download, paused, from the copy. The images are the torrent's .iso files and its .img files of whole 512-byte
  sectors, empty ones left out. With one, it is taken; with several, the status lists them (index, path, size)
  and the download waits until the web (`/api/download/torrent/select`, by index) chooses one or more. Two chosen
  images cannot share a name, ignoring case as exFAT does, since each keeps its file name in the image directory.
- Each chosen image's name is checked, and that no drive uses it, and the free space against the same 128 MiB
  reserve. A piece that spans the edge of a chosen file is written whole, so the files not chosen get their part
  of it. The helper reads and writes those files only on tmpfs. This keeps a skipped file separate even if its
  name differs from a chosen one only by case. Before downloading, the server checks that tmpfs has room for
  every page touched by the shared pieces. Only then does the
  helper download the chosen files.
- The pieces come in order: the helper asks peers only for pieces within 16 MiB (at least two pieces) after the
  first one still missing, whatever else they have, so a file on exFAT is never extended far past its data. A
  peer that only has later pieces waits until the download gets there.
- Every piece is checked against the torrent's hash before it counts; each finished image is checked as an upload
  is (ISO 9660/UDF or whole 512-byte sectors), all of them before the first is renamed into place like a URL
  download. A SHA-256 given with the torrent allows one image to be chosen and is checked on it before it goes into
  place; a mismatch ends in `checksum_failed`. Partial files lie in the
  hidden `.nanokvm-torrent` directory of the data directory, which the image list skips and every end of a
  download, failed and cancelled ones included, removes.
- While it downloads, the device uploads at most 100 KB/s to its peers, which expect it, and it stops at
  completion: nothing is seeded afterwards. Downloading by BitTorrent makes the device's public address known to
  the torrent's peers, trackers and the DHT.
- No port is opened on the router (UPnP and NAT-PMP are off) and the firewall is unchanged: peers the device
  contacts serve it; incoming connections arrive only where the network already lets them in. Files are written
  without preallocation (the card may be exFAT).
- After a server restart or device reboot, the downloader restores the selected files and optional SHA-256
  from a private checkpoint in `/var/lib/nanokvm-torrent`. Transmission verifies the pieces on disk before
  contacting peers for missing data. An incomplete or corrupt piece is downloaded again, including a boundary
  piece whose skipped bytes were on tmpfs. If the helper exits unexpectedly, the next server start retries
  with the saved selection and data. A current HTTP download takes precedence on a server restart. Cancelling
  a running torrent or failing its checksum discards the checkpoint and partial files.

## Browser-mounted ISO reads

Browser media remains read-only and validates the response ID, exact payload
length and image bounds. The server reads the four-byte ID separately, then
receives the payload into a reusable 64-byte-aligned buffer. The NBD worker
finishes writing that reply before the buffer can be reused. Unsolicited
WebSocket data cannot overwrite a reply owned by NBD.

After two consecutive sequential transitions with requests of at least 64 KiB,
the server reads ahead in two 1 MiB blocks, starting at the first unread byte. This bounds active payload buffers to
approximately 3 MiB per session, including the direct/cross-block output buffer.
The two buffers are retained and reused across later sequential streams.
The final block is shortened at the image boundary. Small isolated reads use
the exact requested length; a seek outside the current window drains its one
outstanding browser response and returns to direct reads.

Read-ahead improves sustained ISO transfers but can add latency to a seek while
a block is already in flight. The current browser protocol cannot cancel that
response without closing the session. A single 15-second NBD read budget covers
both draining the old response and receiving the replacement; expiry closes the
session, staying below the kernel's 20-second NBD timeout. Browser disconnect and access revocation
still close the socket, interrupt pending reads and tear down the NBD device.

Ethernet uses [software interrupt coalescing](ETHERNET-RX-BATCHING.md) on the
whole physical interface; it is separate from browser buffering and seeking.

## HTTP(S)-mounted ISO reads

In **Images → From URL**, enter a direct HTTP or HTTPS URL to an immutable ISO
and, optionally, HTTP Basic credentials. Enable the USB virtual disk first and
eject any other image. The server must support byte-range GETs: the device
probes a real 2 KiB range and requires an exact `206 Content-Range` response.
Neither HEAD nor an `Accept-Ranges` header alone is sufficient. Every read
checks the range, total size and body length; compressed responses are rejected.
The existing optical size/alignment limits apply, including the kernel's DVD
capability check. This source presents a read-only CD/DVD, not a writable disk.

The device fetches blocks on demand. It retains at most 2 MiB of image data in
RAM, reusing the same two buffers; after two sequential transitions of at least
64 KiB it fetches the following block of up to 1 MiB in the background while
the current one is read. A seek discards that block. There is no image file, persistent cache
or full-image download on the SD card. Network availability and latency remain
part of each uncached read. Each request, including its response body, has a
8-second timeout; disconnect cancels an outstanding request immediately.

Use a stable, unchanging object for the entire mount. A strong ETag is pinned
with `If-Match`; otherwise a valid Last-Modified timestamp is pinned with
`If-Unmodified-Since`. A changed or missing pinned validator or a changed total
size fails the session. Without a usable validator, same-size content changes
cannot be detected. Cached blocks are not revalidated on every access.

HTTPS validates the server certificate. Redirects are bounded, cannot downgrade
HTTPS to HTTP, and do not forward Basic credentials to another origin. URLs
with embedded credentials are rejected; use the separate fields. URL queries
and credentials remain in process memory and are omitted from media status,
source error messages and request-error console diagnostics. HTTP itself does
not encrypt credentials or image data. LAN servers are supported; the device
itself (loopback and its own interface addresses) and link-local addresses
are not, for the URL and every redirect, checked after name resolution. Only an authenticated administrator
can create or disconnect a mount.

The HTTP session belongs to the device and survives closing the page, signing
out, or closing the browser. Disconnect it from **Images** when finished.
Restarting the server/device, disabling USB storage, ejecting the medium, or a
source read failure ends the session. A failed source is detached and its error
appears in media status; there is no automatic reconnection to possibly changed
content. Startup cleanup only ejects a stale NBD backing when both its ownership
lock and kernel PID show that it is unused. Local images, browser ISO, HTTP ISO
and network boot share one exclusive virtual medium.

URL sources support HTTP(S) and SMB2/3. FTP, SFTP and remote NBD URLs are not supported.
The source interface separates block reads from the common local NBD/USB
lifecycle, while browser media keeps its own WebSocket buffering and prefetch.

### HTTP failures, trust and redirects

A read makes at most two attempts, each capped at eight seconds, within one
16-second budget below the kernel NBD timeout. Timeouts, interrupted connections
and HTTP 5xx responses are retried once on a fresh connection. Authentication,
missing files, changed validators, invalid ranges and oversized responses fail
with specific errors; an interrupted short body can use the one retry. Slow links must deliver an adaptive block of up to 1 MiB
within one attempt; retries do not remove this per-attempt limit.

The original URL is retained in memory. If a resolved signed target expires
(HTTP 401, 403 or 410), it can be resolved again once within that same budget.
The new target must match the pinned size and ETag or Last-Modified validator.
Without a validator, an expired target requires disconnecting and reconnecting.
Credentials remain limited to the original origin and redirects never send a
Referer or downgrade HTTPS to HTTP.

HTTPS uses the device's system CA trust store. For a private CA, install its
root certificate in the Alpine system trust store before connecting; an
untrusted/self-signed server is rejected. Certificate verification cannot be
disabled here. HTTP Basic credentials sent over plain HTTP are not encrypted;
use HTTPS when authentication is required.

HTTPS first offers TLS 1.2 with only the ChaCha20-Poly1305 suites, which cost
the C906 noticeably less CPU per MiB than AES-GCM; a TLS 1.3 server would pick
its own cipher. A server that cannot do TLS 1.2 with ChaCha20 gets curl's default
TLS settings after the first failed handshake.

## SMB-mounted ISO reads

In **Images → From URL**, enter `smb://server/share/path/image.iso`, a username,
password and, if needed, a separate domain. A nonstandard TCP port is supported:
`smb://server:1445/share/image.iso`. Do not embed credentials in the URL. The
server opens only that file for reading. The same optical size limits and
device-owned lifetime described above apply.

SMB is built into the main server using the Linux CIFS client. `CONFIG_CIFS=m`
ships the module without loading it at boot; the first SMB connection loads it
on demand. There is no Samba server, plugin, `mount.cifs` or persistent mountpoint.
The detached share mount is read-only, noexec, nodev and nosuid; symlinks and
paths escaping the share are rejected. Disconnect releases the file and mount.
As with NBD, the module may remain loaded after use; other users are not forcibly
disconnected or unloaded.

The client negotiates SMB2.1 or SMB3 with NTLMv2 and requires message signing.
Shares requiring SMB3 encryption are supported; signing alone does not encrypt
the image. SMB1/2.0, guest/anonymous access, Kerberos and DFS referrals are not
supported. Credentials pass through a private inherited socket and separate
kernel `fsconfig` values, never command arguments, settings or credential files.
API status and error messages exclude credentials and the remote address.

Kernel SMB3 signing and encryption use the Linux Crypto API. On SG2002, the
`nanokvm-gcm-aes` driver accelerates AES-CTR and overlaps it with the optimized
CPU GHASH. The `nanokvm-ccm-aes` driver accelerates both CBC-MAC and CTR, using
the same shared engine in chunks of at most 4 KiB. The `nanokvm-cmac-aes`
driver accelerates AES-CMAC signing, including subkey derivation and CBC-MAC.
All three honor the existing hardware-AES setting and software fallback.
Each CIFS signature calculation owns its transform and key; failed verification
rejects both read data and compound metadata responses. SMB2.1 uses the
standard kernel HMAC signing. CMAC messages shorter than 320 bytes (all header
vectors and payload) are signed by the synchronous CPU provider; longer ones use
the highest-priority provider, normally `nanokvm-cmac-aes`, with software
available when hardware AES is disabled.

For SMB 3.1.1 encryption the SG2002 offers AES-128-CCM alone (module parameter
`ccm_only`), because a server would otherwise pick GCM by its own preference,
and the engine runs all of CCM while GCM leaves GHASH to the CPU. A server with
CCM disabled takes none of the offered
ciphers, and a share that requires encryption then refuses the mount with the
status of a wrong password; the kernel records the refused offer in
`ccm_refused`, and only then does the reader mount once more with the upstream
offer (GCM first). A wrong password is not tried twice.

The Pro (`smb_ccm` in `soc/ax630c/server/chip.hpp`) makes the upstream offer at
once. It lists GCM first and lets the server choose between GCM and CCM.
The Pro's CPU reads an encrypted share at 35 MB/s with AES-128-GCM and at
23 MB/s with AES-128-CCM.

Keep the ISO unchanged for the whole session. File size and modification time
are checked before each uncached read with kernel caching disabled
(`cache=none,actimeo=0`); changes preserving both values cannot be detected.
Cached blocks are not revalidated. Sequential reads fetch the following block
of up to 1 MiB in the background; at most 2 MiB of image data is held in RAM.
No image data is cached on the SD card.

An isolated reader process owns kernel filesystem calls. Opening and each
uncached read have a 10-second deadline. Disconnect closes IPC and the owned TCP relay, then kills the
reader. The relay leaves SMB and cryptography in CIFS and uses Linux splice
for forwarding; closing it also interrupts kernel read/close requests.
A new reader waits for the previous one to be reaped, so repeated connection
attempts cannot accumulate stuck processes. Errors detach the medium.

## Expected throughput

Over 100 Mbit/s Ethernet, sequential reads from an HTTP server in the LAN reach
about 10 MiB/s. With hardware AES enabled, SMB reads reach about 8.5 MiB/s with signing and about 8 MiB/s
with CCM encryption; a share that forces GCM is slower, about 7 MiB/s. Server
latency, video load and the access pattern lower actual USB throughput; random
reads gain nothing from the background fetch.
