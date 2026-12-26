# The setup of NanoKVM OS Agent on a Windows without a NanoKVM, as an
# administrator: installs both parts, looks that they start and that the
# sensors reach the user's part, and removes everything again.
#   test.ps1 SETUP.EXE [PICTURES]   (a directory for pictures of the window's pages)
param([Parameter(Mandatory)] [string] $Setup, [string] $Pictures)
$ErrorActionPreference = 'Stop'
$folder = Join-Path $env:ProgramFiles 'NanoKVM'
$tasks = 'NanoKVM Sensors', 'NanoKVM OS Agent'
$registration = 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\NanoKVM.Agent'

# The programs' output and exit code. Start-Process waits for a program
# without a console too.
function Invoke-Program([string] $File, [string[]] $Arguments) {
    $out = New-TemporaryFile; $errors = New-TemporaryFile
    $process = Start-Process $File $Arguments -Wait -PassThru -NoNewWindow -RedirectStandardOutput $out -RedirectStandardError $errors
    $text = (Get-Content $out, $errors -Raw) -join "`n"
    if ($process.ExitCode -ne 0) { throw "$File $Arguments ended with $($process.ExitCode): $text" }
    $text.Trim()
}
function Wait-For([string] $What, [scriptblock] $Check, [int] $Seconds = 60) {
    for ($end = (Get-Date).AddSeconds($Seconds); (Get-Date) -lt $end; Start-Sleep 1) { if (& $Check) { return } }
    throw "$What did not happen in $Seconds s"
}
function Get-Report {
    $pipe = [IO.Pipes.NamedPipeClientStream]::new('.', 'nanokvm-sensors', [IO.Pipes.PipeDirection]::In)
    try {
        $pipe.Connect(60000)
        [IO.StreamReader]::new($pipe).ReadToEnd() | ConvertFrom-Json
    } finally { $pipe.Dispose() }
}

$pawnio = 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\PawnIO'
$hadDriver = Test-Path $pawnio
$version = Invoke-Program $Setup '--version'
Write-Output "setup: $version"
if ($Pictures) { Invoke-Program $Setup 'setup', '--pictures', $Pictures }
Invoke-Program $Setup 'winget-install'
$entry = Get-ItemProperty $registration
if ($entry.DisplayVersion -ne (Get-Item $Setup).VersionInfo.FileVersion -or
    $entry.DisplayName -ne 'NanoKVM OS Agent' -or $entry.Publisher -ne 'NanoKVM OS' -or
    $entry.QuietUninstallString -ne ('"' + $folder + '\nanokvm-sensors.exe" uninstall')) {
    throw 'The installed application does not match the WinGet package'
}

foreach ($task in $tasks) {
    $found = Get-ScheduledTask -TaskName $task
    Write-Output "task: $task, $($found.State), as $($found.Principal.UserId)$($found.Principal.GroupId), $($found.Principal.RunLevel)"
}
if ((Get-ScheduledTask 'NanoKVM OS Agent').Principal.RunLevel -ne 'Limited') { throw 'The part of the user has more than the rights of the user' }

$agent = Invoke-Program (Join-Path $folder 'nanokvm-agent.exe') '--version'
Write-Output "agent: $agent"
if (-not $agent.Contains(($version -split '\s+')[-1])) { throw 'The two parts have different versions' }

Wait-For 'The start of the sensors' { (Get-ScheduledTask 'NanoKVM Sensors').State -eq 'Running' }
$report = Get-Report
Write-Output "report: $($report.agent), $($report.sensors.Count) readings"
if (-not $report.sensors.Count) { throw 'The report has no readings' }
# Where somebody is signed in, their part runs.
if (Get-Process explorer -ErrorAction SilentlyContinue) {
    Wait-For "The start of the user's part" { Get-Process nanokvm-agent -ErrorAction SilentlyContinue }
    Write-Output "the user's part runs"
}

# Again over the installed one, while it runs: an update. The task of a build
# before the program had this name goes.
$null = Register-ScheduledTask -TaskName 'NanoKVM Agent' -Action (New-ScheduledTaskAction -Execute (Join-Path $folder 'nanokvm-agent.exe') -Argument '--run')
Invoke-Program $Setup 'winget-install'
$null = Get-Report
if (Get-ScheduledTask -TaskName 'NanoKVM Agent' -ErrorAction SilentlyContinue) { throw 'The task of the former name stayed' }

# The driver too, on a computer without it; it stays after the removal.
if (-not $hadDriver) {
    if (Test-Path $pawnio) { throw 'The unattended install added PawnIO' }
    Invoke-Program $Setup 'install', '--yes'
    Write-Output "driver: PawnIO $((Get-ItemProperty $pawnio).DisplayVersion)"
    $null = Get-Report
}

function Assert-Removed {
    if (Test-Path $registration) { throw 'The Windows application entry stayed' }
    foreach ($task in $tasks) {
        if (Get-ScheduledTask -TaskName $task -ErrorAction SilentlyContinue) { throw "The task $task stayed" }
    }
    Wait-For 'The end of the programs' { -not (Get-Process nanokvm-agent, nanokvm-sensors -ErrorAction SilentlyContinue) }
    # The installed copy goes a moment after it has removed the agent.
    Wait-For "The removal from $folder" { -not (Test-Path (Join-Path $folder '*.exe')) }
}

# As the button of the NanoKVM's page does it: by the installed copy.
Invoke-Program (Join-Path $folder 'nanokvm-sensors.exe') 'uninstall'
Assert-Removed
Write-Output 'removed by itself'

Invoke-Program $Setup 'install', '--no-driver'
if (-not (Test-Path $registration)) { throw 'The ordinary installer did not register the agent' }
Invoke-Program $Setup 'install', '--no-driver', '--no-user'
Invoke-Program $Setup 'winget-install'
if (Test-Path (Join-Path $folder 'nanokvm-agent.exe')) { throw 'WinGet enabled the user agent on a sensors-only computer' }
if (-not (Get-Report).sensors.Count) { throw 'The sensors-only upgrade returned no readings' }
Invoke-Program $Setup 'uninstall'
Assert-Removed
Write-Output 'removed'
