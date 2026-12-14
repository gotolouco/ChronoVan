# Phase 2 FPS probe (job 001): wall-clock frame rate through the same input as probe 3, with the START/CROSS taps stopped before the
# Museum Heist gameplay so Sly idles in the 3D street instead of pausing. Writes logs\23_fps_<stamp>.csv (frame, wall seconds, fps per
# 250-frame window) from the shot file times, copies test.log, and counts hitch lines (RECOMP_HITCH_LOG=40: frames over 40 ms).
# The run is PACED (guest time followed wall time in probe 3: 20001 frames in 671 s, 30 fps flips), so the CSV shows whether the host
# holds the game's 30 fps in each scene, not how much headroom it has. It does not measure audio: the test run is headless. Run by tools\runner.ps1 (D19) or by hand: powershell -ExecutionPolicy Bypass -File tools\phase2_fps_probe.ps1
$ErrorActionPreference = 'Continue'
$Root = 'C:\Users\Goto\Documents\sly4_pc'
$Nativ = Join-Path $Root 'tools\nativ'
$Lib  = Join-Path $env:LOCALAPPDATA 'ProjectNativ\Nativ\library'
$Py = @((Join-Path $Nativ '.venv\Scripts\python.exe'), (Join-Path $Root '.venv\Scripts\python.exe')) | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $Py) { Write-Error 'no .venv python found under tools\nativ or the project root'; exit 2 }
$Dst = Join-Path $Lib 'decrypted\PCSA00068\recomp'
$Src = Join-Path $Root 'out\PCSA00068_libsmart'   # the build with libsmart in MODULES (logs/20_libsmart_build.md)
if (-not (Test-Path $Src)) { Write-Error "missing $Src"; exit 2 }
New-Item -ItemType Directory -Force $Dst | Out-Null
Get-ChildItem $Src -File | ForEach-Object { Copy-Item $_.FullName (Join-Path $Dst $_.Name) -Force }
# the pack must list libsmart too, or the game would not load the module. UTF-8 without a BOM (PowerShell 5.1 Set-Content -Encoding UTF8 writes a BOM, which Python's TOML reader rejects).
# A backup is kept as pack.toml.bak (the first one is never overwritten); GENERATED is dropped so import does not rewrite the file.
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
# Input: START at 400, CIRCLE at 480, then START/CROSS alternating every 100 frames from 700 (probe 3's pattern), stopped after 11430.
$parts = @('400-440:8', '480-520:2000')
for ($f = 700; $f -le 11400; $f += 100) {
  $mask = if ((($f - 700) / 100) % 2 -eq 0) { '8' } else { '4000' }
  $parts += ('{0}-{1}:{2}' -f $f, ($f + 30), $mask)
}
$in = $parts -join ','
$t0 = Get-Date
Stage 'fpsprobe' @('test','PCSA00068') @{ TEST_FRAMES='14000'; TIMEOUT='900'; SHOT_EVERY='250'; TEST_INPUT=$in; EXTRA_ENV='RECOMP_LOG_CTRL=0 RECOMP_HITCH_LOG=40' }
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
$csv = Join-Path $Logs "23_fps_$stamp.csv"
$rows | Export-Csv -Path $csv -NoTypeInformation -Encoding ASCII
Write-Host "fps csv: $csv ($($rows.Count) shots)"
$tl = Join-Path $TW 'test.log'
if (Test-Path $tl) {
  Copy-Item $tl (Join-Path $Logs "23_fps_game_$stamp.log") -Force
  $h = @(Select-String -Path $tl -Pattern 'hitch' -SimpleMatch).Count
  Write-Host "hitch lines in test.log: $h"
}
Copy-Item (Join-Path $TW 'gaps.json') (Join-Path $Logs "23_fps_gaps_$stamp.json") -Force -ErrorAction SilentlyContinue
Write-Host "done. fps probe finished, vitarecomp exit=$script:LastRc"
exit $script:LastRc
