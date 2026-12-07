[CmdletBinding()]
param(
    [string]$ExePath,
    [string]$OutputDirectory = 'artifacts/network-windows',
    [ValidateRange(10, 1000)][int]$SampleIntervalMilliseconds = 50,
    [ValidateRange(1000, 20000)][int]$WatchMilliseconds = 4000
)

# S-02: every security fixture and the hyperlinks fixture through the real
# LeanDoc on WebView2, with the TCP connections and UDP endpoints of the whole
# process tree sampled every 50 ms from launch until the window is closed (in
# the style of LeanRows' Observe-LeanRowsNetwork.ps1). Pass: LeanDoc's own
# process has no TCP connection and no UDP endpoint at any sample. Endpoints
# of the WebView2 runtime processes are recorded and attributed by process
# name; a remote address other than loopback fails the run too. Polling can
# miss a connection shorter than one interval; the largest gap between
# sample starts is recorded. Writes network-windows.json and .md.
#
# Every launch keeps its update values in a test store under
# HKCU\Software\LeanDoc-tests (--update-check-store), so the run never reads
# or writes the user's own UpdateCheck, UpdateCheckLast or UpdateDismissed,
# and checks at the end that they are exactly as before. The fixtures run
# with an empty store, so the check is off, its default. Then the check is
# turned on in a second store, against a fake server on 127.0.0.1 (never
# GitHub), with the clock injected by --update-check-now: a first launch
# makes exactly one request, a launch an hour later none, and a launch a day
# later one more (docs/update-check.md). winhttp.dll, delay-loaded for the
# check, must be loaded only in the launches that made one.

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
if ($env:OS -ne 'Windows_NT') { throw 'S-02 runs on Windows.' }
$testsRoot = Split-Path -Parent $PSScriptRoot
$repoRoot = Split-Path -Parent $testsRoot
Import-Module (Join-Path $testsRoot 'TestSupport.psm1') -Force

if ([string]::IsNullOrWhiteSpace($ExePath)) { $ExePath = Join-Path $repoRoot 'dist\LeanDoc.exe' }
$ExePath = [System.IO.Path]::GetFullPath($ExePath)
$out = [System.IO.Path]::GetFullPath((Join-Path $repoRoot $OutputDirectory))
New-Item -ItemType Directory -Path $out -Force | Out-Null
# A LeanDoc of the same path left running by an earlier step would take every
# launch as a later one (single instance). Close it first.
foreach ($left in @(Get-LeanDocProcessesByPath -ExePath $ExePath)) {
    Write-Warning ('Stopping LeanDoc process {0} left by an earlier step.' -f $left.Id)
    Stop-LeanDocTestProcessTree -RootProcess $left
}
$fixtures = @(Get-ChildItem -LiteralPath (Join-Path $testsRoot 'fixtures\security') -File |
    Where-Object { $_.Extension -in '.docx', '.odt' } | Sort-Object Name)

# The user's own update values, which this run must leave exactly as they
# are: kind and value of each, or (none).
function Get-UserUpdateValues {
    $values = [ordered]@{}
    $key = Get-Item -LiteralPath 'HKCU:\Software\LeanDoc' -ErrorAction SilentlyContinue
    foreach ($name in 'UpdateCheck', 'UpdateCheckLast', 'UpdateDismissed') {
        if ($null -ne $key -and @($key.GetValueNames()) -contains $name) {
            $values[$name] = '{0}:{1}' -f $key.GetValueKind($name), $key.GetValue($name)
        } else {
            $values[$name] = '(none)'
        }
    }
    return $values
}
$userUpdateBefore = Get-UserUpdateValues
$testStoreRoot = 'HKCU:\Software\LeanDoc-tests'
# Never created, so it reads as the check off.
$offStore = 's02-off-{0}' -f $PID
$onStore = 's02-on-{0}' -f $PID
$onStoreKey = Join-Path $testStoreRoot $onStore

function Test-Loopback([string]$Address) {
    return $Address -in @('127.0.0.1', '::1', '0.0.0.0', '::') -or $Address.StartsWith('127.')
}

# WinHTTP serves only the update check and is delay-loaded, so LeanDoc.exe
# should have winhttp.dll loaded only in a launch that made a check.
function Test-WinHttpLoaded([System.Diagnostics.Process]$Process) {
    try {
        $live = Get-Process -Id $Process.Id -ErrorAction Stop
        return @($live.Modules | Where-Object { $_.ModuleName -ieq 'winhttp.dll' }).Count -gt 0
    } catch {
        return $false
    }
}

# A fake GitHub on 127.0.0.1 that records every request and answers with a
# newer release. The fixtures run with its address and the check off, and
# must not reach it; then the check is turned on against it.
# The server polls for a connection, so it stops as soon as the stop file
# appears instead of blocking Stop-Job in AcceptTcpClient.
$serverScript = {
    param([string]$LogPath, [string]$PortPath, [string]$StopPath)
    $listener = [System.Net.Sockets.TcpListener]::new([System.Net.IPAddress]::Loopback, 0)
    $listener.Start()
    Set-Content -LiteralPath $PortPath -Value ([string]$listener.LocalEndpoint.Port) -Encoding ascii
    $body = [Text.Encoding]::UTF8.GetBytes('{"tag_name":"v99.0.0","draft":false,"prerelease":false,"html_url":"https://evil.invalid/"}')
    while (-not (Test-Path -LiteralPath $StopPath)) {
        if (-not $listener.Pending()) {
            Start-Sleep -Milliseconds 20
            continue
        }
        $client = $listener.AcceptTcpClient()
        try {
            $stream = $client.GetStream()
            $reader = [System.IO.StreamReader]::new($stream, [Text.Encoding]::ASCII)
            $lines = @()
            while ($true) {
                $line = $reader.ReadLine()
                if ($null -eq $line -or $line -eq '') { break }
                $lines += $line
            }
            Add-Content -LiteralPath $LogPath -Value (($lines -join ' | ') + "`n") -Encoding utf8
            $header = "HTTP/1.1 200 OK`r`nContent-Type: application/json`r`nSet-Cookie: tracker=1`r`nContent-Length: $($body.Length)`r`nConnection: close`r`n`r`n"
            $headerBytes = [Text.Encoding]::ASCII.GetBytes($header)
            $stream.Write($headerBytes, 0, $headerBytes.Length)
            $stream.Write($body, 0, $body.Length)
            $stream.Flush()
        } finally {
            $client.Close()
        }
    }
    $listener.Stop()
}
$requestLog = Join-Path $out 'update-requests.log'
$portFile = Join-Path $out 'update-port.txt'
$stopFile = Join-Path $out 'update-stop.txt'
Remove-Item -LiteralPath $requestLog, $portFile, $stopFile -Force -ErrorAction SilentlyContinue
$start = 1764547200
$server = Start-Job -ScriptBlock $serverScript -ArgumentList $requestLog, $portFile, $stopFile
$updateRows = @()
$problems = @()
try {
    $portDeadline = [DateTime]::UtcNow.AddSeconds(30)
    while (-not (Test-Path -LiteralPath $portFile) -and [DateTime]::UtcNow -lt $portDeadline) { Start-Sleep -Milliseconds 100 }
    if (-not (Test-Path -LiteralPath $portFile)) { throw 'The fake update server did not start.' }
    $port = [int](Get-Content -LiteralPath $portFile -Raw).Trim()

    # The fixtures, with the check off: an empty test store, and the fake
    # server given as the address, so a check made in error would reach it.
    $rows = @()
    foreach ($fixture in $fixtures) {
        [void](Wait-WebView2Idle -TimeoutSeconds 30)
        $process = Start-LeanDocProcess -ExePath $ExePath -DocumentPaths @($fixture.FullName) -Arguments @("--update-check-store=$offStore", "--update-check-url=http://127.0.0.1:$port/latest")
        $seen = @{}
        $samples = 0
        $largestGap = 0
        $lastStart = $null
        $processNames = @{}
        try {
            $deadline = [DateTime]::UtcNow.AddMilliseconds($WatchMilliseconds)
            while ([DateTime]::UtcNow -lt $deadline) {
                $now = [DateTime]::UtcNow
                if ($null -ne $lastStart) {
                    $largestGap = [Math]::Max($largestGap, [int]($now - $lastStart).TotalMilliseconds)
                }
                $lastStart = $now
                $ids = @(Get-LeanDocProcessTreeIds -RootProcessId $process.Id)
                foreach ($id in $ids) {
                    if (-not $processNames.ContainsKey($id)) {
                        $live = Get-Process -Id $id -ErrorAction SilentlyContinue
                        if ($null -ne $live) { $processNames[$id] = $live.ProcessName }
                    }
                }
                $tcp = @(Get-NetTCPConnection -ErrorAction SilentlyContinue | Where-Object { $ids -contains [int]$_.OwningProcess })
                $udp = @(Get-NetUDPEndpoint -ErrorAction SilentlyContinue | Where-Object { $ids -contains [int]$_.OwningProcess })
                foreach ($entry in $tcp) {
                    $key = 'TCP {0} {1}:{2} -> {3}:{4} {5}' -f $entry.OwningProcess, $entry.LocalAddress, $entry.LocalPort,
                        $entry.RemoteAddress, $entry.RemotePort, $entry.State
                    $seen[$key] = [pscustomobject]@{ Protocol = 'TCP'; ProcessId = [int]$entry.OwningProcess
                        Remote = [string]$entry.RemoteAddress; Detail = $key }
                }
                foreach ($entry in $udp) {
                    $key = 'UDP {0} {1}:{2}' -f $entry.OwningProcess, $entry.LocalAddress, $entry.LocalPort
                    $seen[$key] = [pscustomobject]@{ Protocol = 'UDP'; ProcessId = [int]$entry.OwningProcess
                        Remote = ''; Detail = $key }
                }
                $samples += 1
                Start-Sleep -Milliseconds $SampleIntervalMilliseconds
            }
            if (Test-WinHttpLoaded $process) {
                $problems += ('{0}: winhttp.dll is loaded with the update check off' -f $fixture.Name)
            }
        } finally {
            Stop-LeanDocTestProcessTree -RootProcess $process
        }
        $own = @($seen.Values | Where-Object { $_.ProcessId -eq $process.Id })
        $remote = @($seen.Values | Where-Object { $_.Protocol -eq 'TCP' -and -not (Test-Loopback $_.Remote) })
        $attributed = @($seen.Values | ForEach-Object {
            $name = if ($processNames.ContainsKey($_.ProcessId)) { $processNames[$_.ProcessId] } else { 'exited' }
            '{0} ({1})' -f $_.Detail, $name
        })
        if ($own.Count -gt 0) { $problems += ('{0}: LeanDoc.exe itself had {1}' -f $fixture.Name, (($own | ForEach-Object Detail) -join '; ')) }
        if ($remote.Count -gt 0) { $problems += ('{0}: a remote connection {1}' -f $fixture.Name, (($remote | ForEach-Object Detail) -join '; ')) }
        $rows += [pscustomobject]@{
            fixture = $fixture.Name
            samples = $samples
            largestGapMs = $largestGap
            processes = $processNames.Count
            endpoints = $attributed
        }
        Write-Host ('{0}: {1} samples, largest gap {2} ms, {3} processes, {4} endpoints' -f $fixture.Name, $samples,
            $largestGap, $processNames.Count, $attributed.Count)
    }
    $offRequests = @(if (Test-Path -LiteralPath $requestLog) { Get-Content -LiteralPath $requestLog | Where-Object { $_.Trim() } })
    if ($offRequests.Count -gt 0) {
        $problems += ('update check off: the fake server received {0} request(s)' -f $offRequests.Count)
    }

    New-Item -Path $onStoreKey -Force | Out-Null
    Set-ItemProperty -LiteralPath $onStoreKey -Name 'UpdateCheck' -Type DWord -Value 1
    $smoke = Join-Path $testsRoot 'hosts\fixtures\smoke.docx'
    $launches = @(
        @{ name = 'first launch'; now = $start; expected = 1; winhttp = $true },
        @{ name = 'an hour later'; now = $start + 3600; expected = 1; winhttp = $false },
        @{ name = 'a day later'; now = $start + 86400; expected = 2; winhttp = $true }
    )
    foreach ($launch in $launches) {
        [void](Wait-WebView2Idle -TimeoutSeconds 30)
        $info = [System.Diagnostics.ProcessStartInfo]::new()
        $info.FileName = $ExePath
        # The check starts after the first page is shown; --exit-after-render
        # quits 3 s after it, which leaves the local request ample time.
        $info.Arguments = ('--exit-after-render=3000 --update-check-store={3} --update-check-url=http://127.0.0.1:{0}/latest --update-check-now={1} -- "{2}"' -f $port, $launch.now, $smoke, $onStore)
        $info.UseShellExecute = $false
        $info.WorkingDirectory = Split-Path -Parent $ExePath
        $process = [System.Diagnostics.Process]::Start($info)
        $remoteSeen = @()
        $winHttp = $false
        try {
            $deadline = [DateTime]::UtcNow.AddSeconds(30)
            while (-not $process.HasExited -and [DateTime]::UtcNow -lt $deadline) {
                if (-not $winHttp) { $winHttp = Test-WinHttpLoaded $process }
                $own = @(Get-NetTCPConnection -ErrorAction SilentlyContinue | Where-Object { [int]$_.OwningProcess -eq $process.Id })
                $remoteSeen += @($own | Where-Object { -not (Test-Loopback ([string]$_.RemoteAddress)) } | ForEach-Object {
                    '{0}:{1}' -f $_.RemoteAddress, $_.RemotePort })
                Start-Sleep -Milliseconds $SampleIntervalMilliseconds
            }
            if (-not $process.HasExited) {
                $problems += ('update check, {0}: LeanDoc did not exit within 30 s of launch' -f $launch.name)
            }
        } finally {
            Stop-LeanDocTestProcessTree -RootProcess $process
        }
        $requests = @(if (Test-Path -LiteralPath $requestLog) { Get-Content -LiteralPath $requestLog | Where-Object { $_.Trim() } })
        $updateRows += [pscustomobject]@{ launch = $launch.name; requests = $requests.Count; expected = $launch.expected; winhttp = $winHttp }
        Write-Host ('update check, {0}: {1} request(s) so far, {2} expected; winhttp.dll loaded: {3}' -f $launch.name, $requests.Count, $launch.expected, $winHttp)
        if ($winHttp -ne $launch.winhttp) {
            $problems += ('update check, {0}: winhttp.dll loaded is {1}, {2} expected' -f $launch.name, $winHttp, $launch.winhttp)
        }
        if ($requests.Count -ne $launch.expected) {
            $problems += ('update check, {0}: {1} request(s) to the fake server, {2} expected' -f $launch.name, $requests.Count, $launch.expected)
        }
        if ($remoteSeen.Count -gt 0) {
            $problems += ('update check, {0}: LeanDoc.exe reached {1}' -f $launch.name, (($remoteSeen | Sort-Object -Unique) -join ', '))
        }
    }
    $logged = @(if (Test-Path -LiteralPath $requestLog) { Get-Content -LiteralPath $requestLog | Where-Object { $_.Trim() } })
    # The whole header set: the fixed User-Agent and Accept, and only the
    # transport headers WinHTTP adds.
    $allowedHeaders = @('host', 'user-agent', 'accept', 'connection')
    foreach ($request in $logged) {
        $parts = @($request -split ' \| ')
        $headers = [ordered]@{}
        foreach ($part in @($parts | Select-Object -Skip 1)) {
            $colon = $part.IndexOf(':')
            if ($colon -gt 0) { $headers[$part.Substring(0, $colon).Trim().ToLowerInvariant()] = $part.Substring($colon + 1).Trim() }
        }
        $extra = @($headers.Keys | Where-Object { $allowedHeaders -notcontains $_ })
        if ($parts[0] -notmatch '^GET /latest HTTP/1\.1$' -or $headers['user-agent'] -ne 'LeanDoc-update-check' -or
            $headers['accept'] -ne 'application/vnd.github+json' -or $extra.Count -gt 0) {
            $problems += ('update check: unexpected request {0}' -f $request)
        }
    }
} finally {
    Set-Content -LiteralPath $stopFile -Value 'stop' -Encoding ascii
    [void](Wait-Job -Job $server -Timeout 10)
    Stop-Job -Job $server -ErrorAction SilentlyContinue
    Remove-Job -Job $server -Force -ErrorAction SilentlyContinue
    $storeValues = Get-ItemProperty -LiteralPath $onStoreKey -ErrorAction SilentlyContinue
    $storedLast = if ($null -ne $storeValues) { $storeValues.PSObject.Properties['UpdateCheckLast'] } else { $null }
    if ($null -eq $storedLast -or [int64]$storedLast.Value -ne ($start + 86400)) {
        $problems += 'update check: the last check time was not saved in the test store'
    }
    Remove-Item -LiteralPath $onStoreKey -Recurse -Force -ErrorAction SilentlyContinue
    if ((Test-Path -LiteralPath $testStoreRoot) -and
        @(Get-ChildItem -LiteralPath $testStoreRoot).Count -eq 0 -and
        @((Get-Item -LiteralPath $testStoreRoot).GetValueNames()).Count -eq 0) {
        Remove-Item -LiteralPath $testStoreRoot -Force
    }
}

$userUpdateAfter = Get-UserUpdateValues
foreach ($name in $userUpdateBefore.Keys) {
    if ($userUpdateBefore[$name] -ne $userUpdateAfter[$name]) {
        $problems += ('the user''s own {0} changed from {1} to {2}' -f $name, $userUpdateBefore[$name], $userUpdateAfter[$name])
    }
}

$result = [pscustomobject]@{
    measure = 'S-02'
    executable = $ExePath
    sampleIntervalMs = $SampleIntervalMilliseconds
    watchMs = $WatchMilliseconds
    pass = $problems.Count -eq 0
    problems = $problems
    rows = $rows
    updateCheck = $updateRows
}
$result | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $out 'network-windows.json') -Encoding utf8
$lines = @('| Fixture | Samples | Largest gap (ms) | Processes | Endpoints (process) |', '| --- | ---: | ---: | ---: | --- |')
foreach ($row in $rows) {
    $endpoints = if ($row.endpoints.Count) { ($row.endpoints -join '; ') } else { 'none' }
    $lines += ('| {0} | {1} | {2} | {3} | {4} |' -f $row.fixture, $row.samples, $row.largestGapMs, $row.processes, $endpoints)
}
$lines += ''
$lines += '| Update check (fake server, clock injected) | Requests so far | Expected | winhttp.dll loaded |'
$lines += '| --- | ---: | ---: | --- |'
foreach ($row in $updateRows) { $lines += ('| {0} | {1} | {2} | {3} |' -f $row.launch, $row.requests, $row.expected, $row.winhttp) }
$lines += ''
$lines += 'Requests the fake server received:'
foreach ($request in @(if (Test-Path -LiteralPath $requestLog) { Get-Content -LiteralPath $requestLog | Where-Object { $_.Trim() } })) {
    $lines += ('- `{0}`' -f $request.Trim())
}
$lines += ''
$lines += $(if ($problems.Count) { 'Problems: ' + ($problems -join ' / ') } else { 'S-02 passed: with the update check off LeanDoc.exe had no TCP connection or UDP endpoint, and no process reached a remote address; turned on, it made one request a day to the fake server and none elsewhere.' })
Set-Content -LiteralPath (Join-Path $out 'network-windows.md') -Value ($lines -join "`n") -Encoding utf8
if ($env:GITHUB_STEP_SUMMARY) { Add-Content -LiteralPath $env:GITHUB_STEP_SUMMARY -Value ($lines -join "`n") }
if ($problems.Count) { throw ('S-02 failed: ' + ($problems -join ' / ')) }
Write-Output 'S-02 passed.'
