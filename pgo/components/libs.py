# SPDX-License-Identifier: GPL-3.0-only
"""The system libraries: musl, OpenSSL and zlib-ng, GCC counters, one profile each (pgo/README.md, component libs).

pgo/build-libs.sh generate makes the instrumented libraries (--build). They never replace the installed ones for
the whole device: pgo/libs/with-libs runs a program in a mount namespace of its own with them bound over
/lib/ld-musl-riscv64.so.1, /usr/lib/libcrypto.so.3, libssl.so.3 and libz.so.1.3.2.zlib-ng. The server runs that way
(its wrapper is bound over /kvmapp/server/NanoKVM-Server), and with it everything it starts; the system scenarios
run their programs through with-libs. Each process writes its counters under /var/tmp/nkos-pgo/{musl,openssl,zlib}
when it exits normally (not on _exit or a fatal signal: the scenarios end their daemons with SIGTERM, which they
handle).

The load is the server's (its scenarios and their weights, 80 % of the whole) and what else on the device uses
the libraries: OpenVPN with the data channel in the kernel (DCO: OpenSSL does the control channel) and in
userspace, SSH (the ciphers clients choose, and compression), TLS with curl (RSA and ECDSA certificates, TLS 1.3
and 1.2, bulk and many short connections), apk (index, fetch, signature check, unpacking: zlib) and digests. The
counters are weighted by time (WEIGHTING): a scenario's counts per second, times its weight.
"""

import shlex
import shutil
import subprocess
import tempfile
import time
from contextlib import ExitStack
from pathlib import Path

import device
from components import Scenario
from components import server

NAME = 'libs'
KIND = 'gcc'
WEIGHTING = 'time'
PARTS = {'musl': ('soc/sg2002/musl/profile/manifest.json', 'musl.gcda.tar.xz'),
         'openssl': ('soc/sg2002/crypto/openssl-c906/profile/manifest.json', 'openssl.gcda.tar.xz'),
         'zlib': ('soc/sg2002/zlib-ng/profile/manifest.json', 'zlib.gcda.tar.xz')}
MANIFEST = PARTS['musl'][0]
COUNTERS = '/var/tmp/nkos-pgo'
SERVICE = 'nanokvm-app'
LIBS = f'{device.STAGE}/libs'
WITH = f'{LIBS}/with-libs'
WORK = f'{device.STAGE}/work'
PROGRAMS = {f'{LIBS}/{n}': n for n in ('ld-musl-riscv64.so.1', 'libcrypto.so.3', 'libssl.so.3',
                                       'libz.so.1.3.2.zlib-ng', 'with-libs')}
PROGRAMS['/kvmapp/server/NanoKVM-Server'] = 'NanoKVM-Server'
PROCESSES = ['NanoKVM-Server', 'nkos-torrent']
# The device's own sshd serves the recorder too: not measured.
MEASURED = PROCESSES + ['openvpn', 'ssh', 'curl', 'openssl', 'apk']
STATE = server.STATE
VPN_IMAGE = 'nkos-pgo-vpnpeer:1'
VPN_NET = ('10.199.0.1', '10.199.0.2')   # the device, the peer


def with_libs(cmd):
    return f'{WITH} {cmd}'


def bg(c, name, cmd, libs=True):
    """cmd (through with-libs unless libs is false) in the background, its pid in WORK/name.pid (with-libs execs:
    the pid is the program's)."""
    cmd = with_libs(cmd) if libs else cmd
    c.device.run(f'cd {WORK} && (setsid {cmd} > {name}.log 2>&1 < /dev/null & echo $! > {name}.pid)')


def stop_bg(c, name, secs=30):
    """SIGTERM to the background program (it exits and writes its counters), SIGKILL after secs."""
    c.device.run(f'p=$(cat {WORK}/{name}.pid 2>/dev/null); [ -n "$p" ] || exit 0; kill $p 2>/dev/null; n=0; '
                 f'while kill -0 $p 2>/dev/null && [ $n -lt {secs * 2} ]; do sleep 0.5; n=$((n+1)); done; '
                 f'kill -9 $p 2>/dev/null; rm -f {WORK}/{name}.pid; true')


def wait_log(c, name, text, secs):
    deadline = time.monotonic() + secs
    while time.monotonic() < deadline:
        if c.device.run(f'grep -q {shlex.quote(text)} {WORK}/{name}.log && echo y || true').strip():
            return
        time.sleep(1)
    raise RuntimeError(f'{name}: no "{text}" in {secs} s: ' + c.device.run(f'tail -5 {WORK}/{name}.log; true'))


# --- what the scenarios share: keys and certificates (made here, a fresh set per run), data files ---

def local(*cmd, cwd=None):
    subprocess.run(cmd, cwd=cwd, check=True, capture_output=True)


def make_assets(d):
    """A CA, RSA-2048 and ECDSA P-256 certificates for localhost (TLS), the OpenVPN server (the device) and client
    (the peer) certificates, SSH keys. Throwaway: they exist for one run."""
    d = str(d)
    ossl = shutil.which('openssl')
    local(ossl, 'req', '-x509', '-newkey', 'rsa:2048', '-nodes', '-days', '2', '-subj', '/CN=nkos-pgo CA',
          '-keyout', 'ca.key', '-out', 'ca.crt', cwd=d)
    exts = {'localhost': 'subjectAltName=DNS:localhost\nextendedKeyUsage=serverAuth\n',
            'vpnserver': 'extendedKeyUsage=serverAuth\nkeyUsage=digitalSignature,keyEncipherment\n',
            'vpnclient': 'extendedKeyUsage=clientAuth\nkeyUsage=digitalSignature\n'}
    for name, key, ext in (('rsa', 'rsa:2048', 'localhost'), ('ec', 'ec', 'localhost'),
                           ('vpnserver', 'rsa:2048', 'vpnserver'), ('vpnclient', 'rsa:2048', 'vpnclient')):
        keyopt = ['-newkey', key] if key != 'ec' else ['-newkey', 'ec', '-pkeyopt', 'ec_paramgen_curve:P-256']
        local(ossl, 'req', '-new', *keyopt, '-nodes', '-subj', f'/CN={ext}', '-keyout', f'{name}.key',
              '-out', f'{name}.csr', cwd=d)
        Path(d, f'{name}.ext').write_text(exts[ext])
        local(ossl, 'x509', '-req', '-in', f'{name}.csr', '-CA', 'ca.crt', '-CAkey', 'ca.key', '-CAcreateserial',
              '-days', '2', '-extfile', f'{name}.ext', '-out', f'{name}.crt', cwd=d)
    local('ssh-keygen', '-q', '-t', 'ed25519', '-N', '', '-f', 'ssh_host', cwd=d)
    local('ssh-keygen', '-q', '-t', 'ed25519', '-N', '', '-f', 'ssh_id', cwd=d)


def begin(comp, c):
    d = Path(tempfile.mkdtemp(prefix='nkos-pgo-libs-'))
    c.libs_assets = d
    make_assets(d)
    dev = c.device
    dev.run(f'mkdir -p {WORK}/ssh {WORK}/x && chmod 700 {WORK}')
    for f in ('ca.crt', 'rsa.crt', 'rsa.key', 'ec.crt', 'ec.key', 'vpnserver.crt', 'vpnserver.key'):
        dev.put(d / f, f'{WORK}/{f}', '0600')
    dev.put(d / 'ssh_host', f'{WORK}/ssh/host', '0600')
    dev.put(d / 'ssh_id', f'{WORK}/ssh/id', '0600')
    dev.put(d / 'ssh_id.pub', f'{WORK}/ssh/authorized_keys', '0600')
    (d / 'sshd_config').write_text(
        f'Port 2222\nListenAddress 127.0.0.1\nHostKey {WORK}/ssh/host\nAuthorizedKeysFile {WORK}/ssh/authorized_keys\n'
        f'PermitRootLogin prohibit-password\nPasswordAuthentication no\nKbdInteractiveAuthentication no\n'
        f'StrictModes no\nUseDNS no\nPidFile none\n')
    dev.put(d / 'sshd_config', f'{WORK}/ssh/sshd_config', '0600')
    # Data: random (ciphers, digests: incompressible) and the device's own files (compression).
    dev.run(f'cd {WORK} && dd if=/dev/urandom of=rand.bin bs=1M count=32 2>/dev/null && '
            f'tar -cf - /usr/share /etc /usr/lib 2>/dev/null | head -c 16777216 > text.bin', timeout=300)


def remove_vpn_peer(c):
    if getattr(c, 'vpn_container', None):
        subprocess.run(shlex.split(c.args.vpn_docker) + ['rm', '-f', c.vpn_container], check=True)
        c.vpn_container = None


def end(comp, c):
    with ExitStack() as cleanup:
        if getattr(c, 'libs_assets', None):
            cleanup.callback(shutil.rmtree, c.libs_assets, ignore_errors=True)
        cleanup.callback(remove_vpn_peer, c)
        for name in ('openvpn', 's_server', 'sshd'):
            cleanup.callback(stop_bg, c, name, 5)


SYSTEM = set()  # the scenarios that do not use the server (it is stopped during them)


def before(comp, c):
    """Empty counters; the server started afresh for its scenarios, stopped during the others."""
    dev = c.device
    dev.service(SERVICE, 'stop')
    for p in PROCESSES:
        dev.wait_gone(p)
    dev.run(f'rm -rf {COUNTERS} && mkdir -p {COUNTERS}')
    if c.scenario.name not in SYSTEM:
        dev.service(SERVICE, 'start')
        dev.wait_http()
        time.sleep(3)


# --- the system scenarios ---

def sha(c):
    """Digests of 32 MB each, as the server checks images (SHA-256), libtransmission pieces (SHA-1) and apk."""
    out = c.device.run(f'cd {WORK} && for a in sha256 sha1 sha512 sha256 sha384; do {with_libs("openssl dgst")} '
                       f'-$a rand.bin; done', timeout=600)
    if len(out.split('\n')) < 5 or '= ' not in out:
        raise RuntimeError(f'openssl dgst: {out[-300:]}')
    return {'megabytes': 160}


def tls(c):
    """curl against openssl s_server on 127.0.0.1 (both through with-libs): RSA and ECDSA certificates, TLS 1.3
    (AES-128-GCM, AES-256-GCM, ChaCha20-Poly1305) and TLS 1.2 (ECDHE-RSA-AES128-GCM), 32 MB each, then 20 short
    connections to each server (handshakes)."""
    curl = (f'{with_libs("curl")} -sS -o /dev/null -w "%{{size_download}}\\n" --cacert {WORK}/ca.crt '
            f'--resolve localhost:4433:127.0.0.1 --resolve localhost:4434:127.0.0.1')
    bulk = [('4433', '--tls13-ciphers TLS_AES_128_GCM_SHA256'), ('4433', '--tls13-ciphers TLS_AES_256_GCM_SHA384'),
            ('4433', '--tls13-ciphers TLS_CHACHA20_POLY1305_SHA256'),
            ('4433', '--tlsv1.2 --tls-max 1.2 --ciphers ECDHE-RSA-AES128-GCM-SHA256'),
            ('4434', '--tls13-ciphers TLS_AES_128_GCM_SHA256')]
    short = 20
    c.device.run(f'cd {WORK} && head -c 4096 rand.bin > small.bin')
    bg(c, 's_server', f'openssl s_server -quiet -WWW -accept 127.0.0.1:4433 -cert rsa.crt -key rsa.key '
                      f'-naccept {4 + short}')
    bg(c, 's_server2', f'openssl s_server -quiet -WWW -accept 127.0.0.1:4434 -cert ec.crt -key ec.key '
                       f'-naccept {1 + short}')
    time.sleep(2)
    try:
        sizes = []
        for port, opts in bulk:
            sizes.append(int(c.device.run(f'cd {WORK} && {curl} {opts} https://localhost:{port}/rand.bin',
                                          timeout=600).strip() or 0))
        for port in ('4433', '4434'):
            out = c.device.run(f'cd {WORK} && for i in $(seq {short}); do {curl} https://localhost:{port}/small.bin; '
                               f'done', timeout=600)
            sizes += [int(x) for x in out.split()]
        # Both servers end on their own after their last connection (and write their counters).
        c.device.run(f'cd {WORK} && for n in s_server s_server2; do p=$(cat $n.pid); i=0; '
                     f'while kill -0 $p 2>/dev/null && [ $i -lt 20 ]; do sleep 0.5; i=$((i+1)); done; done; true')
    finally:
        stop_bg(c, 's_server', 2)
        stop_bg(c, 's_server2', 2)
    if sizes[:len(bulk)] != [32 << 20] * len(bulk) or sizes[len(bulk):] != [4096] * (2 * short):
        raise RuntimeError(f'curl: sizes {sizes}')
    return {'megabytes': 32 * len(bulk), 'connections': len(bulk) + 2 * short}


def ssh(c):
    """ssh through with-libs to a second sshd (127.0.0.1:2222, its own keys): 32 MB up and down with each cipher
    clients choose (ChaCha20-Poly1305, AES-GCM, AES-CTR), then 16 MB of the device's files each way with compression
    (zlib). The client records: it runs the same ciphers and compression as the server. The sshd keeps the
    installed libraries: its pre-authentication process runs in a seccomp sandbox, which kills it (SIGSYS) when
    the instrumented libraries write their counters at its exit."""
    bg(c, 'sshd', f'/usr/sbin/sshd -D -e -f {WORK}/ssh/sshd_config', libs=False)
    time.sleep(2)
    cli = (f'{with_libs("ssh")} -F none -i {WORK}/ssh/id -p 2222 -o StrictHostKeyChecking=no '
           f'-o UserKnownHostsFile=/dev/null -o BatchMode=yes -o LogLevel=ERROR')
    runs = []
    try:
        for cipher in ('chacha20-poly1305@openssh.com', 'aes128-gcm@openssh.com', 'aes256-gcm@openssh.com',
                       'aes128-ctr'):
            for f, opt in (('rand.bin', f'-c {cipher}'),) + ((('text.bin', '-C'),) if cipher == 'aes128-ctr' else ()):
                up = c.device.run(f'cd {WORK} && {cli} {opt} root@127.0.0.1 "wc -c" < {f}', timeout=600).strip()
                down = c.device.run(f'cd {WORK} && {cli} {opt} root@127.0.0.1 "cat {WORK}/{f}" | wc -c',
                                    timeout=600).strip()
                runs.append((f, opt, int(up or 0), int(down or 0)))
    finally:
        stop_bg(c, 'sshd', 10)
    sizes = {'rand.bin': 32 << 20, 'text.bin': 16 << 20}
    bad = [r for r in runs if r[2] != sizes[r[0]] or r[3] != sizes[r[0]]]
    if bad:
        raise RuntimeError(f'ssh transfers: {bad}')
    return {'megabytes': sum(2 * sizes[r[0]] for r in runs) >> 20, 'transfers': len(runs)}


def openvpn(dco, use_libs=True):
    def run(c):
        """OpenVPN in TLS mode between the device and a peer in a container on this computer (--vpn-docker): the
        device waits, the peer connects (WSL's NAT lets only that direction through). RSA-2048 certificates,
        tls-crypt, renegotiation every 20 s; 24 MB each way through the tunnel. A tunnel MTU of 1180: the kernel's
        DCO does not clamp TCP's MSS, and fragments of larger packets do not reach the device through WSL's NAT
        and the Wi-Fi (WSL's eth0 has an MTU of 1280 since 2026-12-18; 1300 fit before)."""
        docker = shlex.split(c.args.vpn_docker)
        d = c.libs_assets
        if not (d / 'tc.key').exists():
            subprocess.run(docker + ['run', '--rm', '-v', f'{d}:/v', VPN_IMAGE, 'openvpn', '--genkey', 'tls-crypt',
                                     '/v/tc.key'], check=True, capture_output=True)
            subprocess.run(docker + ['run', '--rm', '-v', f'{d}:/v', VPN_IMAGE, 'chmod', '644', '/v/tc.key'],
                           check=True, capture_output=True)
            c.device.put(d / 'tc.key', f'{WORK}/tc.key', '0600')
        dev = c.device
        had = dev.run('grep -q "^ovpn " /proc/modules && echo y || true').strip()
        with ExitStack() as cleanup:
            if dco:
                dev.run('modprobe ovpn')
                if not had:
                    cleanup.callback(dev.run, 'modprobe -r ovpn')
            cleanup.callback(stop_bg, c, 'openvpn', 15)
            common = (f'--dev nkospgo0 --dev-type tun --proto udp --data-ciphers AES-256-GCM:AES-128-GCM:CHACHA20-POLY1305 '
                      f'--reneg-sec 20 --tun-mtu 1180 --verb 3')
            bg(c, 'openvpn', f'openvpn {common} --lport 1194 --float --tls-server --dh none --ca ca.crt '
                             f'--cert vpnserver.crt --key vpnserver.key --tls-crypt tc.key --remote-cert-tls client '
                             f'--ifconfig {VPN_NET[0]} {VPN_NET[1]}' + ('' if dco else ' --disable-dco'), libs=use_libs)
            # Its own container, by the ID docker run gives (not a fixed name: another recording may share the daemon).
            started = subprocess.run(docker + ['run', '-d', '--cap-add', 'NET_ADMIN', '--device',
                                     '/dev/net/tun', '-v', f'{d}:/v:ro', VPN_IMAGE, 'openvpn', *common.split(),
                                     '--remote', c.args.address, '1194', '--nobind', '--tls-client', '--ca', '/v/ca.crt',
                                     '--cert', '/v/vpnclient.crt', '--key', '/v/vpnclient.key', '--tls-crypt', '/v/tc.key',
                                     '--remote-cert-tls', 'server', '--ifconfig', VPN_NET[1], VPN_NET[0]],
                           check=True, capture_output=True, text=True)
            c.vpn_container = started.stdout.strip()
            cleanup.callback(remove_vpn_peer, c)
            wait_log(c, 'openvpn', 'Initialization Sequence Completed', 60)
            up = time.monotonic()
            kind = dev.run('ip -d link show nkospgo0').split('\n')[1:3]
            in_kernel = any(' ovpn ' in f' {line} ' for line in kind)
            if in_kernel != dco:
                raise RuntimeError(f'nkospgo0 is {"" if in_kernel else "not "}the DCO device: {kind}')
            mb = 24
            # Device to peer, then peer to device (nc closes at the end of its input; the receiver counts).
            def peer(cmd, **kw):
                return subprocess.run(docker + ['exec', c.vpn_container, 'sh', '-c', cmd], capture_output=True,
                                      text=True, **kw)
            rx = subprocess.Popen(docker + ['exec', c.vpn_container, 'sh', '-c', 'nc -l -p 5001 | wc -c'],
                                  stdout=subprocess.PIPE, text=True)
            time.sleep(1)
            dev.run(f'head -c {mb << 20} /dev/urandom | timeout 300 nc {VPN_NET[1]} 5001', timeout=330)
            sent = int(rx.communicate(timeout=60)[0].strip() or 0)
            dev.run(f"rm -f {WORK}/rx; (setsid sh -c 'timeout 300 nc -l -p 5002 | wc -c > {WORK}/rx' "
                    f"> /dev/null 2>&1 < /dev/null &)")
            time.sleep(1)
            peer(f'head -c {mb << 20} /dev/urandom | nc {VPN_NET[0]} 5002', timeout=330, check=True)
            got = 0
            for _ in range(20):
                got = int(dev.run(f'cat {WORK}/rx 2>/dev/null; true').strip() or 0)
                if got:
                    break
                time.sleep(0.5)
            # At least one renegotiation (20 s) while the tunnel is up.
            time.sleep(max(0, 25 - (time.monotonic() - up)))
            renegs = int(dev.run(f'grep -c "Control Channel: TLS" {WORK}/openvpn.log; true').strip() or 0)
        if sent != mb << 20 or got != mb << 20:
            raise RuntimeError(f'through the tunnel: {sent} and {got} bytes of {mb << 20}')
        return {'megabytes': 2 * mb, 'dco': dco, 'handshakes': renegs}
    return run


def apk(c):
    """apk through with-libs: the indexes (HTTPS from the device's repositories), a fetch of a few packages, their
    signatures and checksums verified and their contents unpacked (zlib)."""
    pk = 'python3 perl git vim'
    cmd = (f'cd {WORK} && rm -rf apk x && mkdir -p apk x && {with_libs("apk")} fetch --no-interactive -o apk {pk} && '
           f'{with_libs("apk")} verify apk/*.apk && for p in apk/*.apk; do {with_libs("apk")} extract '
           f'--allow-untrusted --destination x "$p" || exit 1; done && du -sk apk x')
    out = c.device.run(cmd, timeout=900).split()
    kb = int(out[-4]) if len(out) >= 4 else 0
    c.device.run(f'rm -rf {WORK}/apk {WORK}/x')
    if kb < 1024:
        raise RuntimeError(f'apk fetched {kb} kB')
    return {'megabytes': kb >> 10}


SYSTEM_SCENARIOS = [
    Scenario('openvpn-dco', 4, {'vpn-peer'}, openvpn(True),
             'OpenVPN, data channel in the kernel (DCO): TLS control channel, renegotiation; 24 MB each way'),
    Scenario('openvpn-userspace', 3, {'vpn-peer'}, openvpn(False),
             'OpenVPN without DCO: the data channel in OpenSSL (AES-256-GCM); 24 MB each way'),
    Scenario('ssh', 4, set(), ssh, 'SSH: 32 MB up and down per cipher, 16 MB with compression'),
    Scenario('tls', 3, set(), tls, 'curl to openssl s_server: RSA and ECDSA, TLS 1.3 and 1.2, bulk and handshakes'),
    Scenario('apk', 3, {'internet'}, apk, 'apk: indexes, fetch, verify, unpack (python3, perl, git, vim)'),
    Scenario('sha', 3, set(), sha, 'openssl dgst: SHA-256, SHA-1, SHA-512, SHA-384 over 32 MB'),
]
SYSTEM.update(s.name for s in SYSTEM_SCENARIOS)
SERVER_SHARE = 80
_server_total = sum(s.weight for s in server.SCENARIOS)
SCENARIOS = [Scenario(s.name, s.weight * SERVER_SHARE / _server_total,
                      s.needs | ({'seeder'} if s.name == 'torrent' else set()), s.run, s.describe)
             for s in server.SCENARIOS] + SYSTEM_SCENARIOS


def BROWSER(todo):  # noqa: N802 (pgo.py reads it as the component's BROWSER)
    return any(s.name not in SYSTEM for s in todo)


def options(p):
    p.add_argument('--vpn-docker', help='openvpn-*: the docker command that runs the OpenVPN peer on this computer '
                   f'(image {VPN_IMAGE}: pgo/README.md), e.g. "wsl.exe -u root -e docker"')


def available(args):
    have = server.available(args)
    if getattr(args, 'vpn_docker', None):
        have.add('vpn-peer')
    if getattr(args, 'seeder', None):
        have.add('seeder')
    return have
