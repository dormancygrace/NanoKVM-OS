// Load for the execution profile of the RustDesk add-on (../README.md). SPDX-License-Identifier: AGPL-3.0-only
// Runs on the NanoKVM beside the daemon. It fakes the ID server (UDP and TCP 127.0.0.1:21116, a signed v0 key
// exchange with a test key: --server-key prints it), the relay (TCP 127.0.0.1:21117) and, in --dir, the app's
// control (HID), audio (Opus) and WebRTC bridge sockets: the daemon's admin_socket and audio_socket point at the
// fakes, and webrtc.sock is mounted over the app's in the daemon's own mount namespace. Nothing reaches USB.
// The video is the app's real HDMI stream. It is the controller of one session:
//   relay  - encrypted TCP through the relay, as a session by ID;
//   direct - plain TCP to 127.0.0.1:21118, as "Connect by address";
//   webrtc - the bridge's data stream after the WebRTC offer and answer.
// --audio asks for sound, --input moves the pointer every frame, clicks, scrolls and types. The measured window
// starts at the first key frame; with --pidfile the line RESULT also gives the daemon's CPU ticks in it.
#![allow(dead_code)]
#[path = "../../../src/frame_crypto.rs"]
mod frame_crypto;
#[path = "../../../src/framing.rs"]
mod framing;
#[path = "../../../src/protocol.rs"]
mod protocol;

use base64::{engine::general_purpose::STANDARD, Engine};
use crypto_box::{aead::Aead as _, Nonce as BoxNonce, PublicKey as BoxPublicKey, SalsaBox, SecretKey as BoxSecretKey};
use ed25519_dalek::{Signer, SigningKey};
use framing::{read_message, write_message, FrameReader, FrameWriter, SessionKey};
use prost::Message as _;
use protocol::*;
use rand::Rng as _;
use sha2::{Digest, Sha256};
use std::{net::SocketAddr, time::{Duration, Instant}};
use tokio::{
    io::{AsyncRead, AsyncReadExt, AsyncWrite, AsyncWriteExt},
    net::{TcpListener, TcpStream, UdpSocket, UnixListener, UnixStream},
    sync::mpsc,
};

const SIGNING_SEED: [u8; 32] = [9; 32];
#[derive(Clone, Copy, PartialEq, Debug)]
enum Mode { Relay, Direct, Webrtc }

fn ticks(pid: u32) -> (u64, u64) {
    let Ok(s) = std::fs::read_to_string(format!("/proc/{pid}/stat")) else { return (0, 0) };
    let rest = &s[s.rfind(')').unwrap() + 2..];
    let f: Vec<&str> = rest.split(' ').collect();
    (f[11].parse().unwrap(), f[12].parse().unwrap())
}
fn encode_addr(peer: SocketAddr) -> Vec<u8> {
    let ip = match peer.ip() { std::net::IpAddr::V4(v) => v.to_ipv6_mapped(), std::net::IpAddr::V6(v) => v };
    let mut a = ip.octets().to_vec();
    a.extend_from_slice(&peer.port().to_le_bytes());
    a
}
fn fp(seed: u8) -> String {
    (0..32).map(|i| format!("{:02X}", seed.wrapping_add(i))).collect::<Vec<_>>().join(":")
}
fn sdp_endpoint(kind: &str, fingerprint: &str) -> String {
    let sdp = format!("v=0\r\no=- 1 1 IN IP4 127.0.0.1\r\ns=-\r\na=fingerprint:sha-256 {fingerprint}\r\n");
    let json = serde_json::json!({"type": kind, "sdp": sdp, "ice_policy": "all"});
    format!("webrtc://{}", STANDARD.encode(serde_json::to_vec(&json).unwrap()))
}

// ---- fake sockets -------------------------------------------------------------------------------------------
async fn control_fake(path: String) {
    let _ = std::fs::remove_file(&path);
    let l = UnixListener::bind(&path).unwrap();
    loop {
        let Ok((mut s, _)) = l.accept().await else { return };
        tokio::spawn(async move {
            let mut hello = [0u8; 24];
            if s.read_exact(&mut hello).await.is_err() || &hello[..4] != b"OKHC" { return }
            let mut rec = [0u8; 64];
            loop {
                let Ok(n) = s.read_u8().await else { return };
                if n == 0 || n > 8 || s.read_exact(&mut rec[..8 * n as usize]).await.is_err() { return }
                if s.write_u8(0).await.is_err() { return }
            }
        });
    }
}
fn audio_header(available: bool, len: usize) -> [u8; 16] {
    let mut h = [0u8; 16];
    h[..4].copy_from_slice(b"OKAF");
    h[4] = 1;
    h[5] = available as u8;
    h[6] = if available { 2 } else { 0 };
    if available { h[8..12].copy_from_slice(&48000u32.to_be_bytes()); }
    h[12..14].copy_from_slice(&(len as u16).to_be_bytes());
    h
}
async fn audio_fake(path: String) {
    let _ = std::fs::remove_file(&path);
    let l = UnixListener::bind(&path).unwrap();
    loop {
        let Ok((s, _)) = l.accept().await else { return };
        tokio::spawn(async move {
            let mut s = tokio::io::BufReader::new(s);
            let mut line = String::new();
            if tokio::io::AsyncBufReadExt::read_line(&mut s, &mut line).await.is_err() { return }
            let mut s = s.into_inner();
            if s.write_all(&audio_header(true, 0)).await.is_err() { return }
            if !line.contains("opus") { return }
            // 20 ms Opus packets of a music-like size (stereo 48 kHz ~128 kbit/s: ~320 bytes).
            let mut tick = tokio::time::interval(Duration::from_millis(20));
            let mut n = 0u32;
            loop {
                tick.tick().await;
                n = n.wrapping_add(1);
                let len = 280 + (n % 80) as usize;
                let mut pkt = audio_header(true, len).to_vec();
                pkt.extend((0..len).map(|i| (i as u32 ^ n) as u8));
                if s.write_all(&pkt).await.is_err() { return }
            }
        });
    }
}
async fn read_rpc(s: &mut UnixStream) -> std::io::Result<serde_json::Value> {
    let n = s.read_u32_le().await? as usize;
    let mut d = vec![0; n];
    s.read_exact(&mut d).await?;
    serde_json::from_slice(&d).map_err(std::io::Error::other)
}
async fn write_rpc(s: &mut UnixStream, v: serde_json::Value) -> std::io::Result<()> {
    let d = serde_json::to_vec(&v).unwrap();
    s.write_u32_le(d.len() as u32).await?;
    s.write_all(&d).await
}
async fn webrtc_fake(path: String, data: mpsc::Sender<UnixStream>) {
    let _ = std::fs::remove_file(&path);
    let l = UnixListener::bind(&path).unwrap();
    let token: String = (0..64).map(|i| char::from(b"0123456789abcdef"[(i * 7) % 16])).collect();
    loop {
        let Ok((mut s, _)) = l.accept().await else { return };
        let data = data.clone();
        let token = token.clone();
        tokio::spawn(async move {
            let Ok(cmd) = read_rpc(&mut s).await else { return };
            match cmd["op"].as_str() {
                Some("offer") => {
                    let answer_fp = fp(0x40);
                    let _ = write_rpc(&mut s, serde_json::json!({"event":"answer","answer":sdp_endpoint("answer",&answer_fp),
                        "token":token,"fingerprint":format!("sha-256 {answer_fp}"),"session_key":format!("sha-256 {}", fp(0x10))})).await;
                    tokio::time::sleep(Duration::from_millis(50)).await;
                    let _ = write_rpc(&mut s, serde_json::json!({"event":"connected"})).await;
                    while read_rpc(&mut s).await.is_ok() {}
                }
                Some("attach") => {
                    if write_rpc(&mut s, serde_json::json!({"event":"ready"})).await.is_ok() { let _ = data.send(s).await; }
                }
                _ => {}
            }
        });
    }
}

// ---- controller session ---------------------------------------------------------------------------------
#[derive(Default, Debug)]
struct Stats { msgs: u64, frames: u64, keys: u64, bytes: u64, audio: u64, audio_bytes: u64, input: u64 }

async fn session<S: AsyncRead + AsyncWrite + Unpin + Send + 'static>(
    mut stream: S, handshake: Option<bool>, password: &str, audio: bool, input: bool, seconds: u64, pidfile: &str,
) -> (Stats, f64, (u64, u64), (u64, u64)) {
    // handshake: None = direct (plain), Some(true) = relay (secretbox session key), Some(false) = WebRTC (DTLS identity).
    let key = if let Some(secret_box) = handshake {
        let signed: Message = read_message(&mut stream).await.unwrap();
        let Some(message::Union::SignedId(signed)) = signed.union else { panic!("no SignedId") };
        let eph = IdPk::decode(&signed.id[64..]).unwrap();
        if !secret_box { assert!(!eph.dtls_fingerprint.is_empty(), "no DTLS fingerprint in SignedId"); }
        let mut sb = [0u8; 32];
        let mut kb = [0u8; 32];
        rand::rng().fill_bytes(&mut sb);
        rand::rng().fill_bytes(&mut kb);
        let secret = BoxSecretKey::from(sb);
        let remote: [u8; 32] = eph.pk.try_into().unwrap();
        let sealed = SalsaBox::new(&BoxPublicKey::from(remote), &secret).encrypt(BoxNonce::from_slice(&[0u8; 24]), kb.as_slice()).unwrap();
        write_message(&mut stream, &Message { union: Some(message::Union::PublicKey(PublicKey {
            asymmetric_value: secret.public_key().as_bytes().to_vec(), symmetric_value: sealed, kx_version: 0 })) }).await.unwrap();
        secret_box.then(|| SessionKey::new(kb))
    } else { None };
    let (r, w) = tokio::io::split(stream);
    let mut reader = FrameReader::new(r, key.clone());
    let mut writer = FrameWriter::new(w, key);
    let Some(message::Union::Hash(hash)) = reader.read::<Message>().await.unwrap().union else { panic!("no Hash") };
    let mut h1 = Sha256::new();
    h1.update(password.as_bytes());
    h1.update(hash.salt.as_bytes());
    let mut h2 = Sha256::new();
    h2.update(h1.finalize());
    h2.update(hash.challenge.as_bytes());
    writer.write(&Message { union: Some(message::Union::LoginRequest(LoginRequest {
        password: h2.finalize().to_vec(), my_id: "rdload".into(), my_name: "rdload".into(), version: "1.5.0".into(),
        my_platform: "Windows".into(),
        option: Some(OptionMessage { disable_keyboard: if input { 0 } else { 2 }, disable_audio: if audio { 0 } else { 2 },
            supported_decoding: Some(SupportedDecoding { ability_h264: 1, ability_h265: 1, ..Default::default() }), ..Default::default() }),
        ..Default::default() })) }).await.unwrap();
    let (w_, h_) = match reader.read::<Message>().await.unwrap().union {
        Some(message::Union::LoginResponse(LoginResponse { union: Some(login_response::Union::PeerInfo(p)), .. })) =>
            p.displays.first().map_or((1920, 1080), |d| (d.width, d.height)),
        other => panic!("login failed: {other:?}"),
    };
    eprintln!("login ok, display {w_}x{h_}");
    let (tx, mut rx) = mpsc::unbounded_channel::<Message>();
    let wtask = tokio::spawn(async move {
        let mut keep = tokio::time::interval(Duration::from_secs(1));
        let mut frame = tokio::time::interval(Duration::from_micros(16_667));
        let mut seq = 0i64;
        let mut t = 0u64;
        let mut sent = 0u64;
        loop {
            let mut out: Vec<Message> = Vec::new();
            tokio::select! {
                _ = keep.tick() => { seq += 1; out.push(Message { union: Some(message::Union::TestDelay(TestDelay { time: seq, from_client: true, ..Default::default() })) }); }
                _ = frame.tick(), if input => {
                    t += 1;
                    let a = t as f64 / 90.0;
                    let mouse = |mask: i32, x: i32, y: i32| Message { union: Some(message::Union::MouseEvent(MouseEvent { mask, x, y, modifiers: vec![] })) };
                    // Absolute moves every frame (a hand moving the pointer), clicks, wheel (a desktop client stays in absolute mode).
                    out.push(mouse(0, (w_ as f64 * (0.5 + 0.3 * a.cos())) as i32, (h_ as f64 * (0.5 + 0.3 * a.sin())) as i32));
                    if t % 40 == 0 { out.push(mouse(1 << 3 | 1, 0, 0)); }
                    if t % 40 == 3 { out.push(mouse(1 << 3 | 2, 0, 0)); }
                    if t % 55 == 0 { out.push(mouse(3, 0, if t % 110 == 0 { 1 } else { -1 })); }
                    // Typing: Map-mode keycodes (the desktop client), legacy characters, a control key.
                    let key = |down: bool, press: bool, union, mode: KeyboardMode| Message { union: Some(message::Union::KeyEvent(KeyEvent { down, press, union: Some(union), modifiers: vec![], mode: mode as i32 })) };
                    let code = [38u32, 56, 54, 40, 26, 41, 42, 43, 65, 36][(t / 6 % 10) as usize];
                    if t % 6 == 0 { out.push(key(true, false, key_event::Union::Chr(code), KeyboardMode::Map)); }
                    if t % 6 == 2 { out.push(key(false, false, key_event::Union::Chr(code), KeyboardMode::Map)); }
                    if t % 50 == 0 { out.push(key(false, true, key_event::Union::Chr('x' as u32), KeyboardMode::Legacy)); }
                    if t % 90 == 0 { out.push(key(false, true, key_event::Union::ControlKey(ControlKey::Backspace as i32), KeyboardMode::Legacy)); }
                    sent += out.len() as u64;
                }
                m = rx.recv() => { match m { Some(m) => out.push(m), None => return sent } }
            }
            for m in out { if writer.write(&m).await.is_err() { return sent } }
        }
    });
    let mut st = Stats::default();
    let mut started: Option<(Instant, (u64, u64))> = None;
    let mut pid = 0u32;
    loop {
        if let Some((t, _)) = started { if t.elapsed() >= Duration::from_secs(seconds) { break } }
        let m: Message = match tokio::time::timeout(Duration::from_secs(10), reader.read()).await {
            Ok(Ok(m)) => m,
            Ok(Err(e)) => panic!("session ended: {e}"),
            Err(_) => panic!("no message for 10 s"),
        };
        match m.union {
            Some(message::Union::VideoFrame(v)) => {
                let fs = match v.union { Some(video_frame::Union::H264s(f)) | Some(video_frame::Union::H265s(f)) => f.frames, _ => continue };
                if started.is_none() {
                    if !fs.iter().any(|f| f.key) { continue }
                    pid = std::fs::read_to_string(pidfile).ok().and_then(|p| p.trim().parse().ok()).unwrap_or(0);
                    started = Some((Instant::now(), ticks(pid)));
                }
                st.msgs += 1;
                for f in fs { st.frames += 1; st.bytes += f.data.len() as u64; st.keys += f.key as u64; }
            }
            Some(message::Union::AudioFrame(a)) => { if started.is_some() { st.audio += 1; st.audio_bytes += a.data.len() as u64; } }
            Some(message::Union::TestDelay(d)) if !d.from_client => { let _ = tx.send(Message { union: Some(message::Union::TestDelay(d)) }); }
            _ => {}
        }
    }
    let (t0, t_start) = started.unwrap();
    let el = t0.elapsed().as_secs_f64();
    let t_end = ticks(pid);
    drop(tx);
    wtask.abort();
    (st, el, t_start, t_end)
}

#[tokio::main(flavor = "current_thread")]
async fn main() {
    let mut a = std::env::args().skip(1);
    let (mut password, mut seconds, mut pidfile, mut mode, mut audio, mut input, mut dir) =
        (String::new(), 60u64, String::new(), Mode::Relay, false, false, "/var/tmp/rdpgo".to_owned());
    while let Some(x) = a.next() {
        match x.as_str() {
            "--server-key" => { println!("{}", STANDARD.encode(SigningKey::from_bytes(&SIGNING_SEED).verifying_key().as_bytes())); return }
            "--password-file" => password = std::fs::read_to_string(a.next().unwrap()).unwrap().trim().to_owned(),
            "--seconds" => seconds = a.next().unwrap().parse().unwrap(),
            "--pidfile" => pidfile = a.next().unwrap(),
            "--dir" => dir = a.next().unwrap(),
            "--mode" => mode = match a.next().unwrap().as_str() { "relay" => Mode::Relay, "direct" => Mode::Direct, "webrtc" => Mode::Webrtc, m => panic!("mode {m}") },
            "--audio" => audio = true,
            "--input" => input = true,
            _ => panic!("usage: rdload --password-file F --pidfile F [--mode relay|direct|webrtc] [--audio] [--input] [--seconds N] | --server-key"),
        }
    }
    tokio::spawn(control_fake(format!("{dir}/control.sock")));
    tokio::spawn(audio_fake(format!("{dir}/audio.sock")));
    let (data_tx, mut data_rx) = mpsc::channel(1);
    tokio::spawn(webrtc_fake(format!("{dir}/webrtc.sock"), data_tx));
    let udp = UdpSocket::bind("127.0.0.1:21116").await.unwrap();
    let hbbs = TcpListener::bind("127.0.0.1:21116").await.unwrap();
    let hbbr = TcpListener::bind("127.0.0.1:21117").await.unwrap();
    // Fake hbbs TCP: a signed v0 key exchange first (the daemon's secure signaling), then everything is drained.
    tokio::spawn(async move {
        let signing = SigningKey::from_bytes(&SIGNING_SEED);
        loop {
            let Ok((mut s, _)) = hbbs.accept().await else { return };
            let raw = *BoxSecretKey::from([7u8; 32]).public_key().as_bytes();
            let signed = [signing.sign(&raw).to_bytes().as_slice(), &raw].concat();
            let ex = RendezvousMessage { union: Some(rendezvous_message::Union::KeyExchange(KeyExchange { keys: vec![signed], version: 0, signed_params: vec![] })) };
            tokio::spawn(async move {
                let _ = write_message(&mut s, &ex).await;
                let mut b = [0u8; 4096];
                while matches!(s.read(&mut b).await, Ok(n) if n > 0) {}
            });
        }
    });
    let mut buf = vec![0u8; 65536];
    // A daemon that never registers (it failed to start or exited) ends the load instead of waiting forever.
    let (daemon, id) = tokio::time::timeout(Duration::from_secs(30), async {
        loop {
            let (n, from) = udp.recv_from(&mut buf).await.unwrap();
            let Ok(m) = RendezvousMessage::decode(&buf[..n]) else { continue };
            if let Some(rendezvous_message::Union::RegisterPk(pk)) = m.union {
                let r = RendezvousMessage { union: Some(rendezvous_message::Union::RegisterPkResponse(RegisterPkResponse { result: 0, ..Default::default() })) };
                udp.send_to(&r.encode_to_vec(), from).await.unwrap();
                break (from, pk.id);
            }
        }
    })
    .await
    .expect("the daemon did not register within 30 s");
    let peer = encode_addr("127.0.0.1:40000".parse().unwrap());
    let request = match mode {
        Mode::Relay => Some(rendezvous_message::Union::RequestRelay(RequestRelay { id, uuid: format!("{:032x}", rand::random::<u128>()),
            socket_addr: peer, relay_server: "127.0.0.1:21117".into(), secure: true, conn_type: ConnType::DefaultConn as i32, ..Default::default() })),
        Mode::Webrtc => Some(rendezvous_message::Union::PunchHole(PunchHole { socket_addr: peer, relay_server: "127.0.0.1:21117".into(),
            webrtc_sdp_offer: sdp_endpoint("offer", &fp(0x10)), ..Default::default() })),
        Mode::Direct => None,
    };
    if let Some(u) = request { udp.send_to(&RendezvousMessage { union: Some(u) }.encode_to_vec(), daemon).await.unwrap(); }
    tokio::spawn(async move {
        let mut buf = vec![0u8; 65536];
        loop {
            let Ok((n, from)) = udp.recv_from(&mut buf).await else { return };
            let Ok(m) = RendezvousMessage::decode(&buf[..n]) else { continue };
            let r = match m.union {
                Some(rendezvous_message::Union::RegisterPk(_)) => rendezvous_message::Union::RegisterPkResponse(RegisterPkResponse { result: 0, ..Default::default() }),
                Some(rendezvous_message::Union::RegisterPeer(_)) => rendezvous_message::Union::RegisterPeerResponse(RegisterPeerResponse { request_pk: false }),
                _ => continue,
            };
            let _ = udp.send_to(&RendezvousMessage { union: Some(r) }.encode_to_vec(), from).await;
        }
    });
    let wait = Duration::from_secs(20);
    // Keep a live peer without a handshake or first keyframe from holding the recording open.
    let transfer = async {
        match mode {
            Mode::Relay => {
                let (mut s, _) = tokio::time::timeout(wait, hbbr.accept()).await.expect("daemon did not reach the relay").unwrap();
                s.set_nodelay(true).unwrap();
                let _: RendezvousMessage = read_message(&mut s).await.unwrap();
                session(s, Some(true), &password, audio, input, seconds, &pidfile).await
            }
            Mode::Direct => {
                let s = TcpStream::connect("127.0.0.1:21118").await.unwrap();
                s.set_nodelay(true).unwrap();
                session(s, None, &password, audio, input, seconds, &pidfile).await
            }
            Mode::Webrtc => {
                let s = tokio::time::timeout(wait, data_rx.recv()).await.expect("daemon did not attach to the WebRTC bridge").unwrap();
                session(s, Some(false), &password, audio, input, seconds, &pidfile).await
            }
        }
    };
    let (st, el, (u0, s0), (u1, s1)) = tokio::time::timeout(Duration::from_secs(seconds.saturating_add(90)), transfer)
        .await
        .expect("the session did not complete within its recording window");
    let t = (u1 - u0) + (s1 - s0);
    println!("RESULT mode={mode:?} audio={audio} input={input} seconds={el:.2} frames={} keyframes={} bytes={} fps={:.2} kbps={:.0} audio_pkts={} utime={} stime={} ticks={} ticks_per_100frames={:.2}",
        st.frames, st.keys, st.bytes, st.frames as f64 / el, st.bytes as f64 * 8.0 / el / 1000.0, st.audio, u1 - u0, s1 - s0, t, t as f64 * 100.0 / st.frames.max(1) as f64);
}
