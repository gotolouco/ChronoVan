# Phase 2 job (D40): per-program sweep on out\PCSA00068_diag. The manual1 load route, then no input, fixed clock, unpaced from frame 1800, 2300 frames. Reads tools\sweep_list.txt (comma list; BASE means no skip) and runs one game per entry with RECOMP_GPU_SKIP_FPROG=<entry>; shots 2200 and 2300 go to out\shots\sweep_<entry>. Run by tools\runner.ps1 (D19).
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
$in = $parts -join ','
$saveDir = Join-Path $Root 'out\saves\manual1'
if (-not (Test-Path (Join-Path $saveDir 'data0001.bin'))) { Write-Error "missing $saveDir"; exit 2 }
$list = @((Get-Content (Join-Path $Root 'tools\sweep_list.txt') -Raw -ErrorAction Stop).Trim() -split ',') | ForEach-Object { $_.Trim() } | Where-Object { $_ -match '^(BASE[0-9]*|[0-9a-fA-F]{8})$' }
Write-Host ("entries: " + ($list -join ' '))
$TW = Join-Path $Dst 'test_win'
$rc = 0
foreach ($ent in $list) {
  $e = 'RECOMP_LOG_CTRL=0 RECOMP_CLOCK=fixed RECOMP_UNPACED=1800'
  if ($ent -notlike 'BASE*') { $e = $e + ' RECOMP_GPU_SKIP_FPROG=' + $ent }
  Stage "sweep_$ent" @('test','PCSA00068') @{ TEST_FRAMES='2300'; TIMEOUT='300'; SHOT_EVERY='100'; TEST_INPUT=$in; TEST_SAVES=$saveDir; EXTRA_ENV=$e }
  if ($script:LastRc -ne 0) { $rc = $script:LastRc }
  $out = Join-Path $Root "out\shots\sweep_$ent"
  New-Item -ItemType Directory -Force $out | Out-Null
  foreach ($n in '02200', '02300') { Copy-Item (Join-Path $TW "shot_$n.ppm") (Join-Path $out "shot_$n.ppm") -Force -ErrorAction SilentlyContinue }
}
Write-Host "done. sweep finished, exit=$rc"
exit $rc
