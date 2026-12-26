# Runs after Pages deployment, without the token that can open pull requests.
param([Parameter(Mandatory)] [string] $Root)
$ErrorActionPreference = 'Stop'
$repo = 'microsoft/winget-pkgs'
$package = 'manifests/n/NanoKVM/Agent'
$headers = @{ Authorization = "Bearer $env:GH_TOKEN" }

# A new Pages deployment can include several add-on releases. Ignore older
# versions once a newer entry has reached the catalog.
$catalog = Invoke-RestMethod "https://api.github.com/repos/$repo/contents/$package" -Headers $headers `
    -SkipHttpErrorCheck -StatusCodeVariable status
if ($status -eq 404) {
    $latest = $null
} elseif ($status -eq 200) {
    $latest = $catalog | Where-Object type -eq dir | ForEach-Object { [version]$_.name } |
        Sort-Object -Descending | Select-Object -First 1
} else {
    throw "Cannot read the WinGet catalog (HTTP $status)"
}

$pending = foreach ($dir in (Get-ChildItem "$Root/$package" -Directory | Sort-Object { [version]$_.Name })) {
    $v = $dir.Name
    if ($v -notmatch '^[0-9]+(\.[0-9]+){3}$') { throw "Invalid agent version $v" }
    if ($latest -and [version]$v -le $latest) { continue }

    # Include closed PRs so a rejected submission is never reopened by a
    # routine Pages rebuild. Fail closed on incomplete search results.
    $query = [uri]::EscapeDataString("repo:$repo is:pr in:title `"NanoKVM.Agent`" `"$v`"")
    $prs = Invoke-RestMethod "https://api.github.com/search/issues?q=$query&per_page=100" -Headers $headers
    if ($prs.incomplete_results -or $prs.total_count -ne $prs.items.Count) { throw 'Incomplete WinGet PR search' }
    if ($prs.items.title -match "(?i)\bNanoKVM\.Agent\b.*(?<![\d.])$([regex]::Escape($v))(?![\d.])") {
        Write-Host "Already submitted NanoKVM.Agent $v"
        continue
    }

    $url = "https://dormancygrace.github.io/NanoKVM-OS/agent/windows/$v/NanoKVM-OS-Agent-Setup-Windows.exe"
    $manifest = Get-Content "$($dir.FullName)/NanoKVM.Agent.installer.yaml" -Raw
    if ($manifest -notmatch '(?m)^  InstallerSha256: ([0-9A-F]{64})\r?$') { throw "Missing digest for $v" }
    $digest = $Matches[1]
    if ($manifest -notmatch "(?m)^  InstallerUrl: $([regex]::Escape($url))\r?$") { throw "Unexpected URL for $v" }
    $exe = "$env:RUNNER_TEMP/NanoKVM.Agent-$v.exe"
    Invoke-WebRequest $url -OutFile $exe -MaximumRetryCount 5 -RetryIntervalSec 10
    if ((Get-FileHash $exe -Algorithm SHA256).Hash -ne $digest) { throw "Pages checksum mismatch for $v" }
    $v
}
if (-not $pending) { return }

$tool = "$env:RUNNER_TEMP/wingetcreate.exe"
Invoke-WebRequest 'https://github.com/microsoft/winget-create/releases/download/v1.28.1.0/wingetcreate.exe' -OutFile $tool
if ((Get-FileHash $tool -Algorithm SHA256).Hash -ne '63D980BA79E97042395BD6EB5992C2DB9E01E9E7A8A22958A95C288F27310413') {
    throw 'Unexpected WinGetCreate binary'
}
"versions=$($pending -join ',')" >> $env:GITHUB_OUTPUT
