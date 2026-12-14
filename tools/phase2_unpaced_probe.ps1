# Phase 2 job 005 (stage B, D21: fixed clock, unpaced from frame 13350; same input as job 004, on the reseeded build out\PCSA00068_seed1; copied into the library): get through the autosave notice and into free play. Same input as the fps probe up to frame 11430, then
# CROSS taps at 13300/13400/13500/13600 to dismiss the autosave notice, then the left stick forward (RECOMP_INPUT_STICKS), jumps (CROSS),
# a turn, SQUARE/TRIANGLE/L presses, and a START pause at 16000. 16400 frames, paced. Writes logs\26_unpaced_*.csv (invariant culture, dots),
# the game log, gaps.json, and a list of save files written during the run. Exit code is vitarecomp's. Run by tools\runner.ps1 (D19).
$ErrorActionPreference = 'Continue'
$Root = 'C:\Users\Goto\Documents\sly4_pc'
$Nativ = Join-Path $Root 'tools\nativ'
$Lib  = Join-Path $env:LOCALAPPDATA 'ProjectNativ\Nativ\library'
$Py = @((Join-Path $Nativ '.venv\Scripts\python.exe'), (Join-Path $Root '.venv\Scripts\python.exe')) | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $Py) { Write-Error 'no .venv python found under tools\nativ or the project root'; exit 2 }
$Dst = Join-Path $Lib 'decrypted\PCSA00068\recomp'
$Src = Join-Path $Root 'out\PCSA00068_seed1'   # the build with libsmart in MODULES (logs/20_libsmart_build.md)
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
# Input: probe 3 pattern to 11400, then the stage A additions.
$parts = @('400-440:8', '480-520:2000')
for ($f = 700; $f -le 11400; $f += 100) {
  $mask = if ((($f - 700) / 100) % 2 -eq 0) { '8' } else { '4000' }
  $parts += ('{0}-{1}:{2}' -f $f, ($f + 30), $mask)
}
$in = $parts -join ','
foreach ($f in 13300, 13400, 13500, 13600) { $parts += ('{0}-{1}:4000' -f $f, ($f + 30)) }
foreach ($f in 14000, 14200, 14400, 14600, 14800, 15000, 15200, 15400) { $parts += ('{0}-{1}:4000' -f $f, ($f + 10)) }
$parts += '15500-15510:8000'   # SQUARE
$parts += '15600-15610:1000'   # TRIANGLE
$parts += '15700-15760:100'    # L held
$parts += '16000-16030:8'      # START: pause menu
$parts += '16150-16180:2000'   # CIRCLE: back
$in = $parts -join ','
# left stick: forward 13800-14500, forward-right 14500-14700, forward 14700-15500, back 15800-15900. Bytes lx,ly,rx,ry; 128 is centre, ly 0 is up.
$sticks = '13800-14500:128,0,128,128;14500-14700:255,0,128,128;14700-15500:128,0,128,128;15800-15900:128,255,128,128'
$t0 = Get-Date
Stage 'unpacedprobe' @('test','PCSA00068') @{ TEST_FRAMES='16400'; TIMEOUT='1100'; SHOT_EVERY='250'; TEST_INPUT=$in; EXTRA_ENV="RECOMP_LOG_CTRL=0 RECOMP_HITCH_LOG=40 RECOMP_CLOCK=fixed RECOMP_UNPACED=13350 RECOMP_INPUT_STICKS=$sticks" }
$stamp = Get-Date -Format 'yyyyMMdd_HHmmss'
$TW = Join-Path $Dst 'test_win'
$shots = @(Get-ChildItem $TW -Filter 'shot_*.ppm' -ErrorAction SilentlyContinue | Where-Object { $_.LastWriteTime -ge $t0 } |
  ForEach-Object { [pscustomobject]@{ frame = [int]($_.BaseName -replace '\D', ''); t = $_.LastWriteTime } } | Sort-Object frame)
$rows = @(); $prev = $null
foreach ($s in $shots) {
  $secs = [math]::Round(($s.t - $t0).TotalSeconds, 1)
  $fps = ''; $df = ''; $ds = ''
  if ($prev) { $df = $s.frame - $prev.frame; $ds = [math]::Round(($s.t - $prev.t).TotalSeconds, 2); if ($ds -gt 0) { $fps = [math]::Round($df / $ds, 1) } }
  $rows += [pscustomobject]@{ frame = $s.frame; wall_s = $secs; d_frames = $df; d_secs = $ds; fps = $fps }
  $prev = $s
}
$csv = Join-Path $Logs "26_unpaced_$stamp.csv"
$rows | Export-Csv -Path $csv -NoTypeInformation -Encoding ASCII
Write-Host "play csv: $csv ($($rows.Count) shots)"
$tl = Join-Path $TW 'test.log'
if (Test-Path $tl) {
  Copy-Item $tl (Join-Path $Logs "26_unpaced_game_$stamp.log") -Force
  $h = @(Select-String -Path $tl -Pattern 'hitch' -SimpleMatch).Count
  Write-Host "hitch lines in test.log: $h"
}
Copy-Item (Join-Path $TW 'gaps.json') (Join-Path $Logs "26_unpaced_gaps_$stamp.json") -Force -ErrorAction SilentlyContinue
# files written under the recomp folder during the run, other than the shots (save data shows up here if the game saved)
$saves = @(Get-ChildItem $Dst -Recurse -File -Depth 5 -ErrorAction SilentlyContinue | Where-Object { $_.LastWriteTime -ge $t0 -and $_.Name -notlike 'shot_*' -and $_.FullName -notlike '*\test_win\*' } | ForEach-Object { '{0}  {1} bytes  {2}' -f $_.LastWriteTime.ToString('s'), $_.Length, $_.FullName })
Set-Content -Path (Join-Path $Logs "26_unpaced_saves_$stamp.txt") -Value $saves -Encoding ASCII
Write-Host "files written during the run (excluding shots and test_win): $($saves.Count)"
Write-Host "done. play probe finished, vitarecomp exit=$script:LastRc"
exit $script:LastRc
