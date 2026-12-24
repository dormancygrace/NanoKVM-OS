# The setup's menu in the console (ConsoleSetup.cs), driven as a user does: it
# installs, shows what is installed, and removes. For a Windows with a desktop
# and for Windows Server without Desktop Experience, in a container too.
#   test-console.ps1 SETUP.EXE [-NoDesktop]   (-NoDesktop: it has to come up by itself)
# Leaves the console it was started from: its own output is to be a pipe.
param([Parameter(Mandatory)] [string] $Setup, [switch] $NoDesktop)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue' # a progress bar needs a console

Add-Type -TypeDefinition @'
using System;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;
// The screen and the keyboard of another program's console.
public static class OtherConsole {
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool FreeConsole();
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool AttachConsole(uint process);
    [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
    static extern IntPtr CreateFileW(string name, uint access, uint share, IntPtr security, uint disposition, uint flags, IntPtr template);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr handle);
    [StructLayout(LayoutKind.Sequential)] struct Info { public short Width, Height, X, Y, Attributes, Left, Top, Right, Bottom, MaxX, MaxY; }
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool GetConsoleScreenBufferInfo(IntPtr output, out Info info);
    [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
    static extern bool ReadConsoleOutputCharacterW(IntPtr output, StringBuilder text, uint length, uint position, out uint read);
    [StructLayout(LayoutKind.Explicit)] struct Record {
        [FieldOffset(0)] public ushort Type; [FieldOffset(4)] public int Down; [FieldOffset(8)] public ushort Repeat;
        [FieldOffset(10)] public ushort Key; [FieldOffset(12)] public ushort Scan; [FieldOffset(14)] public char Character; [FieldOffset(16)] public uint State;
    }
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool WriteConsoleInputW(IntPtr input, Record[] records, uint count, out uint written);

    static IntPtr Open(string name) { return CreateFileW(name, 0xC0000000, 3, IntPtr.Zero, 3, 0, IntPtr.Zero); }
    static Exception Failed(string what) { return new IOException(what + ": error " + Marshal.GetLastWin32Error()); }

    public static bool Attach(int process) { FreeConsole(); return AttachConsole((uint)process); }
    public static string Screen() {
        IntPtr output = Open("CONOUT$");
        try {
            Info info;
            if (!GetConsoleScreenBufferInfo(output, out info)) throw Failed("screen");
            var all = new StringBuilder();
            for (int y = info.Top; y <= info.Bottom; y++) {
                var line = new StringBuilder(info.Width + 1);
                uint read;
                ReadConsoleOutputCharacterW(output, line, (uint)info.Width, (uint)(y << 16), out read);
                all.AppendLine(line.ToString(0, Math.Min((int)read, line.Length)).TrimEnd());
            }
            return all.ToString();
        } finally { CloseHandle(output); }
    }
    public static void Press(ushort key, char character) {
        IntPtr input = Open("CONIN$");
        try {
            var down = new Record { Type = 1, Down = 1, Repeat = 1, Key = key, Character = character };
            var up = down; up.Down = 0;
            uint written;
            if (!WriteConsoleInputW(input, new[] { down, up }, 2, out written)) throw Failed("key");
        } finally { CloseHandle(input); }
    }
}
'@

$keys = @{ Down = 0x28; Space = 0x20; Enter = 0x0D }
function Press([string] $Key) { [OtherConsole]::Press($keys[$Key], [char]$(if ($Key -eq 'Down') { 0 } else { $keys[$Key] })); Start-Sleep -Milliseconds 300 }
function Wait-Screen([string] $Text, [int] $Seconds = 60) {
    for ($end = (Get-Date).AddSeconds($Seconds); (Get-Date) -lt $end; Start-Sleep -Milliseconds 300) {
        $screen = [OtherConsole]::Screen()
        if ($screen.Contains($Text)) { return $screen }
    }
    throw "no '$Text' on the screen in $Seconds s:`n$screen"
}
function Start-Menu {
    $script:menu = if ($NoDesktop) { Start-Process $Setup -PassThru } else { Start-Process $Setup 'setup', '--console' -PassThru }
    $null = $menu.Handle # keeps the exit code
    for ($end = (Get-Date).AddSeconds(60); -not [OtherConsole]::Attach($menu.Id); Start-Sleep -Milliseconds 300) {
        if ($menu.HasExited -or (Get-Date) -gt $end) { throw "the menu has no console (ended: $($menu.HasExited))" }
    }
}
# Goes to the button with this name; the buttons are the last entries.
function Push-Button([string] $Name, [int] $Entries) {
    for ($i = 1; $i -lt $Entries; $i++) { Press Down }
    Write-Output ([OtherConsole]::Screen())
    Press Enter
}
function Complete-Menu([string] $Text) {
    Write-Output (Wait-Screen $Text 120)
    Press Enter
    if (-not $menu.WaitForExit(20000)) { throw 'the menu stayed' }
    if ($menu.ExitCode -ne 0) { throw "the menu ended with $($menu.ExitCode)" }
}

Start-Menu
$screen = Wait-Screen '[ Install ]'
$entries = 3
if ($screen.Contains('] PawnIO driver')) {
    # The driver is for test.ps1, and a container takes none.
    Press Down; Press Down; Press Space
    if (-not [OtherConsole]::Screen().Contains('[ ] PawnIO driver')) { throw 'Space changes nothing' }
    $entries = 2 # from there
}
Push-Button Install $entries
Complete-Menu 'Installed and running'
if (@(Get-ScheduledTask 'NanoKVM Sensors', 'NanoKVM OS Agent').Count -ne 2) { throw 'The tasks are missing' }

Start-Menu
$screen = Wait-Screen '[ Install again ]'
if (-not $screen.Contains('installed')) { throw "it does not say what is installed:`n$screen" }
Push-Button Remove $(if ($screen.Contains('] PawnIO driver')) { 5 } else { 4 })
Complete-Menu 'Removed'
if (Get-ScheduledTask 'NanoKVM*') { throw 'A task stayed' }
Write-Output 'console: ok'
