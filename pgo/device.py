# SPDX-License-Identifier: GPL-3.0-only
"""The NanoKVM the profile is recorded on, reached over SSH as root (pgo/README.md).

The recorder changes the device only in ways it undoes: programs are bind-mounted over the installed ones from
STAGE (nothing installed is overwritten), the files a component's scenarios change are saved in STAGE and put back,
and STAGE and the counter directory are removed at the end.
"""

import io
import shlex
import subprocess
import tarfile
import time

STAGE = '/var/tmp/nkos-pgo-stage'

# sampler.sh INTERVAL PROGRAM...: "UPTIME PROGRAM TICKS RSS_KB ANON_KB FILE_KB" per program and interval, until
# samples.stop. Memory from /proc/PID/status (the NanoKVM kernel has no smaps: no PSS): RssAnon is the heap and
# stacks, RssFile the program's code and the files it maps.
SAMPLER = r'''interval=$1; shift
names="$*"
while [ ! -e samples.stop ]; do
  t=$(cut -d' ' -f1 /proc/uptime)
  for n in $names; do
    tk=0; rs=0; an=0; fi=0
    for p in $(pidof "$n"); do
      set -- $(cut -d' ' -f14,15 /proc/$p/stat 2>/dev/null) 0 0
      tk=$((tk + $1 + $2))
      m=$(awk '/^VmRSS:/ {r = $2} /^RssAnon:/ {a = $2} /^RssFile:/ {f = $2} END {print r + 0, a + 0, f + 0}' /proc/$p/status 2>/dev/null)
      set -- $m 0 0 0
      rs=$((rs + $1)); an=$((an + $2)); fi=$((fi + $3))
    done
    echo "$t $n $tk $rs $an $fi"
  done
  sleep "$interval"
done
'''


class Device:
    def __init__(self, ssh):
        """ssh: the command that runs a shell command on the device, as a list (ssh root@HOST, with options)."""
        self.ssh = list(ssh)
        self.bound = []
        self.created = []  # mount points made for programs the installed system does not have

    def run(self, command, data=None, timeout=600, check=True):
        r = subprocess.run(self.ssh + [command], input=data, capture_output=True, timeout=timeout)
        if check and r.returncode != 0:
            raise RuntimeError(f'device: {command[:120]}: exit {r.returncode}: '
                               f'{r.stderr.decode(errors="replace").strip()[-400:]}')
        return r.stdout.decode(errors='replace')

    def put(self, local, remote, mode='0755'):
        with open(local, 'rb') as f:
            data = f.read()
        self.run(f'cat > {shlex.quote(remote)}.part && chmod {mode} {shlex.quote(remote)}.part && '
                 f'mv {shlex.quote(remote)}.part {shlex.quote(remote)}', data=data)

    def fetch_dir(self, remote, local):
        """The files below remote (a directory on the device) into the local directory."""
        data = subprocess.run(self.ssh + [f'tar -C {shlex.quote(remote)} -cf - .'], capture_output=True,
                              check=True, timeout=600).stdout
        local.mkdir(parents=True, exist_ok=True)
        with tarfile.open(fileobj=io.BytesIO(data)) as t:
            t.extractall(local, filter='data')

    # --- the device's state ---

    def save(self, paths):
        """Saves the files and directories paths (those that exist) and notes the others, to restore() them."""
        self.saved_paths = list(paths)
        quoted = ' '.join(shlex.quote(p) for p in paths)
        present = self.run(f'for p in {quoted}; do [ -e "$p" ] && echo "$p"; done; true').split()
        # BusyBox tar makes no empty archive: with nothing present, none is made and restore() only removes.
        self.run(f'mkdir -p {STAGE} && rm -f {STAGE}/state.tar' +
                 (f' && tar -cf {STAGE}/state.tar {" ".join(shlex.quote(p) for p in present)}' if present else ''))

    def restore(self):
        quoted = ' '.join(shlex.quote(p) for p in self.saved_paths)
        self.run(f'set -e; for p in {quoted}; do rm -rf "$p"; done; '
                 f'if [ -f {STAGE}/state.tar ]; then tar -xf {STAGE}/state.tar -C /; fi')

    # --- programs ---

    def bind(self, programs):
        """programs: {device path: local file}. Each is put in STAGE and bind-mounted over the device path."""
        self.run(f'mkdir -p {STAGE}/bin')
        for target, local in programs.items():
            if target.startswith(STAGE + '/'):
                # A program of the recording only (a load generator, a daemon run by hand): put there, not mounted.
                self.run(f'mkdir -p {shlex.quote(target.rsplit("/", 1)[0])}')
                self.put(local, target)
                continue
            staged = f'{STAGE}/bin/{target.strip("/").replace("/", "_")}'
            self.put(local, staged)
            if not self.run(f'[ -e {shlex.quote(target)} ] && echo yes || true').strip():
                self.run(f': > {shlex.quote(target)}')
                self.created.append(target)
            self.run(f'grep -q " {target} " /proc/mounts || mount --bind {shlex.quote(staged)} {shlex.quote(target)}')
            self.bound.append(target)

    def unbind(self):
        for target in self.bound:
            self.run(f'while grep -q " {target} " /proc/mounts; do umount {shlex.quote(target)}; done')
        for target in self.created:
            self.run(f'rm -f {shlex.quote(target)}')
        self.bound, self.created = [], []

    def cleanup(self, counters):
        self.run(f'rm -rf {STAGE} {shlex.quote(counters)}')

    # --- the service ---

    def service(self, name, action):
        self.run(f'rc-service {shlex.quote(name)} {action} >/dev/null 2>&1 || true', timeout=120)

    def wait_gone(self, program, secs=30):
        """Waits until no process runs program (its counters are written when it exits)."""
        deadline = time.monotonic() + secs
        while time.monotonic() < deadline:
            if not self.run(f'pidof {shlex.quote(program)} || true').strip():
                return
            time.sleep(0.5)
        raise RuntimeError(f'{program} still runs {secs} s after the stop')

    def wait_http(self, secs=60):
        """Waits until the web server answers on the device."""
        deadline = time.monotonic() + secs
        while time.monotonic() < deadline:
            code = self.run('curl -sk -o /dev/null -w "%{http_code}" https://127.0.0.1/ || true').strip()
            if code.startswith(('2', '3')):
                return
            time.sleep(1)
        raise RuntimeError('the web server did not answer')

    def sampler_start(self, programs, interval=1):
        """Once per interval, for each program: its processes' CPU ticks (utime + stime) and memory (RSS, and of it
        RssAnon and RssFile, kB), summed, into a file on the device; sampler_stop() ends it and returns the
        samples."""
        self.run(f'mkdir -p {STAGE} && rm -f {STAGE}/samples {STAGE}/samples.stop && cat > {STAGE}/sampler.sh',
                 data=SAMPLER.encode())
        names = ' '.join(shlex.quote(p) for p in programs)
        self.run(f'cd {STAGE} && (setsid sh sampler.sh {int(interval)} {names} > samples 2>/dev/null < /dev/null &)')

    def sampler_stop(self):
        self.run(f'touch {STAGE}/samples.stop; sleep 2')
        samples = []
        for line in self.run(f'cat {STAGE}/samples').splitlines():
            t, name, ticks, rss, anon, files = line.split()
            samples.append((float(t), name, int(ticks), int(rss), int(anon), int(files)))
        return samples

    def ticks(self, programs):
        """utime + stime (clock ticks) of every process running one of programs, summed."""
        names = ' '.join(shlex.quote(p) for p in programs)
        out = self.run(f'for n in {names}; do for p in $(pidof $n); do cut -d" " -f14,15 /proc/$p/stat; done; done; true')
        return sum(int(a) + int(b) for a, b in (line.split() for line in out.split('\n') if line.strip()))
