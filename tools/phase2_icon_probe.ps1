# Phase 2 job (goal: Binocucom icon): the job 029 route to the dark room at frame 3100, then no input and a tap on the Binocucom icon (124,1040) every 200 frames. Shots every 25. Exit code is vitarecomp's. Run by tools\runner.ps1 (D19).
# Starts from out\saves\autosave1 (TEST_SAVES). A shot every 500 frames. Exit code is vitarecomp's. Run by tools\runner.ps1 (D19).
$ErrorActionPreference = 'Continue'
$Root = 'C:\Users\Goto\Documents\sly4_pc'
$Nativ = Join-Path $Root 'tools\nativ'
$Lib  = Join-Path $env:LOCALAPPDATA 'ProjectNativ\Nativ\library'
$Py = @((Join-Path $Nativ '.venv\Scripts\python.exe'), (Join-Path $Root '.venv\Scripts\python.exe')) | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $Py) { Write-Error 'no .venv python found under tools\nativ or the project root'; exit 2 }
$Dst = Join-Path $Lib 'decrypted\PCSA00068\recomp'
$Src = Join-Path $Root 'out\PCSA00068_f32m'   # the build with libsmart in MODULES (logs/20_libsmart_build.md)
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
# Input: the job 013 menu route to Load Game (START 700 and 800, DOWN 1000, CROSS 1100, 1400, 1700), then from frame 1900 to 21900 seeded pseudo-random play:
# every 60 frames the left stick goes to a random direction (8 directions or centre), the right stick moves the camera at random now and then, and every 40 frames one of
# CROSS, SQUARE, CIRCLE, TRIANGLE, L, R is pressed for 10 frames. START is never pressed. Seed 4242, so every run sends the same input. Fixed clock, unpaced from 1900.
$parts = @('700-730:8', '800-830:8', '1000-1010:40', '1100-1110:4000', '1400-1410:4000', '1700-1710:4000')
# Same input as jobs 029 and 035 up to frame 3099 (it reached the dark room with the spotlight and the tutorial arrow). From 3100 no input at all, and a tap on the Binocucom icon (front panel 124,1040 = picture 62,520; the icon circle is centred near 62,542 with radius 53) for 12 frames at 3100, 3300, 3500, 3700, 3900.
for ($f = 1900; $f -lt 3100; $f += 50) { $parts += ('{0}-{1}:4000' -f $f, ($f + 10)) }
for ($f = 1950; $f -lt 3100; $f += 400) { $parts += ('{0}-{1}:8000' -f $f, ($f + 10)) }
$st = @()
for ($f = 1900; $f -lt 3100; $f += 250) {
  $lx = 128
  if (($f - 1900) % 500 -eq 0) { $lx = 255 } else { $lx = 0 }
  $st += ('{0}-{1}:128,0,128,128' -f $f, ($f + 209))
  $st += ('{0}-{1}:{2},0,128,128' -f ($f + 210), ($f + 249), $lx)
}
$touch = '3100-3111:124,1040;3300-3311:124,1040;3500-3511:124,1040;3700-3711:124,1040;3900-3911:124,1040'
$sticks = $st -join ';'
$in = $parts -join ','
$saveDir = Join-Path $Root 'out\saves\autosave1'
if (-not (Test-Path (Join-Path $saveDir 'data0001.bin'))) { Write-Error "missing $saveDir"; exit 2 }
$t0 = Get-Date
Stage 'iconprobe' @('test','PCSA00068') @{ TEST_FRAMES='4300'; TIMEOUT='1200'; SHOT_EVERY='25'; TEST_INPUT=$in; TEST_TOUCH=$touch; TEST_SAVES=$saveDir; EXTRA_ENV="RECOMP_LOG_CTRL=0 RECOMP_HITCH_LOG=40 RECOMP_CLOCK=fixed RECOMP_UNPACED=1900 RECOMP_INPUT_STICKS=$sticks" }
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
$csv = Join-Path $Logs "52_icon_$stamp.csv"
$rows | Export-Csv -Path $csv -NoTypeInformation -Encoding ASCII
Write-Host "play csv: $csv ($($rows.Count) shots)"
$tl = Join-Path $TW 'test.log'
if (Test-Path $tl) {
  Copy-Item $tl (Join-Path $Logs "52_icon_game_$stamp.log") -Force
  $h = @(Select-String -Path $tl -Pattern 'hitch' -SimpleMatch).Count
  Write-Host "hitch lines in test.log: $h"
}
Copy-Item (Join-Path $TW 'gaps.json') (Join-Path $Logs "52_icon_gaps_$stamp.json") -Force -ErrorAction SilentlyContinue
# files written under the recomp folder during the run, other than the shots (save data shows up here if the game saved)
$saves = @(Get-ChildItem $Dst -Recurse -File -Depth 5 -ErrorAction SilentlyContinue | Where-Object { $_.LastWriteTime -ge $t0 -and $_.Name -notlike 'shot_*' -and $_.FullName -notlike '*\test_win\*' } | ForEach-Object { '{0}  {1} bytes  {2}' -f $_.LastWriteTime.ToString('s'), $_.Length, $_.FullName })
Set-Content -Path (Join-Path $Logs "52_icon_saves_$stamp.txt") -Value $saves -Encoding ASCII
Write-Host "files written during the run (excluding shots and test_win): $($saves.Count)"
$sd = Join-Path $TW 'fs\savedata0'
$sf = @(Get-ChildItem $sd -Recurse -File -Force -ErrorAction SilentlyContinue | ForEach-Object { '{0}  {1} bytes  {2}' -f $_.LastWriteTime.ToString('s'), $_.Length, $_.FullName })
Set-Content -Path (Join-Path $Logs "52_icon_files_$stamp.txt") -Value $sf -Encoding ASCII
Write-Host "savedata0 files after the run: $($sf.Count)"
Write-Host "done. play probe finished, vitarecomp exit=$script:LastRc"
exit $script:LastRc
