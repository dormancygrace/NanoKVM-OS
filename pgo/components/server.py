# SPDX-License-Identifier: GPL-3.0-only
"""NanoKVM-Server and nkos-torrent: Clang counters (server-cpp/profile/llvm, pgo/README.md).

Built with PGO=generate in the LLVM build (soc/sg2002/llvm/server, server-cpp/build.sh), every program of server-cpp
writes its counters to /var/tmp/nkos-pgo when it exits. (The GCC build's profile, server-cpp/profile, was recorded
by this component with KIND gcc.) The server and the torrent helper are bind-mounted over the installed ones; the
other helpers run too rarely to matter and keep the installed builds.
"""

import contextlib
import hashlib
import json
import os
import re
import secrets
import shlex
import subprocess
import time
from pathlib import Path

from components import Scenario

NAME = 'server'
KIND = 'llvm'
MANIFEST = 'server-cpp/profile/llvm/manifest.json'
PROFILE = 'server.proftext.xz'
COUNTERS = '/var/tmp/nkos-pgo'
SERVICE = 'nanokvm-app'
# Device path: the file of the instrumented build (the server build's output directory).
PROGRAMS = {'/kvmapp/server/NanoKVM-Server': 'NanoKVM-Server', '/usr/sbin/nkos-torrent': 'nkos-torrent'}
PROCESSES = ['NanoKVM-Server', 'nkos-torrent']
# What the scenarios change through the API, put back at the end (the server applies it when it starts again).
STATE = ['/etc/nkos/usb', '/kvmapp/kvm/type', '/kvmapp/kvm/transport', '/etc/nkos/ai-control.mode',
         '/etc/nkos/mcp.json', '/etc/nkos/api-tokens.json', '/etc/nkos/rtsp.json', '/etc/nkos/encoder_codec',
         '/etc/nanokvm-rustdesk']
SEED_DIR = '/var/tmp/nkos-pgo-seed'

# --- helpers ---


def portable_names(text):
    """Clang names a static function by its source file's path as the compiler was given it, absolute below the build's
    output directory (OUTPUT/tree/..., OUTPUT/build/...): the profile keeps the part below OUTPUT, and
    server-cpp/build.sh puts its own OUTPUT back."""
    out = re.sub(r'^[^#;\n]*/server/(?:server-)?out/((?:tree|build)/[^;\n]*;)', r'\1', text, flags=re.M)
    left = re.findall(r'^/[^;\n]*;', out, flags=re.M)
    if left:
        raise SystemExit(f'{len(left)} functions are named by a path outside the build output, e.g. {left[0]}')
    return out


def check_stream(step, r, secs):
    """A stream that delivered nothing is not the workload its weight stands for: at least a frame a second for
    Direct and WebRTC video, a 200 answer with data for MJPEG, messages with data for tiles."""
    r = r or {}
    if step == 'direct':
        ok = r.get('frames', 0) >= secs and r.get('bytes', 0) > 0
    elif step == 'webrtc':
        v = r.get('video') or {}
        ok = v.get('frames', 0) >= secs and v.get('bytes', 0) > 0
    elif step == 'mjpeg':
        ok = r.get('status') == 200 and r.get('bytes', 0) > 0
    elif step == 'tiles':
        ok = r.get('messages', 0) > 0 and r.get('bytes', 0) > 0
    else:
        ok = True
    if not ok:
        raise RuntimeError(f'{step}: the stream delivered too little in {secs} s: {r}')
    return r


def video(c, step, secs, **args):
    """A stream for secs, timed here: the tab's own timer may be late in a hidden tab."""
    sid = c.bridge.start(step, secs=secs + 600, **args)
    time.sleep(secs)
    c.bridge.run('stop_streams')
    return check_stream(step, c.bridge.wait(sid, 120), secs)


def usb(c, disk=True, keyboard=True, pointer=True, audio=True):
    """The USB gadget on, with these functions."""
    b = c.bridge
    b.run('api', method='PUT', path='/api/vm/usb/role', body={'role': 'gadget'})
    rev = b.run('api', method='GET', path='/api/vm/device/virtual')['data']['revision']
    r = b.run('api', method='PUT', path='/api/vm/device/virtual',
              body={'mode': 'normal', 'revision': rev, 'keyboard': keyboard, 'relative': pointer,
                    'absolute': pointer, 'network': False, 'disk': disk, 'serial': False, 'audio': audio})
    if r.get('code') != 0:
        raise RuntimeError(f'USB functions: {r}')
    time.sleep(6)


def with_load(c, work, codec='h265', longest=1800):
    """work() while a Direct stream runs (a viewer is watching while the host does something); the stream ends
    with the work."""
    sid = c.bridge.start('direct', codec=codec, secs=longest)
    t0 = time.monotonic()
    try:
        out = work()
    finally:
        c.bridge.run('stop_streams')
        stream = c.bridge.wait(sid, 120)
    return out, check_stream('direct', stream, int(time.monotonic() - t0) // 2)


def local_sha256(path, _known={}):
    """The SHA-256 of a file on this computer (computed once per run)."""
    key = str(path)
    if key not in _known:
        h = hashlib.sha256()
        with open(path, 'rb') as f:
            for chunk in iter(lambda: f.read(1 << 20), b''):
                h.update(chunk)
        _known[key] = h.hexdigest()
    return _known[key]


def image(c):
    """The test image on the device's image card (the scenarios' media), and its size and SHA-256."""
    path = c.args.image_on_device
    out = c.device.run(f'stat -c %s {shlex.quote(path)} && sha256sum {shlex.quote(path)}').split()
    return path, int(out[0]), out[1]


def begin(comp, c):
    # While the sign-in is fresh, which the server asks for.
    if c.args.h265_viewer:
        r = c.bridge.run('api', method='POST', path='/api/auth/tokens', body={'name': 'pgo', 'role': 'viewer', 'days': 1})
        if r.get('code') != 0:
            raise RuntimeError(f'API token: {r}')
        c.token = r['data']['token']


# --- scenarios ---


def direct(codec):
    def run(c):
        c.bridge.run('codec', codec=codec)
        return video(c, 'direct', 60, codec=codec)
    return run


def webrtc(codec, audio=False):
    def run(c):
        c.bridge.run('codec', codec=codec)
        if codec == 'h265' and c.args.h265_viewer:
            r = subprocess.run([*shlex.split(c.args.h265_viewer), f'https://{c.args.address}', '60'], check=True, timeout=120,
                               env=os.environ | {'NKOS_TOKEN': c.token}, stdout=subprocess.PIPE, text=True)
            return check_stream('webrtc', json.loads(r.stdout), 60)
        return video(c, 'webrtc', 60, codec=codec, audio=audio)
    return run


def mjpeg(c):
    return video(c, 'mjpeg', 45)


def tiles(c):
    return video(c, 'tiles', 30)


def direct_webrtc(c):
    c.bridge.run('codec', codec='h264')
    sid = c.bridge.start('parallel', parallel=[{'step': 'direct', 'codec': 'h264', 'secs': 660},
                                               {'step': 'webrtc', 'codec': 'h264', 'secs': 660}])
    time.sleep(60)
    c.bridge.run('stop_streams')
    r = c.bridge.wait(sid, 120)
    check_stream('direct', r[0], 60)
    check_stream('webrtc', r[1], 60)
    return r


def rtsp(c):
    """Both codecs over RTSP to ffmpeg on this computer (the password is read on the device, never printed)."""
    b = c.bridge
    b.run('api', method='POST', path='/api/stream/rtsp', body={'enabled': True})
    time.sleep(3)
    password = c.device.run("sed -n 's/.*\"password\": *\"\\([^\"]*\\)\".*/\\1/p' /etc/nkos/rtsp.json").strip()
    port = c.device.run("sed -n 's/.*\"port\": *\\([0-9]*\\).*/\\1/p' /etc/nkos/rtsp.json").strip() or '8554'
    seen = {}
    for codec in ('h264', 'h265'):
        b.run('codec', codec=codec)
        # The URL holds the password: an error names the frames ffmpeg saw and its last words, not its command.
        p = subprocess.Popen(['ffmpeg', '-nostdin', '-loglevel', 'error', '-progress', 'pipe:1', '-rtsp_transport', 'tcp',
                              '-i', f'rtsp://stream:{password}@{c.args.address}:{port}/stream', '-t', '40', '-c', 'copy',
                              '-f', 'null', '-'], stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        hung = False
        try:
            out, err = p.communicate(timeout=55)
        except subprocess.TimeoutExpired:
            # On 2026-12-03 between about 14:50 and 15:30 ffmpeg had its 40 s but did not leave the session, with
            # main's server as well (not before nor after): it is ended here, and counts when the frames came.
            p.kill()
            out, err = p.communicate()
            hung = True
        frames = [int(x) for x in re.findall(r'^frame=(\d+)', out, re.M)]
        seen[codec] = {'exit': 0 if hung and frames and frames[-1] >= 30 * 35 else p.returncode,
                       'frames': frames[-1] if frames else 0}
        if hung:
            seen[codec]['hung_on_close'] = True
        if seen[codec]['exit']:
            seen[codec]['error'] = err.replace(password, '***')[-300:]
    b.run('api', method='POST', path='/api/stream/rtsp', body={'enabled': False})
    if any(v['exit'] for v in seen.values()):
        raise RuntimeError(f'ffmpeg: {seen}')
    return seen


@contextlib.contextmanager
def input_session(c, secs=None):
    """The tab's input to a host that has grabbed the NanoKVM's devices. The order holds even when the work fails:
    the host grabs, the tab starts its input (it must hold the input lease), the work runs, the tab stops its input
    and says so, and only then is the grab released. Should the tab not confirm the stop, the device's input path is
    cut first (the service stopped: the recorder starts it again) so nothing reaches the host's console.
    Yields a dict; after the block it holds the tab's {'reports', 'lost'}. With secs, the reports must come to at
    least half of 60 a second over that time."""
    c.host.input_sink(True)
    out = {}
    stopped = False
    try:
        try:
            started = c.bridge.run('input_start')
            if not started.get('lease'):
                raise RuntimeError(f'the tab got no input lease (another session holds input control): {started}')
            yield out
        finally:
            try:
                out.update(c.bridge.run('input_stop', timeout=30))
                stopped = True
            except BaseException:
                # The tab did not confirm: the server must be gone (its HID writes with it) before the grab goes.
                # If that cannot be confirmed, the grab stays and the failure is reported.
                c.device.service(SERVICE, 'stop')
                c.device.wait_gone('NanoKVM-Server')
                stopped = True
                raise
    finally:
        if stopped:
            c.host.input_sink(False)
    if out.get('lost'):
        raise RuntimeError(f'input control was lost during the scenario: {out}')
    if not out.get('reports') or (secs and out['reports'] < 30 * secs):
        raise RuntimeError(f'too little input was sent: {out}')


def input_video(c):
    """Pointer, wheel, clicks and Shift taps at 60 reports/s to a host that reads them, during Direct."""
    usb(c, disk=False, audio=False)
    with input_session(c, secs=60) as sent:
        _, stream = with_load(c, lambda: time.sleep(60))
    return {'stream': stream, 'input': sent}


def paste(c):
    usb(c, disk=False, audio=False)
    # 120 characters a paste: a longer one (400) broke the request on the device ("Failed to fetch").
    text = ('the quick brown fox jumps over the lazy dog 0123456789 -=[];,./\n' * 2)[:120]
    out = []
    with input_session(c) as sent:
        for _ in range(3):
            r = c.bridge.run('paste', text=text, timeout=180)
            out.append(r)
            # A paste the device refused typed nothing: the scenario's weight would stand for work not done.
            if r.get('code') != 0:
                raise RuntimeError(f'paste {len(out)} failed: {json.dumps(r)[:600]}')
    return {'pastes': [o.get('code') for o in out], 'input': sent}


def media_card(c):
    """The test image mounted from the image card as a CD; the host reads all of it during Direct."""
    path, size, sha = image(c)
    usb(c, keyboard=False, pointer=False, audio=False)
    r = c.bridge.run('api', method='POST', path='/api/storage/image/mount', body={'file': path, 'cdrom': True})
    if r.get('code') != 0:
        raise RuntimeError(f'mount: {r}')
    try:
        read, stream = with_load(c, lambda: c.host.read_media(size))
    finally:
        c.bridge.run('api', method='POST', path='/api/storage/image/mount', body={'file': '', 'force': True})
    if read != sha:
        raise RuntimeError(f'the host read {read}, the image is {sha}: corrupted read')
    return {'stream': stream}


def media_https(c):
    """An image on an HTTPS server, mounted remotely; the host reads all of it."""
    b = c.bridge
    url = c.args.https_image
    usb(c, keyboard=False, pointer=False, audio=False)
    b.run('api', method='POST', path='/api/storage/remote/http', body={'url': url, 'username': '', 'password': ''})
    size = 0
    for _ in range(60):
        s = (b.run('api', method='GET', path='/api/storage/remote') or {}).get('data') or {}
        if s.get('mounted'):
            size = int(s.get('size') or 0)
            break
        time.sleep(1)
    if not size:
        raise RuntimeError('the HTTPS image did not mount')
    try:
        read = c.host.read_media(size)
    finally:
        b.run('api', method='POST', path='/api/storage/remote/disconnect')
    if read != c.args.https_sha256:
        raise RuntimeError(f'the host read {read}, the image is {c.args.https_sha256}: corrupted read')
    return {'size': size, 'sha256': read}


def media_browser(c):
    """The test image served by this browser tab (mounted from the browser); the host reads all of it."""
    local = Path(c.args.image_local)
    size = local.stat().st_size
    url = c.bridge.serve_file('image', local)
    usb(c, keyboard=False, pointer=False, audio=False)
    r = c.bridge.run('mount_from_browser', src=url, name=local.name, size=size)
    if 'mounted' not in r:
        raise RuntimeError(f'browser mount: {r}')
    try:
        read = c.host.read_media(size)
    finally:
        out = c.bridge.run('unmount_from_browser')
    sha = local_sha256(local)
    if read != sha:
        raise RuntimeError(f'the host read {read}, the image is {sha}: corrupted read')
    return {'reads': out, 'sha256': read}


def audio(c):
    """The host plays into the NanoKVM's sound card; a viewer listens (/api/stream/audio)."""
    usb(c, disk=False, keyboard=False, pointer=False, audio=True)
    sid = c.bridge.start('audio', secs=600)
    c.audio_host.play_audio(60)
    c.bridge.run('stop_streams')
    r = c.bridge.wait(sid, 120)
    if not r.get('packets'):
        raise RuntimeError(f'no audio reached the viewer: {r}')
    return r


def mcp(c):
    b = c.bridge
    b.run('mcp_start')
    calls = [
        ('screen_state', {}), ('screenshot', {'quality': 60}), ('move_mouse', {'mode': 'absolute', 'x': 0.5, 'y': 0.5}),
        ('screenshot', {'quality': 80}), ('host_status', {}), ('wait_for_screen', {'timeoutMs': 3000}),
        ('screenshot', {'quality': 60}),
    ]
    out = [b.run('mcp_tool', name=n, args=a)['status'] for n, a in calls * 3]
    b.run('mcp_stop')
    return {'calls': len(out), 'statuses': sorted(set(out))}


def agent(c):
    c.bridge.run('api', method='PUT', path='/api/ai/control/mode', body={'mode': 'agent'})
    r = c.bridge.run('agent', secs=300, prompts=[
        'Take a screenshot and describe what is on the screen in two sentences.',
        'What is the time shown on the screen, if any? Answer briefly.'])
    if r.get('error') or r.get('timeout'):
        raise RuntimeError(f'agent: {r}')
    return {'runs': r['runs'], 'tools': r['tools']}


def screen_text(c):
    r = [c.bridge.run('api', method='GET', path='/api/vm/screen/text?lang=latin', timeout=120) for _ in range(3)]
    return {'codes': [x.get('code') for x in r]}


def web(c):
    """What the web interface asks for when it is opened and used."""
    paths = ['/', '/api/branding', '/api/vm/info', '/api/vm/dashboard', '/api/vm/live-status', '/api/vm/screen',
             '/api/vm/hdmi', '/api/vm/hardware', '/api/vm/device/virtual', '/api/stream/state', '/api/hid/capabilities',
             '/api/hid/leds', '/api/hid/shortcuts', '/api/storage/image', '/api/storage/image/mounted',
             '/api/storage/remote', '/api/download/image/status', '/api/download/image/enabled', '/api/network/wifi',
             '/api/network/ethernet', '/api/network/webrtc', '/api/vm/memory/status', '/api/vm/logs',
             '/api/ai/control/status', '/api/mcp/config', '/api/rustdesk/status']
    codes = {}
    for _ in range(5):
        for p in paths:
            r = c.bridge.run('api', method='GET', path=p)
            codes[p] = r.get('code', r.get('status'))
    return codes


def torrent(c):
    """A magnet link downloaded from a seeder on the device itself (libtransmission, its own tracker), during
    Direct; the image is checked by its SHA-256 and removed."""
    d = c.device
    # The instrumented build makes the seeder; an optimized one (measure) takes it from --seeder.
    seed = Path(c.args.seeder or Path(c.args.build if isinstance(c.args.build, str) else c.args.build[0]) / 'nkos-pgo-seed')
    if not seed.exists():
        raise RuntimeError(f'{seed}: the instrumented build makes it (PGO=generate); measure needs --seeder')
    address = d.run("ip -4 route get 1.1.1.1 | sed -n 's/.* src \\([0-9.]*\\).*/\\1/p'").strip()
    d.run(f'rm -rf {SEED_DIR}; mkdir -p {SEED_DIR}/data/pgo {SEED_DIR}/state {SEED_DIR}/discard')
    d.put(seed, f'{SEED_DIR}/seed')
    # A name of this run only: the download lands among the device's images, and only that file is removed after.
    name = f'pgo-torrent-{secrets.token_hex(6)}.img'
    d.run(f'dd if=/dev/urandom of={SEED_DIR}/data/pgo/{name} bs=1M count=256 2>/dev/null', timeout=300)
    sha = d.run(f'sha256sum {SEED_DIR}/data/pgo/{name}').split()[0]
    # The seeder's own counters go to discard/: it shares libtransmission's objects with nkos-torrent.
    # Stopped by its pid: pkill -f would match the shell that runs it too.
    d.run(f'cd {SEED_DIR} && (LLVM_PROFILE_FILE={SEED_DIR}/discard/%p.profraw setsid ./seed {SEED_DIR}/data/pgo {SEED_DIR}/state '
          f'51913 6981 {address} > {SEED_DIR}/seed.log 2>&1 < /dev/null & echo $! > {SEED_DIR}/seed.pid)')
    b = c.bridge
    try:
        # It hashes the data before it prints the magnet link (about a minute for 256 MB).
        magnet = ''
        for _ in range(90):
            magnet = d.run(f"sed -n 's/^magnet //p' {SEED_DIR}/seed.log").strip()
            if magnet.startswith('magnet:'):
                break
            time.sleep(2)
        else:
            raise RuntimeError('the seeder printed no magnet link: ' + d.run(f'tail -3 {SEED_DIR}/seed.log'))
        r = b.run('api', method='POST', path='/api/download/torrent', body={'magnet': magnet, 'sha256sum': sha})
        if r.get('code') != 0:
            raise RuntimeError(f'torrent: {r}')

        def wait():
            for _ in range(600):
                s = (b.run('api', method='GET', path='/api/download/image/status') or {}).get('data') or {}
                if s.get('status') not in ('in_progress', None):
                    return s
                time.sleep(2)
            raise RuntimeError('the torrent download did not end in 20 minutes')
        status, stream = with_load(c, wait)
    finally:
        # It ends its session on SIGTERM (a few seconds); then it is killed.
        d.run(f'p=$(cat {SEED_DIR}/seed.pid 2>/dev/null); if [ -n "$p" ]; then kill $p 2>/dev/null; '
              f'n=0; while kill -0 $p 2>/dev/null && [ $n -lt 20 ]; do sleep 1; n=$((n+1)); done; kill -9 $p 2>/dev/null; fi; '
              f'rm -rf {SEED_DIR}; true')
    if status.get('status') != 'success':
        raise RuntimeError(f'torrent: {status}')
    # The image under this run's name in the server's image directory (its last status names no file).
    if d.run(f'[ -f /data/{name} ] && rm -f /data/{name} && echo removed || true').strip() != 'removed':
        raise RuntimeError(f'torrent: no image /data/{name}')
    return {'status': status.get('status'), 'removed': f'/data/{name}', 'megabytes': 256}


SCENARIOS = [
    Scenario('direct-h265', 18, set(), direct('h265'), 'Direct stream, H.265, 60 s'),
    Scenario('direct-h264', 8, set(), direct('h264'), 'Direct stream, H.264, 60 s'),
    Scenario('webrtc-h264', 14, set(), webrtc('h264'), 'WebRTC, H.264, 60 s'),
    Scenario('webrtc-h265', 6, set(), webrtc('h265'), 'WebRTC, H.265, 60 s'),
    Scenario('mjpeg', 4, set(), mjpeg, 'MJPEG stream, 45 s'),
    Scenario('tiles', 2, set(), tiles, 'tiled MJPEG, 30 s'),
    Scenario('direct-webrtc', 4, set(), direct_webrtc, 'Direct and WebRTC together, H.264, 60 s'),
    Scenario('rtsp', 2, set(), rtsp, 'RTSP to ffmpeg, H.264 then H.265, 40 s each'),
    Scenario('input', 10, {'input'}, input_video, 'pointer, wheel, clicks, Shift at 60 reports/s, during Direct'),
    Scenario('paste', 2, {'input'}, paste, 'three pastes of 120 characters'),
    Scenario('media-card', 5, {'media', 'image'}, media_card, 'image from the card as a CD, read whole, during Direct'),
    Scenario('media-https', 3, {'media', 'https-image'}, media_https, 'image mounted from HTTPS, read whole'),
    Scenario('media-browser', 3, {'media', 'image'}, media_browser, 'image mounted from the browser, read whole'),
    Scenario('audio', 3, {'audio'}, audio, 'the host plays, a viewer listens, 60 s'),
    Scenario('mcp', 2, set(), mcp, 'MCP: screenshots, screen state, pointer, host status'),
    Scenario('agent', 2, {'agent'}, agent, 'two agent turns (ZeroClaw configured on the device)'),
    Scenario('screen-text', 1, {'ocr'}, screen_text, 'screen text recognition, 3 times'),
    Scenario('web', 2, set(), web, "the web interface's requests"),
    Scenario('torrent', 4, set(), torrent, '256 MB image by magnet link from a seeder on the device, during Direct'),
]


def options(p):
    p.add_argument('--h265-viewer', help='webrtc-h265: a program that watches instead of the tab, whose browser may not '
                   'offer H.265 (pgo/emulated/webrtc-h265.py)')
    p.add_argument('--image-on-device', help='media-card: an image on the device, e.g. /data/alpine.iso')
    p.add_argument('--image-local', help='media-browser: the same or another image on this computer')
    p.add_argument('--https-image', help='media-https: an image URL the device can reach')
    p.add_argument('--https-sha256', help='media-https: the SHA-256 the image at --https-image must have (the host\'s '
                   'read is checked against it)')
    p.add_argument('--seeder', help='torrent: nkos-pgo-seed (default: the one in --build, which PGO=generate makes)')


def available(args):
    """The needs the options and the device satisfy (besides the hosts)."""
    have = set()
    if args.image_on_device and args.image_local:
        have.add('image')
    if args.https_image and args.https_sha256:
        have.add('https-image')
    have |= set(args.with_ or [])
    return have
