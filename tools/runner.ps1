<#
 Restricted job runner (DECISIONS.md D19). Start it by hand on the Windows PC for a debug session, stop it with Ctrl+C or by creating jobs\STOP.
   powershell -ExecutionPolicy Bypass -File tools\runner.ps1            (loop; -PollSeconds N sets the poll interval)
   powershell -ExecutionPolicy Bypass -File tools\runner.ps1 -Once      (run what is queued, then exit)
 A job is a file jobs\<name>.json:  {"script": "phase2_something.ps1", "timeout_s": 600}
 Rules:
  - root is the folder above tools\ (no fixed path); the runner refuses to start unless it sits in the tools\ folder of a project that has
    DECISIONS.md and tools\phase2_syntax_check.ps1, and never when that path contains sly2_pc
  - "script" must be a bare file name matching phase2_<letters|digits|_>.ps1 that exists directly in tools\ (no separators, no
    traversal, no symlink). Anything else moves the job to jobs\rejected\ and runs nothing
  - timeout_s is clamped to 60..1800 (default 600); on timeout the whole process tree is killed
  - before and after every job, game_host.exe processes that run from ...\decrypted\PCSA00068\ are stopped (other game_host.exe are left alone)
  - stdout/stderr go to logs\job_<name>_<stamp>.out.log / .err.log, the result to logs\job_<name>_<stamp>.status.json, the runner's own
    log is logs\runner.log; a finished job file moves to jobs\done\
 The runner runs whatever the whitelisted phase2_*.ps1 file contains, so read a probe script before you start the runner.
#>
param([int]$PollSeconds = 5, [switch]$Once)
$ErrorActionPreference = 'Continue'
$Root = Split-Path -Parent $PSScriptRoot
# Root guard (it compared the runner's folder with one fixed path, which only held on one PC): same refusal, now by what the folder is.
if (((Split-Path -Leaf $PSScriptRoot) -ne 'tools') -or -not (Test-Path -LiteralPath (Join-Path $Root 'DECISIONS.md')) -or -not (Test-Path -LiteralPath (Join-Path $PSScriptRoot 'phase2_syntax_check.ps1')) -or ($Root -match 'sly2_pc')) { Write-Error "runner must live in the tools folder of the sly4_pc project (it is in $PSScriptRoot)"; exit 2 }
$Tools = Join-Path $Root 'tools'
$Jobs = Join-Path $Root 'jobs'
$Logs = Join-Path $Root 'logs'
$Done = Join-Path $Jobs 'done'
$Rejected = Join-Path $Jobs 'rejected'
$MinTimeout = 60; $MaxTimeout = 1800; $DefTimeout = 600
$Utf8 = New-Object System.Text.UTF8Encoding($false)
New-Item -ItemType Directory -Force $Jobs, $Done, $Rejected, $Logs | Out-Null

function Log([string]$m) {
  $l = '{0} {1}' -f (Get-Date -Format s), $m
  Write-Host $l
  Add-Content -Path (Join-Path $Logs 'runner.log') -Value $l
}

function Resolve-Script($spec) {
  $name = [string]$spec.script
  if ($name -notmatch '^phase2_[A-Za-z0-9_]+\.ps1\z') { throw "script name not allowed: '$name'" }
  $full = [IO.Path]::GetFullPath((Join-Path $Tools $name))
  if (-not ((Split-Path -Parent $full) -eq $Tools)) { throw "path leaves tools: $full" }
  $item = Get-Item -LiteralPath $full -ErrorAction SilentlyContinue
  if (-not $item -or $item.PSIsContainer) { throw "script not found: $full" }
  if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "script is a link: $full" }
  return $full
}

function Stop-Game {
  Get-Process -Name game_host -ErrorAction SilentlyContinue | Where-Object { $_.Path -and ($_.Path -like '*\decrypted\PCSA00068\*') } | ForEach-Object {
    Log "stopping game_host pid $($_.Id) ($($_.Path))"
    Stop-Process -Id $_.Id -Force -ErrorAction SilentlyContinue
  }
}

function Invoke-Job($file) {
  $id = [IO.Path]::GetFileNameWithoutExtension($file.Name)
  $stamp = Get-Date -Format 'yyyyMMdd_HHmmss'
  $base = Join-Path $Logs "job_${id}_$stamp"
  $status = [ordered]@{ job = $id; started = (Get-Date -Format s) }
  $script = $null
  try {
    $spec = Get-Content -LiteralPath $file.FullName -Raw | ConvertFrom-Json
    $script = Resolve-Script $spec
    $timeout = $DefTimeout
    if ($spec.timeout_s) { $timeout = [int]$spec.timeout_s }
    $timeout = [Math]::Min($MaxTimeout, [Math]::Max($MinTimeout, $timeout))
  } catch {
    Log "REJECTED $id : $($_.Exception.Message)"
    $status.result = 'rejected'; $status.reason = $_.Exception.Message
    [IO.File]::WriteAllText("$base.status.json", ($status | ConvertTo-Json), $Utf8)
    Move-Item -LiteralPath $file.FullName -Destination (Join-Path $Rejected "$id.$stamp.json") -Force
    return
  }
  Stop-Game
  Log "RUN $id -> $script (timeout ${timeout}s)"
  $ps = Join-Path $env:SystemRoot 'System32\WindowsPowerShell\v1.0\powershell.exe'
  $t0 = Get-Date
  $p = Start-Process -FilePath $ps -ArgumentList @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', ('"{0}"' -f $script)) `
    -WorkingDirectory $Root -RedirectStandardOutput "$base.out.log" -RedirectStandardError "$base.err.log" -WindowStyle Hidden -PassThru
  $null = $p.Handle   # keeps the handle so ExitCode survives
  $exited = $p.WaitForExit($timeout * 1000)
  if (-not $exited) {
    Log "TIMEOUT $id after ${timeout}s: killing process tree $($p.Id)"
    & taskkill.exe /PID $p.Id /T /F | Out-Null
    $null = $p.WaitForExit(10000)
  }
  Stop-Game
  $status.script = $script; $status.timeout_s = $timeout
  $status.timed_out = (-not $exited)
  $status.exit_code = $p.ExitCode
  $status.seconds = [int]((Get-Date) - $t0).TotalSeconds
  $status.ended = (Get-Date -Format s)
  $status.result = if (-not $exited) { 'timeout' } elseif ($p.ExitCode -eq 0) { 'ok' } else { 'failed' }
  [IO.File]::WriteAllText("$base.status.json", ($status | ConvertTo-Json), $Utf8)
  Move-Item -LiteralPath $file.FullName -Destination (Join-Path $Done "$id.$stamp.json") -Force
  Log "END $id result=$($status.result) exit=$($status.exit_code) $($status.seconds)s -> $base.*"
}

$mutex = New-Object System.Threading.Mutex($false, 'Local\sly4_pc_job_runner')
if (-not $mutex.WaitOne(0)) { Write-Error 'another runner is already running'; exit 3 }
Remove-Item -LiteralPath (Join-Path $Jobs 'STOP') -Force -ErrorAction SilentlyContinue
Log "runner start, root $Root, poll ${PollSeconds}s, once=$($Once.IsPresent)"
try {
  while ($true) {
    if (Test-Path -LiteralPath (Join-Path $Jobs 'STOP')) { Log 'jobs\STOP found, leaving'; break }
    $next = Get-ChildItem -LiteralPath $Jobs -Filter '*.json' -File | Sort-Object Name | Select-Object -First 1
    if ($next) { Invoke-Job $next; continue }
    if ($Once) { break }
    Start-Sleep -Seconds $PollSeconds
  }
} finally {
  $mutex.ReleaseMutex()
  Log 'runner stopped'
}
