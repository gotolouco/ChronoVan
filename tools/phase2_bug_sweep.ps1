# Phase 2 job (D43): fprog group bisect on the slot 8 save. Reads tools\<InputFile> (default bug_sweep.txt): one variant per line as tag|hex,hex,... (fragment program addresses to drop, or, if it contains '=', extra game environment such as RECOMP_GPU_NO_BC=1; empty = control). Each variant loads out\saves\bug_slot8 on out\<Build> (default PCSA00068_diag), runs 2000 frames and keeps the last shot as out\shots\<Prefix>_<tag>\shot_02000.ppm. Run by tools\runner.ps1 (D19) with the defaults.
# The old phase2_shadow_check.ps1 is: -InputFile shadow_check.txt -Build PCSA00068_shadow -Prefix shadowchk
param([string]$InputFile = 'bug_sweep.txt', [string]$Build = 'PCSA00068_diag', [string]$Prefix = 'bugsw')
$ErrorActionPreference = 'Continue'
$Root = Split-Path -Parent $PSScriptRoot
if ($InputFile -notmatch '^[A-Za-z0-9_.\-]+\.txt$' -or $Build -notmatch '^[A-Za-z0-9_]+$' -or $Prefix -notmatch '^[A-Za-z0-9_]+$') { Write-Error 'bad -InputFile (a .txt name in tools\), -Build or -Prefix'; exit 2 }
$Nativ = Join-Path $Root 'tools\nativ'
$Lib  = Join-Path $env:LOCALAPPDATA 'ProjectNativ\Nativ\library'
$Py = @((Join-Path $Nativ '.venv\Scripts\python.exe'), (Join-Path $Root '.venv\Scripts\python.exe')) | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $Py) { Write-Error 'no .venv python found under tools\nativ or the project root'; exit 2 }
$Dst = Join-Path $Lib 'decrypted\PCSA00068\recomp'
$Src = Join-Path $Root "out\$Build"   # the build with libsmart in MODULES (logs/20_libsmart_build.md)
if (-not (Test-Path $Src)) { Write-Error "missing $Src"; exit 2 }
New-Item -ItemType Directory -Force $Dst | Out-Null
Get-ChildItem $Src -File | ForEach-Object { Copy-Item $_.FullName (Join-Path $Dst $_.Name) -Force }
$Pack = Join-Path $Lib 'packs\PCSA00068\pack.toml'
$Utf8 = New-Object System.Text.UTF8Encoding($false)
if (Test-Path "$Pack.bak") { Copy-Item "$Pack.bak" $Pack -Force } elseif (Test-Path $Pack) { Copy-Item $Pack "$Pack.bak" }
$txt = [IO.File]::ReadAllText($Pack, $Utf8)
if ($txt -notmatch '(?m)^MODULES\s*=.*libsmart') {
  $lines = $txt -split "`r?`n" | Where-Object { $_ -notmatch '^GENERATED' }
  $txt = ($lines -join "`n") -replace '(?m)^MODULES\s*=.*$', 'MODULES = "libc libgxm_es4 libgpu_es4 libfios2 libsmart"'
  [IO.File]::WriteAllText($Pack, $txt, $Utf8)
}
$env:TARGET = ''
$env:ATIV_DUMP = $Lib
$Logs = Join-Path $Root 'logs'
function Stage($name, $argsList, $extraEnv) {
  $t0 = Get-Date
  foreach ($k in $extraEnv.Keys) { Set-Item "env:$k" $extraEnv[$k] }
  $log = Join-Path $Logs ("20_$name.log")
  if (Test-Path $log) { $i = 1; while (Test-Path (Join-Path $Logs ("20_${name}_retry$i.log"))) { $i++ }; $log = Join-Path $Logs ("20_${name}_retry$i.log") }
  Push-Location $Nativ
  & $Py 'pipeline\vitarecomp.py' @argsList *> $log
  $rc = $LASTEXITCODE
  $script:LastRc = $rc
  Pop-Location
  foreach ($k in $extraEnv.Keys) { Remove-Item "env:$k" -ErrorAction SilentlyContinue }
  $secs = [int]((Get-Date) - $t0).TotalSeconds
  "$name`t${secs}s`texit=$rc`t$(Get-Date -Format s)" | Add-Content (Join-Path $Logs '20_stage_times.tsv')
  Write-Host "$name exit=$rc ${secs}s -> $log"
}
[Threading.Thread]::CurrentThread.CurrentCulture = [Globalization.CultureInfo]::InvariantCulture
# Input: the load route (START 700, 800, DOWN 1000, CROSS 1100, 1400, 1700), then a fixed walk: left stick forward 2100-2500, forward-right 2500-2700, forward 2700-3200, jumps (CROSS) every 200 frames from 2200. Fixed clock, unpaced from 2000, so a run repeats exactly.
$lines = @(Get-Content (Join-Path $Root "tools\$InputFile") -ErrorAction Stop | Where-Object { $_ -match '\S' })
$saveDir = Join-Path $Root 'out\saves\bug_slot8'
if (-not (Test-Path (Join-Path $saveDir 'data0008.bin'))) { Write-Error "missing $saveDir"; exit 2 }
$TW = Join-Path $Dst 'test_win'
$in = '700-730:8,800-830:8,1000-1010:40,1100-1110:4000,1400-1410:4000,1700-1710:4000'
$worst = 0
foreach ($ln in $lines) {
  $p = $ln.Split('|'); $tag = $p[0].Trim(); $list = ''
  if ($p.Count -gt 1) { $list = $p[1].Trim() }
  if ($tag -notmatch '^[A-Za-z0-9_]+$' -or $list -notmatch '^[A-Za-z0-9_=,:.\- ]*$') { Write-Error "bad sweep line: $ln"; exit 2 }
  $e = 'RECOMP_LOG_CTRL=0 RECOMP_CLOCK=fixed RECOMP_GPU_STATS=1'
  if ($list -match '=') { $e += " $list" } elseif ($list -ne '') { $e += " RECOMP_GPU_SKIP_FPROG=$list" }
  Write-Host "variant $tag skip=[$list]"
  Stage "${Prefix}_$tag" @('test','PCSA00068') @{ TEST_FRAMES='2000'; TIMEOUT='600'; SHOT_EVERY='2000'; TEST_INPUT=$in; TEST_SAVES=$saveDir; EXTRA_ENV=$e }
  if ($script:LastRc -gt $worst) { $worst = $script:LastRc }
  $out = Join-Path $Root "out\shots\${Prefix}_$tag"
  New-Item -ItemType Directory -Force $out | Out-Null
  Get-ChildItem $TW -Filter 'shot_*.ppm' | ForEach-Object { Copy-Item $_.FullName (Join-Path $out $_.Name) -Force }
  Get-ChildItem $TW -Filter 'dump_*' -ErrorAction SilentlyContinue | ForEach-Object { Copy-Item $_.FullName (Join-Path $out $_.Name) -Force }
  Copy-Item (Join-Path $TW 'test.log') (Join-Path $out 'test.log') -Force -ErrorAction SilentlyContinue
}
Write-Host "done. bug sweep finished, worst exit=$worst"
exit $worst
