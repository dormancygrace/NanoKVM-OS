# SPDX-License-Identifier: GPL-3.0-only
"""The RustDesk add-on's daemon: LLVM counters (addons/rustdesk/pgo, pgo/README.md).

The load is pgo/load (rdload) on the device, playing a RustDesk client and the ID server on the loopback address;
the instrumented daemon (scripts/build-rustdesk-addon.py --pgo generate) runs one session per scenario against the
server's RustDesk bridge and writes its counters when it ends. A temporary /etc/nanokvm-rustdesk makes the server
open the bridge; the device must have no RustDesk configuration of its own. --build holds both programs:
nanokvm-rustdesk-pgo-generate and rdload (pgo/load, built for riscv64gc-unknown-linux-musl).
"""

import shlex
import time

from components import Scenario
from device import STAGE

NAME = 'rustdesk'
KIND = 'llvm'
MANIFEST = 'addons/rustdesk/pgo/manifest.json'
PROFILE = 'nanokvm-rustdesk.proftext.xz'
COUNTERS = '/var/tmp/nanokvm-rustdesk-pgo'
SERVICE = 'nanokvm-app'
BROWSER = False
WORK = f'{STAGE}/rd'
DAEMON, LOAD = f'{WORK}/daemon', f'{WORK}/rdload'
# The server too when the build directory has one (its RustDesk bridge must match the daemon).
PROGRAMS = {DAEMON: ('nanokvm-rustdesk-pgo-generate', 'nanokvm-rustdesk'), LOAD: 'rdload',
            '/kvmapp/server/NanoKVM-Server': ('NanoKVM-Server', None)}
PROCESSES = []
MEASURED = ['daemon']  # the daemon as it runs from WORK (measure)
STATE = ['/etc/nanokvm-rustdesk']
BRIDGE = '/run/nanokvm-rustdesk'


def begin(comp, c):
    d = c.device
    if d.run('[ -e /etc/nanokvm-rustdesk ] && echo yes || true').strip():
        raise RuntimeError('/etc/nanokvm-rustdesk exists: record on a device without a RustDesk configuration')
    # A server put in place by the recorder runs from its next start; it starts before the configuration exists.
    d.service(SERVICE, 'stop')
    d.wait_gone('NanoKVM-Server')
    d.service(SERVICE, 'start')
    d.wait_http()
    c.runlevel_had = bool(d.run('rc-update show default 2>/dev/null | grep -w nanokvm-rustdesk || true').strip())
    # The configuration as addons/rustdesk/pgo/record.sh wrote it: the bridge, its own sockets, no official server.
    d.run(f'''set -e; umask 077; mkdir -p {WORK}/w; head -c 18 /dev/urandom | base64 | tr -d "/+=" > {WORK}/password
mkdir /etc/nanokvm-rustdesk
cat > /etc/nanokvm-rustdesk/config.json <<EOF
{{
  "service_enabled": true, "audio_enabled": true, "webrtc_enabled": true, "listen_address": "127.0.0.1",
  "password_mode": "permanent", "password": "$(cat {WORK}/password)", "use_official_id_server": false,
  "rendezvous_server": "127.0.0.1", "server_key": "$({LOAD} --server-key)",
  "admin_socket": "{WORK}/w/control.sock", "audio_socket": "{WORK}/w/audio.sock", "codec": "auto", "max_clients": 1
}}
EOF''')
    for _ in range(30):
        if d.run(f'[ -S {BRIDGE}/media.sock ] && [ -S {BRIDGE}/webrtc.sock ] && echo up || true').strip():
            return
        time.sleep(1)
    raise RuntimeError('the server did not open its RustDesk bridge')


def before(comp, c):
    c.device.run(f'rm -rf {COUNTERS} && mkdir -p {COUNTERS}')


def after(comp, c):
    pass


def end(comp, c):
    d = c.device
    d.run('rm -rf /etc/nanokvm-rustdesk')
    # The server enables the installed add-on's service for a configuration it finds at its start; it was not
    # enabled before the recording, so it is not after it.
    if not getattr(c, 'runlevel_had', True):
        d.run('rc-service nanokvm-rustdesk stop >/dev/null 2>&1; rc-update del nanokvm-rustdesk default >/dev/null 2>&1; true')


class Hung(RuntimeError):
    pass


def session(seconds, *load):
    """One daemon and one load session. The daemon writes its counters when it exits on SIGTERM; one that does not
    exit (it can hang retrying the ID server once the load is gone) is killed, leaves no counters, and the session
    is run once more."""
    def once(c):
        d = c.device
        args = ' '.join(shlex.quote(a) for a in load)
        out = d.run(f'''set -e; cd {WORK}; rm -f w/pid
{LOAD} --dir {WORK}/w --password-file {WORK}/password --pidfile {WORK}/w/pid --seconds {seconds} {args} > load.out 2> load.err &
l=$!; sleep 1
unshare -m sh -c 'mount --bind "$1/w/webrtc.sock" "$2/webrtc.sock" && exec "$3" --config /etc/nanokvm-rustdesk/config.json' \\
    sh {WORK} {BRIDGE} {DAEMON} > daemon.log 2>&1 &
p=$!; echo $p > w/pid; sleep 2
status=0
if kill -0 $p 2>/dev/null; then wait $l || status=$?; else status=1; kill -TERM $l 2>/dev/null || true; wait $l || true; fi
kill -TERM $p 2>/dev/null || true
n=0; while kill -0 $p 2>/dev/null && [ $n -lt 30 ]; do sleep 1; n=$((n + 1)); done
if kill -0 $p 2>/dev/null; then kill -9 $p; wait $p || true; echo HUNG; exit 0; fi
wait $p || true
[ $status -eq 0 ] || {{ tail -n 8 load.err >&2; tail -n 8 daemon.log >&2; exit 1; }}
sed -n 's/^RESULT //p' load.out''', timeout=seconds + 160)
        if out.strip() == 'HUNG':
            raise Hung('the daemon did not exit on SIGTERM within 30 s')
        return {'load': out.strip()}

    def run(c):
        try:
            return once(c)
        except Hung:
            # Its counters are lost; the session again, with counters from a clean start.
            c.device.run(f'rm -rf {COUNTERS} && mkdir -p {COUNTERS}')
            return dict(once(c), retried=True)
    return run


SCENARIOS = [
    Scenario('direct-audio-input', 30, set(), session(30, '--mode', 'direct', '--audio', '--input'),
             'direct TCP session with sound and input, 30 s'),
    Scenario('relay-audio-input', 30, set(), session(45, '--mode', 'relay', '--audio', '--input'),
             'relayed session with sound and input, 45 s'),
    Scenario('relay', 10, set(), session(30, '--mode', 'relay'), 'relayed session, video only, 30 s'),
    Scenario('webrtc-audio-input', 20, set(), session(45, '--mode', 'webrtc', '--audio', '--input'),
             'WebRTC session with sound and input, 45 s'),
    Scenario('webrtc', 10, set(), session(20, '--mode', 'webrtc'), 'WebRTC session, video only, 20 s'),
]
