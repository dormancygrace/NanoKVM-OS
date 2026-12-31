# SPDX-License-Identifier: GPL-3.0-only
"""The ZeroTier add-on's agent (zerotier-one), Clang counters (pgo/README.md, component zerotier).

scripts/build-zerotier-addon.py --pgo generate makes the instrumented agent (--build). Nothing is installed: the
agent runs from the staging area with a home directory of its own there, as root (it makes its tun interface),
started for each scenario and ended with SIGTERM, on which it exits normally and writes its counters under
/var/tmp/nkos-pgo/zerotier. The add-on must not run on the device (port 9993).

The other end is a container on the recording computer (--zt-docker; image nkos-pgo-ztpeer:1, pgo/README.md):
ZeroTier built with its network controller. It creates a private network, both join it, it authorizes the device.
The two find each other through ZeroTier's roots (the device needs the internet), then directly: the device
announces its LAN address and the peer reaches it (WSL's NAT lets only that direction through; the replies follow).
With --zt-moon the peer is a root itself, at its container's address, which the device must reach: no internet needed.

The load: bulk transfers each way through the network (Salsa20/Poly1305 or AES-GMAC-SIV, the C906 GHASH),
small packets (per-packet cost), and an idle connection (keepalives, path upkeep). Weighted by time.
"""

from contextlib import ExitStack
import json
import re
import shlex
import subprocess
import time

import device
from components import Scenario

NAME = 'zerotier'
KIND = 'llvm'
WEIGHTING = 'time'
MANIFEST = 'firmware/alpine/packages/nanokvm-zerotier/profile/manifest.json'
PROFILE = 'zerotier.proftext.xz'
COUNTERS = '/var/tmp/nkos-pgo/zerotier'
SERVICE = 'nanokvm-app'   # (left running: the recorder only stops and starts it at the end)
ZT = f'{device.STAGE}/zt'
HOME = f'{ZT}/home'
PROGRAMS = {f'{ZT}/zerotier-one': 'zerotier-one'}
PROCESSES = ['zerotier-one']
MEASURED = ['zerotier-one']
STATE = []
PEER_IMAGE = 'nkos-pgo-ztpeer:1'
NET = '10.198.0'          # the device .2, the peer .3
# Physical packets of at most 1100 bytes (ZeroTier fragments larger frames itself): larger UDP packets between the
# device and a container behind WSL's NAT are lost (as for the OpenVPN peer of libs); WSL's eth0 has an MTU of 1280.
LOCAL_CONF = json.dumps({'physical': {'0.0.0.0/0': {'mtu': 1100}}})


def docker(c):
    return shlex.split(c.args.zt_docker)


def peer(c, cmd, check=True, timeout=120):
    r = subprocess.run(docker(c) + ['exec', c.zt_container, 'sh', '-c', cmd], capture_output=True, text=True, timeout=timeout)
    if check and r.returncode:
        raise RuntimeError(f'peer: {cmd[:80]}: {r.stderr.strip()[-300:]}')
    return r.stdout


def peer_api(c, method, path, body=None):
    data = f"--post-data '{json.dumps(body)}'" if body is not None else ''
    out = peer(c, f'wget -qO- --header "X-ZT1-Auth: $(cat /z/authtoken.secret)" {data} '
                  f'http://127.0.0.1:9993{path}')
    return json.loads(out) if out.strip() else None


def dev_api(c, path, body=None):
    data = f"-X POST -d '{json.dumps(body)}'" if body is not None else ''
    out = c.device.run(f'curl -sf -H "X-ZT1-Auth: $(cat {HOME}/authtoken.secret)" {data} http://127.0.0.1:9993{path}')
    return json.loads(out) if out.strip() else None


def start(c):
    dev = c.device
    dev.run(f"mkdir -p {HOME} && echo '{LOCAL_CONF}' > {HOME}/local.conf && cd {ZT} && "
            f'(setsid ./zerotier-one -U {HOME} > zt.log 2>&1 < /dev/null & echo $! > zt.pid)')
    for _ in range(60):
        if dev.run(f'[ -s {HOME}/authtoken.secret ] && curl -sf -H "X-ZT1-Auth: $(cat {HOME}/authtoken.secret)" '
                   f'http://127.0.0.1:9993/status >/dev/null && echo y || true').strip():
            return
        time.sleep(1)
    raise RuntimeError('zerotier-one did not start: ' + dev.run(f'tail -5 {ZT}/zt.log; true'))


def stop(c, secs=30):
    """SIGTERM: the agent leaves its networks, exits and writes its counters."""
    c.device.run(f'p=$(cat {ZT}/zt.pid 2>/dev/null); [ -n "$p" ] || exit 0; kill $p 2>/dev/null; n=0; '
                 f'while kill -0 $p 2>/dev/null && [ $n -lt {secs * 2} ]; do sleep 0.5; n=$((n+1)); done; '
                 f'kill -9 $p 2>/dev/null; rm -f {ZT}/zt.pid; true')


def wait_network(c, secs=180):
    """The device has its address on the network and the peer answers through it, directly (not relayed)."""
    deadline = time.monotonic() + secs
    while time.monotonic() < deadline:
        nets = dev_api(c, '/network') or []
        if any(f'{NET}.2/24' in n.get('assignedAddresses', []) and n.get('status') == 'OK' for n in nets):
            if c.device.run(f'ping -c1 -W2 {NET}.3 >/dev/null 2>&1 && echo y || true').strip():
                peers = dev_api(c, '/peer') or []
                direct = [p for p in peers if p.get('address') == c.zt_peer and
                          any(path.get('active') for path in p.get('paths', []))]
                if direct:
                    return
        time.sleep(2)
    raise RuntimeError('ZeroTier: no direct path to the peer: ' + json.dumps(dev_api(c, '/peer'))[:400])


def wait_peer(c):
    for _ in range(30):
        if peer(c, 'test -s /z/authtoken.secret && echo y || true', check=False).strip():
            break
        time.sleep(1)
    time.sleep(2)


def begin(comp, c):
    dev = c.device
    if dev.run('pidof zerotier-one || netstat -lnu 2>/dev/null | grep -q ":9993 " && echo busy || true').strip():
        raise RuntimeError('ZeroTier already runs on the device (port 9993)')
    # Its own container, by the ID docker run gives (not a fixed name: another recording may share the daemon).
    c.zt_container = subprocess.run(
        docker(c) + ['run', '-d', '--cap-add', 'NET_ADMIN', '--device', '/dev/net/tun', PEER_IMAGE, 'sh', '-c',
                     f"mkdir -p /z && echo '{LOCAL_CONF}' > /z/local.conf && exec zerotier-one -U /z"],
        check=True, capture_output=True, text=True).stdout.strip()
    wait_peer(c)
    if c.args.zt_moon:
        moon(c)
        wait_peer(c)
    c.zt_peer = peer_api(c, 'GET', '/status')['address']
    net = peer_api(c, 'POST', f'/controller/network/{c.zt_peer}______', {
        'name': 'nkos-pgo', 'private': True, 'v4AssignMode': {'zt': False},
        'routes': [{'target': f'{NET}.0/24'}]})
    c.zt_net = net['nwid']
    peer_api(c, 'POST', f'/network/{c.zt_net}', {})
    peer_api(c, 'POST', f'/controller/network/{c.zt_net}/member/{c.zt_peer}',
             {'authorized': True, 'ipAssignments': [f'{NET}.3']})
    # The device's identity, made at its first start; its membership stays in its home for every later start.
    start(c)
    c.zt_device = dev_api(c, '/status')['address']
    dev_api(c, f'/network/{c.zt_net}', {})
    peer_api(c, 'POST', f'/controller/network/{c.zt_net}/member/{c.zt_device}',
             {'authorized': True, 'ipAssignments': [f'{NET}.2']})
    wait_network(c)
    stop(c)


def moon(c):
    """The peer as a root of the device (a moon) at its container's address: both get the same signed file."""
    address = subprocess.run(docker(c) + ['inspect', '-f', '{{range .NetworkSettings.Networks}}{{.IPAddress}}{{end}}',
                                          c.zt_container], check=True, capture_output=True, text=True).stdout.strip()
    world = json.loads(peer(c, 'zerotier-one -i initmoon /z/identity.public'))
    world['roots'][0]['stableEndpoints'] = [f'{address}/9993']
    signed = peer(c, f"cd /z && echo '{json.dumps(world)}' > moon.json && zerotier-one -i genmoon moon.json >/dev/null && "
                     'mkdir -p moons.d && mv 000000*.moon moons.d/ && cd moons.d && ls && base64 *.moon').split()
    subprocess.run(docker(c) + ['restart', c.zt_container], check=True, capture_output=True)
    c.device.run(f'mkdir -p {HOME}/moons.d && base64 -d > {HOME}/moons.d/{signed[0]}', data=''.join(signed[1:]).encode())


def remove_peer(c):
    if getattr(c, 'zt_container', None):
        subprocess.run(docker(c) + ['rm', '-f', c.zt_container], check=True)
        c.zt_container = None


def end(comp, c):
    with ExitStack() as cleanup:
        cleanup.callback(c.device.run, f'rm -rf {COUNTERS} {HOME}', check=False)
        cleanup.callback(remove_peer, c)
        stop(c, 5)


def before(comp, c):
    c.device.run(f'rm -rf {COUNTERS}')
    start(c)
    wait_network(c)


def after(comp, c):
    stop(c)


# --- the scenarios ---

def transfer(c):
    """24 MB from the device to the peer, then 24 MB back, through the network (TCP)."""
    mb = 24
    rx = subprocess.Popen(docker(c) + ['exec', c.zt_container, 'sh', '-c', 'nc -l -p 5001 | wc -c'],
                          stdout=subprocess.PIPE, text=True)
    time.sleep(1)
    c.device.run(f'head -c {mb << 20} /dev/urandom | timeout 300 nc {NET}.3 5001', timeout=330)
    sent = int(rx.communicate(timeout=60)[0].strip() or 0)
    c.device.run(f"rm -f {ZT}/rx; (setsid sh -c 'timeout 300 nc -l -p 5002 | wc -c > {ZT}/rx' "
                 f"> /dev/null 2>&1 < /dev/null &)")
    time.sleep(1)
    peer(c, f'head -c {mb << 20} /dev/urandom | nc {NET}.2 5002', timeout=330)
    got = 0
    for _ in range(20):
        got = int(c.device.run(f'cat {ZT}/rx 2>/dev/null; true').strip() or 0)
        if got:
            break
        time.sleep(0.5)
    if sent != mb << 20 or got != mb << 20:
        raise RuntimeError(f'through ZeroTier: {sent} and {got} bytes of {mb << 20}')
    return {'megabytes': 2 * mb}


def small(c):
    """3000 pings of 64 bytes each way (one every 10 ms): the per-packet path."""
    n = 3000
    out = c.device.run(f'ping -q -c {n} -i 0.01 -s 64 {NET}.3', timeout=300)
    back = peer(c, f'ping -q -c {n} -i 0.01 -s 64 {NET}.2', timeout=300)
    got = [int(m.group(1)) if m else 0 for m in (re.search(r'(\d+) (?:packets )?received', x) for x in (out, back))]
    if min(got) < n * 0.95:
        raise RuntimeError(f'ping: {got} of {n} answered')
    return {'packets': 4 * n}


def idle(c):
    """90 s connected and idle: keepalives, path checks, the controller's updates."""
    time.sleep(90)
    return {'seconds': 90}


SCENARIOS = [
    Scenario('transfer', 50, {'zt-peer'}, transfer, 'ZeroTier: 24 MB each way'),
    Scenario('small', 20, {'zt-peer'}, small, 'ZeroTier: 3000 small pings each way'),
    Scenario('idle', 30, {'zt-peer'}, idle, 'ZeroTier: idle connection, 90 s'),
]
BROWSER = False


def options(p):
    p.add_argument('--zt-moon', action='store_true', help='zerotier: the peer is a root of the device too, which must '
                   "reach the container's address (the emulated NanoKVM)")
    p.add_argument('--zt-docker', help='zerotier: the docker command that runs the ZeroTier peer on this computer '
                   f'(image {PEER_IMAGE}: pgo/README.md), e.g. "wsl.exe -u root -e docker"')


def available(args):
    return {'zt-peer'} if getattr(args, 'zt_docker', None) else set()
