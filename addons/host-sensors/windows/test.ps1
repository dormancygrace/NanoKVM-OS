# The setup of NanoKVM Agent on a Windows without a NanoKVM, as an
# administrator: installs both parts, looks that they start and that the
# sensors reach the user's part, and removes everything again.
#   test.ps1 SETUP.EXE [WINDOW.PNG]   (a picture of the setup's window)
param([Parameter(Mandatory)] [string] $Setup, [string] $Window)
$ErrorActionPreference = 'Stop'
$folder = Join-Path $env:ProgramFiles 'NanoKVM'
$tasks = 'NanoKVM Sensors', 'NanoKVM Agent'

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

$version = Invoke-Program $Setup '--version'
Write-Output "setup: $version"
if ($Window) { Invoke-Program $Setup 'setup', '--preview', $Window }
Invoke-Program $Setup 'install', '--no-driver'

foreach ($task in $tasks) {
    $found = Get-ScheduledTask -TaskName $task
    Write-Output "task: $task, $($found.State), as $($found.Principal.UserId)$($found.Principal.GroupId), $($found.Principal.RunLevel)"
}
if ((Get-ScheduledTask 'NanoKVM Agent').Principal.RunLevel -ne 'Limited') { throw 'The part of the user has more than the rights of the user' }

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

# Again over the installed one, while it runs: an update.
Invoke-Program $Setup 'install', '--no-driver'
$null = Get-Report

Invoke-Program $Setup 'uninstall'
foreach ($task in $tasks) {
    if (Get-ScheduledTask -TaskName $task -ErrorAction SilentlyContinue) { throw "The task $task stayed" }
}
Wait-For 'The end of the programs' { -not (Get-Process nanokvm-agent, nanokvm-sensors -ErrorAction SilentlyContinue) }
if (Test-Path (Join-Path $folder '*.exe')) { throw "A program stayed in $folder" }
Write-Output 'removed'
