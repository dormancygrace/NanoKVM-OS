# SPDX-License-Identifier: GPL-3.0-only
"""The computer the NanoKVM is attached to by USB, for scenarios that need one (pgo/README.md).

The server's virtual media, HID and USB audio code runs only when a host reads the drive, reads the keyboard and
pointer and plays into the sound card. Two kinds:

  ssh:USER@HOST[:PORT][,key=PATH]
                         a Linux computer (a virtual machine with the NanoKVM passed through will do, except for
                         audio: VirtualBox does not pass an isochronous stream). Needs blockdev, sha256sum,
                         openvt and, for audio, speaker-test (alsa-utils). sshexe: instead of ssh: reaches it
                         through Windows' ssh.exe from WSL (key=: a Windows path).
  windows                the Windows computer this recorder runs on (WSL): audio only, a tone played into the
                         NanoKVM's sound card by name; the default output is not changed.

Input goes to the host: the ssh host's console is switched to a terminal that discards what is typed.
"""

import shlex
import subprocess
import time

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
[Tone]::Play('AC Interface', $Seconds)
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
        """Switches the host's console to a terminal that discards what is typed (on), or back to the one that was in
        front (off). Input must not start unless the discarding terminal is in front: what is typed would reach the
        console that was."""
        if on:
            self.vt = self.run('fgconsole').strip()
            # The terminal keeps a moving picture (random text twice a second) while it swallows what is typed.
            self.run("set -e; rm -f /run/nkos-pgo-sink.pid; openvt -s -c 9 -- sh -c 'echo $$ > /run/nkos-pgo-sink.pid; "
                     "stty -echo; (while :; do head -c 1500 /dev/urandom | base64 -w 120; sleep 0.5; done) & "
                     "echo $! >> /run/nkos-pgo-sink.pid; exec cat > /dev/null'")
            for _ in range(20):
                ready = self.run('[ "$(fgconsole)" = 9 ] && [ -f /run/nkos-pgo-sink.pid ] && '
                                 'p=$(head -n 1 /run/nkos-pgo-sink.pid) && grep -q "^cat" /proc/$p/cmdline 2>/dev/null '
                                 '&& echo ready; true').strip()
                if ready:
                    return
                time.sleep(0.5)
            self.input_sink(False)
            raise RuntimeError('the host did not bring up its discarding terminal (VT 9): no input is sent')
        self.run(f'chvt {shlex.quote(self.vt or "1")}; [ -f /run/nkos-pgo-sink.pid ] && kill $(cat /run/nkos-pgo-sink.pid); '
                 'rm -f /run/nkos-pgo-sink.pid; true')

    def play_audio(self, secs):
        self.run(f'timeout {int(secs)} speaker-test -D plughw:NanoKVM -c 2 -r 48000 -t sine -f 440 >/dev/null 2>&1; true',
                 timeout=secs + 60)


class WindowsHost:
    """The Windows computer under this WSL: plays a tone into the NanoKVM's sound card."""
    name = 'windows'
    can = frozenset({'audio'})

    def describe(self):
        return 'this Windows computer (audio)'

    def play_audio(self, secs):
        script = subprocess.run(['powershell.exe', '-NoProfile', '-Command', '$env:TEMP'], capture_output=True,
                                text=True, check=True).stdout.strip() + '\\nkos-pgo-tone.ps1'
        unix = subprocess.run(['wslpath', script], capture_output=True, text=True, check=True).stdout.strip()
        with open(unix, 'w') as f:
            f.write(TONE_PS1)
        try:
            out = subprocess.run(['powershell.exe', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', script,
                                  '-Seconds', str(int(secs))], capture_output=True, text=True, timeout=secs + 120)
        finally:
            subprocess.run(['rm', '-f', unix])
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
