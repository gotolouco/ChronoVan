# Phase 2 job (D36): A/B on out\PCSA00068_diag, Paris route from autosave1 with the job 017 walk (3300 frames, fixed clock, shots every 100): tag skip_off as is, tag skip_on with RECOMP_GPU_SKIP_FPROG=10ba9a70 (the F32M pass). Shots to out\shots\<tag>. Run by tools\runner.ps1 (D19).
$ErrorActionPreference = 'Continue'
$Root = 'C:\Users\Goto\Documents\sly4_pc'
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
$parts = @('700-730:8', '800-830:8', '1000-1010:40', '1100-1110:4000', '1400-1410:4000', '1700-1710:4000')
foreach ($f in 2200, 2400, 2600, 2800, 3000) { $parts += ('{0}-{1}:4000' -f $f, ($f + 10)) }
$in = $parts -join ','
$sticks = '2100-2500:128,0,128,128;2500-2700:255,0,128,128;2700-3200:128,0,128,128'
$saveDir = Join-Path $Root 'out\saves\autosave1'
if (-not (Test-Path (Join-Path $saveDir 'data0001.bin'))) { Write-Error "missing $saveDir"; exit 2 }
$TW = Join-Path $Dst 'test_win'
$rc = 0
foreach ($tag in 'skip_off', 'skip_on') {
  Stage "ab_$tag" @('test','PCSA00068') @{ TEST_FRAMES='3300'; TIMEOUT='600'; SHOT_EVERY='100'; TEST_INPUT=$in; TEST_SAVES=$saveDir; EXTRA_ENV=("RECOMP_LOG_CTRL=0 RECOMP_CLOCK=fixed RECOMP_UNPACED=2000 RECOMP_INPUT_STICKS=$sticks" + $(if ($tag -eq 'skip_on') { ' RECOMP_GPU_SKIP_FPROG=10ba9a70' } else { '' })) }
  if ($script:LastRc -ne 0) { $rc = $script:LastRc }
  $out = Join-Path $Root "out\shots\$tag"
  New-Item -ItemType Directory -Force $out | Out-Null
  Get-ChildItem $TW -Filter 'shot_*.ppm' | ForEach-Object { Copy-Item $_.FullName (Join-Path $out $_.Name) -Force }
  Copy-Item (Join-Path $TW 'gfxcov.json') (Join-Path $out 'gfxcov.json') -Force -ErrorAction SilentlyContinue
  Copy-Item (Join-Path $TW 'gaps.json') (Join-Path $out 'gaps.json') -Force -ErrorAction SilentlyContinue
  Copy-Item (Join-Path $TW 'test.log') (Join-Path $out 'test.log') -Force -ErrorAction SilentlyContinue
  Write-Host "shots for $tag copied to $out"
}
Write-Host "done. ab run finished, exit=$rc"
exit $rc
