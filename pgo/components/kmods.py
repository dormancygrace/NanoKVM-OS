# SPDX-License-Identifier: GPL-3.0-only
"""Kernel modules: the Wi-Fi driver (aic8800_bsp, aic8800_fdrv) and OpenVPN's data channel offload (ovpn), GCC
counters, one profile each (pgo/README.md, component kmods).

pgo/build-kmods.sh generate makes the instrumented modules (--build); the kernel needs no CONFIG_GCOV_KERNEL: each
module carries pgo/kmod/nkgcov.c, which serves its counters under /proc/nkgcov-MODULE as .gcda files and zeroes them
through /proc/nkgcov-MODULE/reset. The installed modules are never replaced: begin unloads the Wi-Fi driver and loads
the instrumented one with insmod (pgo/kmod/wifi-reload.sh, run detached on the device: the connection goes down with
the driver; without an answer from the gateway in 60 s it loads the installed driver again), and loads the
instrumented ovpn (no OpenVPN may be running). end loads the installed modules again; a reboot does too.

The load is what goes through the Wi-Fi on a device reached over it: the video streams (Direct H.265, WebRTC
H.264, MJPEG: transmit), files to and from the device over SSH (receive and transmit), OpenVPN with DCO both ways
(ovpn: encryption by the kernel's AES-GCM, nanokvm-gcm-aes, and the Wi-Fi under it) and an idle connection (power
save, beacons, the server's own traffic). The counters are weighted by time.
"""

import subprocess
import tempfile
import time
from pathlib import Path

import device
from components import Scenario
from components import libs
from components import server

NAME = 'kmods'
KIND = 'gcc'
WEIGHTING = 'time'
PARTS = {'aic8800': ('platform/modules/aic8800/profile/manifest.json', 'aic8800.gcda.tar.xz'),
         'ovpn': ('platform/modules/ovpn/profile/manifest.json', 'ovpn.gcda.tar.xz'),
         'uvc': ('platform/modules/uvc/profile/manifest.json', 'uvc.gcda.tar.xz')}
MANIFEST = PARTS['aic8800'][0]
COUNTERS = '/var/tmp/nkos-pgo-kmods'
SERVICE = 'nanokvm-app'
KMODS = f'{device.STAGE}/kmods'
PROGRAMS = {f'{KMODS}/{n}': n for n in ('aic8800_bsp.ko', 'aic8800_fdrv.ko', 'ovpn.ko', 'usb_f_uvc.ko')}
PROCESSES = ['NanoKVM-Server']
# measure: the whole system's busy time, and the driver's threads (aicwf_bustx_thread, aicwf_busrx_thread), the SDIO
# interrupt thread and the softirq threads (the network stack under the driver and ovpn) on their own.
# The webcam: the UVC function's threads (UVCG, its work queue) and nkos-uvc.
MEASURED = ['system', 'kthread:aicwf_bustx', 'kthread:aicwf_busrx', 'kthread:irq/20-mmc1', 'kthread:ksoftirqd',
            'kthread:UVCG', 'kthread:kworker/*-uvcgadget', 'nkos-uvc', 'NanoKVM-Server']
# The modules and their /proc directories, by part.
MODULES = {'aic8800': ('aic8800_bsp', 'aic8800_fdrv'), 'ovpn': ('ovpn',), 'uvc': ('usb_f_uvc',)}
STATE = server.STATE
RELOAD = Path(__file__).resolve().parent.parent / 'kmod' / 'wifi-reload.sh'
UVC_RELOAD = Path(__file__).resolve().parent.parent / 'kmod' / 'uvc-reload.sh'
USB_FLAGS = '/etc/kvm/usb'
WORK = libs.WORK


def wifi_reload(c, what):
    """The Wi-Fi driver from KMODS or the installed one (what: 'installed'), the Wi-Fi brought back; waits for the
    device to answer again and for the script's verdict."""
    dev = c.device
    dev.run(f'rm -f {KMODS}/reload.log; (setsid sh {KMODS}/wifi-reload.sh {what} > {KMODS}/reload.log 2>&1 '
            f'< /dev/null &)')
    deadline = time.monotonic() + 240
    while time.monotonic() < deadline:
        time.sleep(5)
        try:
            log = dev.run(f'cat {KMODS}/reload.log', timeout=20)
        except (RuntimeError, subprocess.TimeoutExpired):
            continue
        if 'reload: ok' in log:
            # (measure stops the server before each build's begin)
            dev.service(SERVICE, 'start')
            dev.wait_http()
            # The browser tab's connections died with the Wi-Fi: its next request must not be the scenario's first.
            if c.bridge:
                for _ in range(20):
                    try:
                        c.bridge.run('api', method='GET', path='/api/vm/info')
                        return
                    except RuntimeError:
                        time.sleep(3)
                raise RuntimeError('the browser tab does not reach the device after the Wi-Fi reload')
            return
        if 'reload: rollback failed' in log:
            raise RuntimeError(f'Wi-Fi reload to {what} failed and the installed driver could not be brought back: '
                               f'{log[-400:]}')
        if 'reload: reverted' in log:
            raise RuntimeError(f'the Wi-Fi driver {what} was not loaded or did not connect; the installed one is '
                               f'back: {log[-400:]}')
    raise RuntimeError(f'Wi-Fi reload to {what}: no verdict in 240 s')


def webcam_host(c):
    return 'webcam' in getattr(c.host, 'can', ())


def has_wifi(c):
    """Whether the device runs the Wi-Fi driver: a NanoKVM without Wi-Fi (a Cube on Ethernet) records the other parts
    only, its Wi-Fi driver left out (begin notes it in c.kmods)."""
    if 'has wifi' not in c.kmods:
        c.kmods['has wifi'] = loaded(c, 'aic8800_fdrv')
    return c.kmods['has wifi']


def recorded_parts(c):
    """The parts whose counters this device records."""
    return [p for p in MODULES if not (p == 'uvc' and not webcam_host(c)) and not (p == 'aic8800' and not has_wifi(c))]


def uvc_reload(c, what):
    """usb_f_uvc from what (a module, or 'installed'), USB composed again (pgo/kmod/uvc-reload.sh)."""
    out = c.device.run(f'sh {KMODS}/uvc-reload.sh {what} 2>&1; true', timeout=180)
    if 'uvc: ok' not in out:
        raise RuntimeError(f'usb_f_uvc {what}: {out.strip()[-400:]}')


def loaded(c, module):
    return bool(c.device.run(f'[ -d /sys/module/{module} ] && echo y || true').strip())


def begin(comp, c):
    """The instrumented (record) or optimized (measure) modules loaded in place of the installed ones. Each change is
    noted in c.kmods as it is made, so end() undoes exactly those, also after a setup that failed half-way."""
    dev = c.device
    c.kmods = {}
    if dev.run('pidof openvpn || true').strip():
        raise RuntimeError('OpenVPN runs on the device: ovpn cannot be replaced')
    dev.put(RELOAD, f'{KMODS}/wifi-reload.sh')
    if loaded(c, 'ovpn'):
        dev.run('rmmod ovpn')
        c.kmods['ovpn removed'] = True
    # ovpn's dependencies from the installed module's, then the given one.
    dev.run('for m in $(modinfo -F depends ovpn | tr , " "); do modprobe $m || exit 1; done')
    c.kmods['ovpn loaded'] = True  # (also when insmod fails part-way: end() checks)
    dev.run(f'insmod {KMODS}/ovpn.ko')
    if has_wifi(c):
        c.kmods['wifi'] = True
        wifi_reload(c, KMODS)
    # The webcam function, when the USB host reads the camera: USB composed again with it, on the given module.
    if webcam_host(c):
        dev.put(UVC_RELOAD, f'{KMODS}/uvc-reload.sh')
        if not dev.run(f'[ -e {USB_FLAGS}/usb.webcam ] && echo y || true').strip():
            dev.run(f': > {USB_FLAGS}/usb.webcam')
            c.kmods['webcam flag'] = True
        c.kmods['uvc module was loaded'] = loaded(c, 'usb_f_uvc')
        c.kmods['uvc'] = True
        uvc_reload(c, f'{KMODS}/usb_f_uvc.ko')
    # Recording (pgo.py record has --run; measure loads the optimized modules, which have no counters).
    for part in recorded_parts(c) if getattr(c.args, 'run', None) else ():
        for m in MODULES[part]:
            if not dev.run(f'[ -e /proc/nkgcov-{m}/reset ] && echo y || true').strip():
                raise RuntimeError(f'/proc/nkgcov-{m}: not there; is --build the instrumented build?')
    # OpenVPN's keys and certificates, as the libs component makes them.
    d = Path(tempfile.mkdtemp(prefix='nkos-pgo-kmods-'))
    c.libs_assets = d
    libs.make_assets(d)
    dev.run(f'mkdir -p {WORK} && chmod 700 {WORK}')
    for f in ('ca.crt', 'vpnserver.crt', 'vpnserver.key'):
        dev.put(d / f, f'{WORK}/{f}', '0600')


def end(comp, c):
    """Undoes what begin() did (c.kmods), each step even when one before failed; then raises the first failure."""
    dev = c.device
    done = getattr(c, 'kmods', {})
    failed = []

    def step(f):
        try:
            f()
        except (RuntimeError, OSError, subprocess.SubprocessError) as e:
            failed.append(e)

    step(lambda: libs.end(comp, c))
    if done.get('ovpn loaded'):
        step(lambda: loaded(c, 'ovpn') and dev.run('rmmod ovpn'))
    if done.get('ovpn removed'):
        step(lambda: dev.run('modprobe ovpn'))
    # The webcam flag as it was before USB is composed again with the installed module.
    if done.get('webcam flag'):
        step(lambda: dev.run(f'rm -f {USB_FLAGS}/usb.webcam'))
    if done.get('uvc'):
        step(lambda: uvc_reload(c, 'installed'))
        # (uvc-reload.sh loads the installed module; without the webcam nothing holds it)
        if not done.get('uvc module was loaded'):
            step(lambda: dev.run('[ -e /etc/kvm/usb/usb.webcam ] || [ ! -d /sys/module/usb_f_uvc ] || rmmod usb_f_uvc'))
    if done.get('wifi'):
        step(lambda: wifi_reload(c, 'installed'))
    step(lambda: dev.run(f'rm -rf {WORK}'))
    c.kmods = {}
    if failed:
        raise failed[0]


def before(comp, c):
    """Zeroed counters; the server keeps running (its streams are the scenarios' load)."""
    dev = c.device
    # (measure: the optimized modules have no counters)
    dev.run(f'rm -rf {COUNTERS} && for r in /proc/nkgcov-*/reset; do [ ! -e "$r" ] || echo 1 > "$r"; done')


def after(comp, c):
    """The counters of each module, read from /proc (its files have no size: they are copied whole with cat)."""
    cmd = []
    for part in recorded_parts(c):
        cmd.append(f'mkdir -p {COUNTERS}/{part}')
        for m in MODULES[part]:
            cmd.append(f'for f in /proc/nkgcov-{m}/*.gcda; do case $f in *nkgcov.gcda|*"*"*) continue;; esac; '
                       f'cat "$f" > {COUNTERS}/{part}/"${{f##*/}}" || exit 1; done')
    c.device.run(' && '.join(cmd))


# --- the scenarios of this component ---

def ssh_transfer(c):
    """64 MB from this computer to the device and 64 MB back, through the device's sshd (the Wi-Fi receives, then
    transmits)."""
    mb = 64
    t0 = time.monotonic()
    got = c.device.run('wc -c', data=Path('/dev/urandom').open('rb').read(mb << 20), timeout=600).strip()
    up = time.monotonic() - t0
    t0 = time.monotonic()
    r = subprocess.run(c.device.ssh + [f'head -c {mb << 20} /dev/urandom'], capture_output=True, timeout=600)
    down = time.monotonic() - t0
    if int(got or 0) != mb << 20 or len(r.stdout) != mb << 20:
        raise RuntimeError(f'ssh: {got} up, {len(r.stdout)} down of {mb << 20}')
    return {'megabytes': 2 * mb, 'up MB/s': round(mb / up, 2), 'down MB/s': round(mb / down, 2)}


def webcam(size, fps=30, secs=60):
    def run(c):
        """The computer reads the NanoKVM's webcam (MJPEG) like a video call does. Its picture is the browser's camera:
        the browser tab of the recording has the webcam on (Webcam menu, a real camera) before the run; frames from it
        come over the Wi-Fi (receive) and go out over USB (usb_f_uvc)."""
        r = c.host.read_camera(size, fps, secs)
        mean = r['bytes'] / max(r['frames'], 1)
        # The rate is what the browser gets through the network (about 17 to 21 frames/s at 720p over the Wi-Fi of
        # a PCIe NanoKVM); a camera that nobody feeds sends a grey picture of a few kB.
        if r['frames'] < fps * secs / 3 or mean < 16 << 10:
            raise RuntimeError(f'webcam {size}: {r["frames"]} frames, {mean / 1024:.1f} kB each: is the browser '
                               'tab sending its camera (Webcam menu)?')
        return {'frames': r['frames'], 'megabytes': round(r['bytes'] / 2**20, 1), 'kB per frame': round(mean / 1024, 1)}
    return run


def idle(c):
    """60 s connected and idle: the server runs, nobody watches."""
    time.sleep(60)
    return {'seconds': 60}


def openvpn_dco(c):
    """OpenVPN with DCO (the instrumented ovpn), 24 MB each way to the peer on this computer (libs' scenario, with
    the installed libraries: only the kernel modules record)."""
    return libs.openvpn(True, use_libs=False)(c)


_server = {s.name: s for s in server.SCENARIOS}
SCENARIOS = [
    Scenario('direct-h265', 30, set(), _server['direct-h265'].run, 'Direct stream, H.265, 60 s (Wi-Fi transmit)'),
    Scenario('webrtc-h264', 15, set(), _server['webrtc-h264'].run, 'WebRTC, H.264, 60 s'),
    Scenario('mjpeg', 5, set(), _server['mjpeg'].run, 'MJPEG stream, 45 s'),
    Scenario('ssh-transfer', 15, set(), ssh_transfer, 'SSH: 64 MB to the device and 64 MB back'),
    Scenario('openvpn-dco', 25, {'vpn-peer'}, openvpn_dco, 'OpenVPN DCO (ovpn): 24 MB each way'),
    Scenario('idle', 10, set(), idle, 'idle connection, 60 s'),
    Scenario('webcam-720p', 8, {'webcam'}, webcam('1280x720'), 'USB webcam: the computer reads 1280x720 MJPEG, 60 s'),
    Scenario('webcam-1080p', 4, {'webcam'}, webcam('1920x1080'), 'USB webcam: the computer reads 1920x1080 MJPEG, 60 s'),
]
server_names = {'direct-h265', 'webrtc-h264', 'mjpeg'}


def BROWSER(todo):  # noqa: N802 (pgo.py reads it as the component's BROWSER)
    return any(s.name in server_names for s in todo)


# --vpn-docker: the libs component's option (pgo.py gives every component's options to each).
def available(args):
    have = server.available(args)
    if getattr(args, 'vpn_docker', None):
        have.add('vpn-peer')
    return have
