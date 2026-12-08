# SPDX-License-Identifier: GPL-3.0-only
"""The computer the NanoKVM is attached to by USB, for scenarios that need one (pgo/README.md).

The server's virtual media, HID and USB audio code runs only when a host reads the drive, reads the keyboard and
pointer and plays into the sound card. Two kinds:

  ssh:USER@HOST[:PORT][,key=PATH]
                         a Linux computer (a virtual machine with the NanoKVM passed through will do, except for
                         audio: VirtualBox does not pass an isochronous stream). Needs blockdev, sha256sum,
                         evtest (input) and, for audio, speaker-test (alsa-utils). sshexe: instead of ssh: reaches it
                         through Windows' ssh.exe from WSL (key=: a Windows path).
  windows                the Windows computer this recorder runs on (WSL): audio only, a tone played into the
                         NanoKVM's sound card by name; the default output is not changed.

Input goes to the host: the ssh host's console is switched to a terminal that discards what is typed.
"""

import os
import re
import shlex
import shutil
import subprocess
import time
import uuid

TONE_PS1 = r'''
param([int]$Seconds = 10)
Add-Type -TypeDefinition @"
using System; using System.Runtime.InteropServices; using System.Threading;
public static class Tone {
  [StructLayout(LayoutKind.Sequential, CharSet=CharSet.Unicode)] public struct CAPS { public ushort mid, pid; public uint ver; [MarshalAs(UnmanagedType.ByValTStr, SizeConst=32)] public string name; public uint formats; public ushort channels, r; public uint support; }
  [StructLayout(LayoutKind.Sequential)] public struct FMT { public ushort tag, channels; public uint rate, bytes; public ushort align, bits, size; }
  [StructLayout(LayoutKind.Sequential)] public struct HDR { public IntPtr data; public uint length, recorded; public IntPtr user; public uint flags, loops; public IntPtr next, reserved; }
  [DllImport("winmm.dll")] static extern uint waveOutGetNumDevs();
  [DllImport("winmm.dll", CharSet=CharSet.Unicode)] static extern uint waveOutGetDevCaps(UIntPtr id, ref CAPS c, uint size);
  [DllImport("winmm.dll")] static extern uint waveOutOpen(out IntPtr h, uint id, ref FMT f, IntPtr cb, IntPtr inst, uint flags);
  [DllImport("winmm.dll")] static extern uint waveOutPrepareHeader(IntPtr h, IntPtr hdr, uint size);
  [DllImport("winmm.dll")] static extern uint waveOutWrite(IntPtr h, IntPtr hdr, uint size);
  [DllImport("winmm.dll")] static extern uint waveOutUnprepareHeader(IntPtr h, IntPtr hdr, uint size);
  [DllImport("winmm.dll")] static extern uint waveOutReset(IntPtr h);
  [DllImport("winmm.dll")] static extern uint waveOutClose(IntPtr h);
  public static string Play(string part, int seconds) {
    for (uint i = 0; i < waveOutGetNumDevs(); i++) {
      var c = new CAPS(); waveOutGetDevCaps((UIntPtr)i, ref c, (uint)Marshal.SizeOf(c));
      if (c.name.IndexOf(part, StringComparison.OrdinalIgnoreCase) < 0) continue;
      var f = new FMT { tag = 1, channels = 2, rate = 48000, bits = 16, align = 4, bytes = 192000 };
      IntPtr h; if (waveOutOpen(out h, i, ref f, IntPtr.Zero, IntPtr.Zero, 0) != 0) return "open failed: " + c.name;
      int n = 48000 * seconds; var pcm = new short[n * 2];
      for (int k = 0; k < n; k++) { short v = (short)(6000 * Math.Sin(2 * Math.PI * 440 * k / 48000.0)); pcm[2*k] = v; pcm[2*k+1] = v; }
      IntPtr data = Marshal.AllocHGlobal(pcm.Length * 2); Marshal.Copy(pcm, 0, data, pcm.Length);
      var hdr = new HDR { data = data, length = (uint)(pcm.Length * 2) };
      IntPtr ph = Marshal.AllocHGlobal(Marshal.SizeOf(hdr)); Marshal.StructureToPtr(hdr, ph, false);
      waveOutPrepareHeader(h, ph, (uint)Marshal.SizeOf(hdr)); waveOutWrite(h, ph, (uint)Marshal.SizeOf(hdr));
      Thread.Sleep(seconds * 1000 + 300); waveOutReset(h); waveOutUnprepareHeader(h, ph, (uint)Marshal.SizeOf(hdr));
      waveOutClose(h); Marshal.FreeHGlobal(ph); Marshal.FreeHGlobal(data);
      return "played " + c.name;
    }
    return "no output device named like " + part;
  }
}
"@
# "Speakers (NanoKVM)"; earlier firmware: "Speakers (NanoKVM Audio)", "Speakers (AC Interface)".
foreach ($part in 'NanoKVM)', 'NanoKVM Audio', 'AC Interface') {
    $played = [Tone]::Play($part, $Seconds)
    if (-not $played.StartsWith('no output device named like ')) { break }
}
$played
'''


class NoHost:
    name = 'none'
    can = frozenset()

    def describe(self):
        return 'no USB host'


class SshHost:
    """A Linux computer the NanoKVM is attached to."""
    name = 'ssh'
    can = frozenset({'media', 'input', 'audio'})

    def __init__(self, spec, program='ssh'):
        # USER@HOST[:PORT][,key=PATH]
        spec, _, extra = spec.partition(',')
        key = extra[4:] if extra.startswith('key=') else ''
        target, _, port = spec.partition(':')
        self.ssh = ([program, '-o', 'BatchMode=yes', '-o', 'ConnectTimeout=10', '-o', 'StrictHostKeyChecking=accept-new']
                    + (['-i', key, '-o', 'IdentitiesOnly=yes'] if key else []) + (['-p', port] if port else []) + [target])
        self.vt = None

    def describe(self):
        return 'Linux host ' + self.ssh[-1]

    def run(self, command, timeout=900):
        r = subprocess.run(self.ssh + [command], capture_output=True, text=True, timeout=timeout)
        if r.returncode != 0:
            raise RuntimeError(f'host: {command[:100]}: {r.stderr.strip()[-300:]}')
        return r.stdout

    def media(self, size, timeout=60):
        """The host's block device of the NanoKVM drive of size bytes, once it appears."""
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            # Only a USB drive: a virtual machine may boot from a DVD of the same image.
            out = self.run('for d in /sys/block/sr* /sys/block/sd*; do [ -e "$d" ] || continue; '
                           'readlink -f "$d" | grep -q /usb || continue; '
                           f'n=/dev/${{d##*/}}; [ "$(blockdev --getsize64 $n 2>/dev/null)" = {int(size)} ] && echo $n; done; true')
            if out.strip():
                return out.split()[0]
            time.sleep(2)
        raise RuntimeError(f'the host shows no drive of {size} bytes')

    def read_media(self, size):
        """Reads the whole NanoKVM drive once, uncached; returns its SHA-256."""
        dev = self.media(size)
        return self.run(f'echo 3 > /proc/sys/vm/drop_caches; sha256sum {dev}').split()[0]

    def input_sink(self, on):
        """Takes the NanoKVM's keyboard and pointer away from the host's console (on), or gives them back (off). Each
        of its input devices is grabbed (EVIOCGRAB, evtest --grab) by a process that discards the events: the host's
        kernel still reads every report (the server's HID path does all its work), but nothing typed reaches a
        console or a program. Input must not start unless every device is grabbed."""
        if not on:
            self.run('[ -f /run/nkos-pgo-grab.pids ] && kill $(cat /run/nkos-pgo-grab.pids) 2>/dev/null; '
                     'rm -f /run/nkos-pgo-grab.pids /run/nkos-pgo-grab-*.log; true')
            return
        if not self.run('command -v evtest || true').strip():
            raise RuntimeError('the host has no evtest (Alpine: apk add evtest, community): no input is sent')
        devices = []
        for _ in range(20):
            devices = self.run('for e in /sys/class/input/event*; do grep -q NanoKVM "$e/device/name" 2>/dev/null && '
                               'echo "/dev/input/${e##*/}"; done; true').split()
            if devices:
                break
            time.sleep(0.5)
        if not devices:
            raise RuntimeError('the host shows no NanoKVM input device: no input is sent')
        starts = '; '.join(f'setsid evtest --grab {d} > /run/nkos-pgo-grab-{i}.log 2>&1 < /dev/null & echo $! >> /run/nkos-pgo-grab.pids'
                           for i, d in enumerate(devices))
        self.run(f'rm -f /run/nkos-pgo-grab.pids; {starts}; sleep 1')
        check = self.run('n=0; for p in $(cat /run/nkos-pgo-grab.pids); do kill -0 $p 2>/dev/null || n=$((n+1)); done; '
                         'grep -l "grabbed by another" /run/nkos-pgo-grab-*.log >/dev/null 2>&1 && n=$((n+1)); '
                         'for f in /run/nkos-pgo-grab-*.log; do grep -q "^Testing" "$f" || n=$((n+1)); done; echo $n').strip()
        if check != '0':
            self.input_sink(False)
            raise RuntimeError(f'the host did not grab all of {devices}: no input is sent')

    def play_audio(self, secs):
        self.run(f'timeout {int(secs)} speaker-test -D plughw:NanoKVM -c 2 -r 48000 -t sine -f 440 >/dev/null 2>&1; true',
                 timeout=secs + 60)


class WindowsHost:
    """The Windows computer under this WSL: plays a tone into the NanoKVM's sound card and, with ffmpeg (NKOS_PGO_FFMPEG:
    the Windows ffmpeg.exe as a WSL path, or ffmpeg.exe on PATH), reads the NanoKVM's USB webcam over DirectShow."""
    name = 'windows'

    def __init__(self):
        self.ffmpeg = os.environ.get('NKOS_PGO_FFMPEG') or shutil.which('ffmpeg.exe')
        self.can = frozenset({'audio'} | ({'webcam'} if self.ffmpeg else set()))

    def describe(self):
        return 'this Windows computer (audio' + (', webcam' if self.ffmpeg else '') + ')'

    @staticmethod
    def _temp_file(what, suffix):
        """A new file name of this call's own in the Windows temporary directory: (WSL path, Windows path)."""
        temp = subprocess.run(['powershell.exe', '-NoProfile', '-Command', '$env:TEMP'], capture_output=True,
                              text=True, check=True).stdout.strip()
        windows = f'{temp}\\nkos-pgo-{what}-{uuid.uuid4().hex}{suffix}'
        return subprocess.run(['wslpath', windows], capture_output=True, text=True, check=True).stdout.strip(), windows

    def read_camera(self, size, fps, secs, codec='mjpeg', name='NanoKVM Camera'):
        """Opens the camera like an application does and reads it for secs: {'frames', 'bytes'} (the stream is copied
        to a file of this call's own in the Windows temporary directory, measured and removed). An ffmpeg that fails
        fails the reading, whatever frame counts it printed."""
        unix, out = self._temp_file('camera', '.bin')
        try:
            # -n: never write over a file (the name is this call's own).
            r = subprocess.run([self.ffmpeg, '-hide_banner', '-f', 'dshow', '-video_size', size, '-framerate', str(fps),
                                '-vcodec', codec, '-rtbufsize', '64M', '-i', f'video={name}', '-t', str(secs),
                                '-c', 'copy', '-f', 'mjpeg' if codec == 'mjpeg' else 'h264', '-n', out],
                               capture_output=True, text=True, timeout=secs + 60)
            frames = re.findall(r'frame=\s*(\d+)', r.stderr.replace('\r', '\n'))
            size_bytes = os.path.getsize(unix) if os.path.exists(unix) else 0
        finally:
            if os.path.exists(unix):
                os.remove(unix)
        if r.returncode != 0:
            raise RuntimeError(f'{name}: ffmpeg failed ({r.returncode}): ' + r.stderr.strip()[-300:])
        if not frames:
            raise RuntimeError(f'{name}: ffmpeg read nothing: ' + r.stderr.strip()[-300:])
        return {'frames': int(frames[-1]), 'bytes': size_bytes}

    def play_audio(self, secs):
        unix, script = self._temp_file('tone', '.ps1')
        with open(unix, 'x') as f:
            f.write(TONE_PS1)
        try:
            out = subprocess.run(['powershell.exe', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', script,
                                  '-Seconds', str(int(secs))], capture_output=True, text=True, timeout=secs + 120)
        finally:
            os.remove(unix)
        if 'played' not in out.stdout:
            raise RuntimeError('windows audio: ' + (out.stdout + out.stderr).strip()[-300:])


def make(spec):
    if not spec or spec == 'none':
        return NoHost()
    if spec == 'windows':
        return WindowsHost()
    if spec.startswith('ssh:'):
        return SshHost(spec[4:])
    if spec.startswith('sshexe:'):
        # Windows' own ssh.exe, from WSL: a virtual machine's port forwarded on the Windows side, which WSL may not
        # reach through the Windows firewall (key=: a Windows path).
        return SshHost(spec[7:], program='ssh.exe')
    raise SystemExit(f'host {spec}: ssh:USER@HOST[:PORT][,key=PATH], windows or none')
