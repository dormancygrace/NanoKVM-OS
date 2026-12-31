# SPDX-License-Identifier: GPL-3.0-only
"""The NanoKVM the profile is recorded on, reached over SSH as root (pgo/README.md).

The recorder changes the device only in ways it undoes: programs are bind-mounted over the installed ones from
STAGE (nothing installed is overwritten), the files a component's scenarios change are saved in STAGE and put back,
and STAGE and the counter directory are removed at the end.
"""

import io
import os
import shutil
import shlex
import subprocess
import tarfile
import tempfile
import time
from pathlib import Path

STAGE = '/var/tmp/nkos-pgo-stage'
# One recorder per device: made with mkdir (atomic), removed at the end; one left behind names its owner.
LOCK = '/run/nkos-pgo.lock'

# sampler.sh INTERVAL PROGRAM...: "UPTIME PROGRAM TICKS RSS_KB ANON_KB FILE_KB" per program and interval, until
# samples.stop. Memory from /proc/PID/status (the NanoKVM kernel has no smaps: no PSS): RssAnon is the heap and
# stacks, RssFile the program's code and the files it maps.
SAMPLER = r'''interval=$1; shift
names="$*"
g=0
# It ends at samples.stop, or when its directory is gone (the staging area removed).
while [ ! -e samples.stop ] && [ -e sampler.sh ]; do
  t=$(cut -d' ' -f1 /proc/uptime)
  g=$((g + 1)); k=0
  for n in $names; do
    tk=0; rs=0; an=0; fi=0; k=$((k + 1))
    case $n in
    # The whole system: busy time (user, nice, system, irq, softirq) of all CPUs, no memory.
    system) set -- $(head -1 /proc/stat); echo "$t $n $(($2 + $3 + $4 + $7 + $8)) 0 0 0"; continue ;;
    # Of it, the time in interrupts and in softirqs (the network stack under the Ethernet and Wi-Fi drivers).
    irq) set -- $(head -1 /proc/stat); echo "$t $n $7 0 0 0"; continue ;;
    softirq) set -- $(head -1 /proc/stat); echo "$t $n $8 0 0 0"; continue ;;
    # Kernel threads (pidof does not find them) whose name starts with what follows "kthread:" (a shell pattern:
    # kthread:kworker/*-uvcgadget). A worker of a shared pool names its current or last work: its ticks count from
    # one sample to the next only when it had the name at both (its earlier ticks were other work), summed from
    # the first sample on.
    kthread:*)
      for s in /proc/[0-9]*/stat; do
        read -r c < "${s%stat}comm" 2>/dev/null || continue
        # shellcheck disable=SC2254 # the pattern is meant to match
        case $c in ${n#kthread:}*)
          set -- $(cut -d' ' -f14,15 "$s" 2>/dev/null) 0 0
          p=${s#/proc/}; p=${p%/stat}; now=$(($1 + $2))
          eval "was=\${w_${k}_$p:-}"
          # shellcheck disable=SC2154 # was: set by the eval above
          [ "${was%:*}" = $((g - 1)) ] && eval "a_$k=\$((\${a_$k:-0} + now - ${was#*:}))"
          eval "w_${k}_$p=$g:$now" ;;
        esac
      done
      eval "tk=\${a_$k:-0}"
      echo "$t $n $tk 0 0 0"; continue ;;
    esac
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
        self.bound = []    # mount points this recorder mounted, in order
        self.created = []  # mount points made for programs the installed system does not have
        self.saved = None  # the saved state, on this computer
        self.locked = False

    def run(self, command, data=None, timeout=600, check=True):
        r = subprocess.run(self.ssh + [command], input=data, capture_output=True, timeout=timeout)
        if check and r.returncode != 0:
            raise RuntimeError(f'device: {command[:120]}: exit {r.returncode}: '
                               f'{r.stderr.decode(errors="replace").strip()[-400:]}')
        return r.stdout.decode(errors='replace')

    def put(self, local, remote, mode='0755'):
        with open(local, 'rb') as f:
            data = f.read()
        self.run(f'umask 077; cat > {shlex.quote(remote)}.part && chmod {mode} {shlex.quote(remote)}.part && '
                 f'mv {shlex.quote(remote)}.part {shlex.quote(remote)}', data=data)

    def fetch_dir(self, remote, local):
        """The files below remote (a directory on the device) into the local directory."""
        data = subprocess.run(self.ssh + [f'tar -C {shlex.quote(remote)} -cf - .'], capture_output=True,
                              check=True, timeout=600).stdout
        local.mkdir(parents=True, exist_ok=True)
        with tarfile.open(fileobj=io.BytesIO(data)) as t:
            t.extractall(local, filter='data')

    # --- one recorder at a time ---

    def lock(self):
        owner = f'{os.uname().nodename} {os.getpid()} {time.strftime("%Y-%m-%dT%H:%M:%S")}'
        out = self.run(f'mkdir {LOCK} 2>/dev/null && echo {shlex.quote(owner)} > {LOCK}/owner && echo ok || '
                       f'cat {LOCK}/owner 2>/dev/null; true').strip()
        if out != 'ok':
            raise SystemExit(f'another recording holds the device ({LOCK}: {out or "no owner"}); '
                             f'remove {LOCK} only if that recording is gone')
        self.locked = True

    def unlock(self):
        if self.locked:
            self.run(f'rm -rf {LOCK}')
            self.locked = False

    # --- the device's state ---

    def save(self, paths):
        """Saves the files and directories paths (those that exist) on this computer and notes the others, to
        restore() them. The copy (it can hold settings with keys) is readable by this user only and stays until a
        restore succeeds. Only a snapshot written whole counts as saved (self.saved): one that failed leaves nothing
        to restore, and then nothing on the device may be removed either."""
        paths = list(paths)
        quoted = ' '.join(shlex.quote(p) for p in paths)
        # -L too: a symbolic link whose target is missing is still an entry to keep (tar saves the link itself).
        present = self.run(f'for p in {quoted}; do {{ [ -e "$p" ] || [ -L "$p" ]; }} && echo "$p"; done; true').split()
        d = Path(tempfile.mkdtemp(prefix='nkos-pgo-state-'))  # 0700
        tar = d / 'state.tar'
        try:
            if present:
                r = subprocess.run(self.ssh + ['tar -cf - ' + ' '.join(shlex.quote(p) for p in present)],
                                   capture_output=True, timeout=600)
                if r.returncode != 0 or not r.stdout:
                    raise RuntimeError(f'device: saving {present} failed: {r.stderr.decode(errors="replace")[-300:]}')
                # The archive must hold every path that was present.
                with tarfile.open(fileobj=io.BytesIO(r.stdout)) as t:
                    names = {m.name.strip('/') for m in t.getmembers()}
                missing = [p for p in present if p.strip('/') not in names]
                if missing:
                    raise RuntimeError(f'device: the saved state lacks {missing}')
                fd = os.open(tar, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
                with os.fdopen(fd, 'wb') as f:
                    f.write(r.stdout)
                    f.flush()
                    os.fsync(f.fileno())
        except BaseException:
            shutil.rmtree(d, ignore_errors=True)
            raise
        # Published: complete (an archive of what was present, or none when nothing was).
        self.saved_paths, self.saved, self.saved_archive = paths, d, tar if present else None
        print(f'device state saved in {d}', flush=True)

    def restore(self):
        """Puts the saved paths back as they were (removes those that were absent). Nothing without a whole snapshot."""
        if self.saved is None:
            return
        quoted = ' '.join(shlex.quote(p) for p in self.saved_paths)
        data = self.saved_archive.read_bytes() if self.saved_archive else None
        # A mount point (a tmpfs directory) cannot be removed: its contents are. Either way the archive is unpacked
        # after every path was cleared, so a failure leaves nothing half-restored unnoticed.
        self.run(f'e=0; for p in {quoted}; do if mountpoint -q "$p" 2>/dev/null; then '
                 f'find "$p" -mindepth 1 -maxdepth 1 -exec rm -rf {{}} + || e=1; else rm -rf "$p" || e=1; fi; done; '
                 + ('tar -xf - -C / || e=1; ' if data else '') + 'exit $e', data=data)
        # Restored: the copy is no longer needed.
        shutil.rmtree(self.saved)
        self.saved = None

    # --- programs ---

    def bind(self, programs):
        """programs: {device path: local file}. Each is put in STAGE and bind-mounted over the device path. A path
        something else has mounted over stops the recording: the installed program would run instead."""
        self.run(f'umask 077; mkdir -p {STAGE}/bin')
        for target, local in programs.items():
            if target.startswith(STAGE + '/'):
                # A program of the recording only (a load generator, a daemon run by hand): put there, not mounted.
                self.run(f'mkdir -p {shlex.quote(target.rsplit("/", 1)[0])}')
                self.put(local, target)
                continue
            if self.run(f'grep -q " {target} " /proc/mounts && echo yes || true').strip():
                raise RuntimeError(f'{target} is already mounted over (another test?): unmount it first')
            staged = f'{STAGE}/bin/{target.strip("/").replace("/", "_")}'
            self.put(local, staged)
            if not self.run(f'[ -e {shlex.quote(target)} ] && echo yes || true').strip():
                self.run(f': > {shlex.quote(target)}')
                self.created.append(target)
            self.run(f'mount --bind {shlex.quote(staged)} {shlex.quote(target)}')
            self.bound.append(target)

    def unbind(self):
        """Unmounts what bind() mounted, once each, the last first."""
        while self.bound:
            self.run(f'umount {shlex.quote(self.bound.pop())}')
        while self.created:
            self.run(f'rm -f {shlex.quote(self.created.pop())}')

    def remove_counters(self, counters):
        """The counters this run wrote (the device's own, if it had any, come back with restore())."""
        self.run(f'rm -rf {shlex.quote(counters)}')

    def cleanup(self):
        """The recorder's staging directory."""
        self.run(f'rm -rf {STAGE}')

    # --- the service ---

    def service(self, name, action):
        self.run(f'rc-service {shlex.quote(name)} {action} >/dev/null 2>&1 || true', timeout=120)

    def has_service(self, name):
        """The emulated NanoKVM has the server only when it is recorded."""
        return self.run(f'rc-service -e {shlex.quote(name)} && echo y || true').strip() == 'y'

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
        self.run(f'cd {STAGE} && setsid sh sampler.sh {int(interval)} {names} > samples 2>/dev/null < /dev/null & '
                 f'echo $! > {STAGE}/sampler.pid')
        self.sampling = True

    def sampler_kill(self):
        """Ends a sampler that sampler_stop() did not (a scenario failed)."""
        if getattr(self, 'sampling', False):
            self.run(f'[ -f {STAGE}/sampler.pid ] && kill $(cat {STAGE}/sampler.pid) 2>/dev/null; true')
            self.sampling = False

    def sampler_stop(self):
        self.run(f'touch {STAGE}/samples.stop; sleep 2')
        self.sampling = False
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
