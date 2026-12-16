# Phase 2 job (D44, D45): GPU-vs-software check of the four world fragment programs (10b6af00, 10b396b0, 10b74520, 10b6d5b0) on the slot 8 save, started at present 1990 (the rooftop) with up to 10 full reports, blended draws only. Runs out\PCSA00068_diag for 2010 frames; the game writes its report to stderr (test.log) and the dumps to \tmp\gfxcheck_*.ppm on this drive, so the job makes C:\tmp if it is missing and copies the dumps to out\shots\bugchk3. Changes no source. Run by tools\runner.ps1 (D19).
$ErrorActionPreference = 'Continue'
$Root = Split-Path -Parent $PSScriptRoot
$Nativ = Join-Path $Root 'tools\nativ'
$Lib  = Join-Path $env:LOCALAPPDATA 'ProjectNativ\Nativ\library'
$Py = @((Join-Path $Nativ '.venv\Scripts\python.exe'), (Join-Path $Root '.venv\Scripts\python.exe')) | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $Py) { Write-Error 'no .venv python found under tools\nativ or the project root'; exit 2 }
$Dst = Join-Path $Lib 'decrypted\PCSA00068\recomp'
$Src = Join-Path $Root 'out\PCSA00068_diag'   # the build with libsmart in MODULES (logs/20_libsmart_build.md)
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

$saveDir = Join-Path $Root 'out\saves\bug_slot8'
if (-not (Test-Path (Join-Path $saveDir 'data0008.bin'))) { Write-Error "missing $saveDir"; exit 2 }
$TW = Join-Path $Dst 'test_win'
$tmpd = 'C:\tmp'
if (-not (Test-Path $tmpd)) { New-Item -ItemType Directory -Force $tmpd | Out-Null; Write-Host "made $tmpd (the game writes its check dumps to /tmp)" }
Get-ChildItem $tmpd -Filter 'gfxcheck_*' -ErrorAction SilentlyContinue | ForEach-Object { Remove-Item $_.FullName -Force }
$in = '700-730:8,800-830:8,1000-1010:40,1100-1110:4000,1400-1410:4000,1700-1710:4000'
$e = 'RECOMP_LOG_CTRL=0 RECOMP_CLOCK=fixed RECOMP_GPU_STATS=1 RECOMP_GFX_CHECK=rgb RECOMP_GFX_CHECK_FPROG=10b6af00,10b396b0,10b74520,10b6d5b0 RECOMP_GFX_CHECK_FROM=1990 RECOMP_GFX_CHECK_FULL=10 RECOMP_GFX_CHECK_BLEND=1'
Stage 'bug_chk' @('test','PCSA00068') @{ TEST_FRAMES='2010'; TIMEOUT='600'; SHOT_EVERY='10'; TEST_INPUT=$in; TEST_SAVES=$saveDir; EXTRA_ENV=$e }
$rc = $script:LastRc
$out = Join-Path $Root 'out\shots\bugchk3'
New-Item -ItemType Directory -Force $out | Out-Null
Get-ChildItem $tmpd -Filter 'gfxcheck_*' -ErrorAction SilentlyContinue | ForEach-Object { Copy-Item $_.FullName (Join-Path $out $_.Name) -Force }
Get-ChildItem $TW -Filter 'shot_*.ppm' | ForEach-Object { Copy-Item $_.FullName (Join-Path $out $_.Name) -Force }
Copy-Item (Join-Path $TW 'test.log') (Join-Path $out 'test.log') -Force -ErrorAction SilentlyContinue
Write-Host "dumps copied to $out"
Write-Host "done. check finished, exit=$rc"
exit $rc
