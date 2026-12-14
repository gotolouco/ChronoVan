# Phase 2 job (goal: Sly rear touchpad): two taps on the REAR panel centre (960,500) at frames 2100 and 2400, served through RECOMP_INPUT_PLAY from out\recordings\rear_touch.txt (touch lines of port 1 only; the scripted buttons still come from RECOMP_INPUT). The controls page says the rear pad shows the compass and pings a waypoint. Shots every 25. Exit code is vitarecomp's. Run by tools\runner.ps1 (D19).
# Exit code is vitarecomp's. Run by tools\runner.ps1 (D19).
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
# Input: the job 013 load route (START 700 and 800, DOWN 1000, CROSS 1100, 1400, 1700), then in free play: a touch on the Binocucom icon at the lower left (front panel 70,1040) at 2100 and again at 2400,
# TRIANGLE 2500, L held 2550-2600, R held 2650-2700, then START at 2800 for the pause menu, DOWN at 2860 and 2900 (to Save Game), CROSS at 2960 and 3100. Shots every 50 frames. Paced. Starts from out\saves\autosave1.
$parts = @('700-730:8', '800-830:8', '1000-1010:40', '1100-1110:4000', '1400-1410:4000', '1700-1710:4000', '2500-2510:1000', '2550-2600:100', '2650-2700:200', '2800-2810:8', '2860-2865:40', '2900-2905:40', '2960-2970:4000', '3100-3110:4000')
$touch = ''
$in = $parts -join ','
$saveDir = Join-Path $Root 'out\saves\autosave1'
if (-not (Test-Path (Join-Path $saveDir 'data0001.bin'))) { Write-Error "missing $saveDir"; exit 2 }
$t0 = Get-Date
Stage 'rearprobe' @('test','PCSA00068') @{ TEST_FRAMES='2700'; TIMEOUT='600'; SHOT_EVERY='25'; TEST_INPUT=$in; TEST_TOUCH=$touch; TEST_SAVES=$saveDir; EXTRA_ENV="RECOMP_LOG_CTRL=0 RECOMP_LOG_TOUCH=1 RECOMP_INPUT_PLAY=C:\Users\Goto\Documents\sly4_pc\out\recordings\rear_touch.txt RECOMP_HITCH_LOG=40" }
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
$csv = Join-Path $Logs "50_rear_$stamp.csv"
$rows | Export-Csv -Path $csv -NoTypeInformation -Encoding ASCII
Write-Host "play csv: $csv ($($rows.Count) shots)"
$tl = Join-Path $TW 'test.log'
if (Test-Path $tl) {
  Copy-Item $tl (Join-Path $Logs "50_rear_game_$stamp.log") -Force
  $h = @(Select-String -Path $tl -Pattern 'hitch' -SimpleMatch).Count
  Write-Host "hitch lines in test.log: $h"
}
Copy-Item (Join-Path $TW 'gaps.json') (Join-Path $Logs "50_rear_gaps_$stamp.json") -Force -ErrorAction SilentlyContinue
# files written under the recomp folder during the run, other than the shots (save data shows up here if the game saved)
$saves = @(Get-ChildItem $Dst -Recurse -File -Depth 5 -ErrorAction SilentlyContinue | Where-Object { $_.LastWriteTime -ge $t0 -and $_.Name -notlike 'shot_*' -and $_.FullName -notlike '*\test_win\*' } | ForEach-Object { '{0}  {1} bytes  {2}' -f $_.LastWriteTime.ToString('s'), $_.Length, $_.FullName })
Set-Content -Path (Join-Path $Logs "50_rear_saves_$stamp.txt") -Value $saves -Encoding ASCII
Write-Host "files written during the run (excluding shots and test_win): $($saves.Count)"
$sd = Join-Path $TW 'fs\savedata0'
$sf = @(Get-ChildItem $sd -Recurse -File -Force -ErrorAction SilentlyContinue | ForEach-Object { '{0}  {1} bytes  {2}' -f $_.LastWriteTime.ToString('s'), $_.Length, $_.FullName })
Set-Content -Path (Join-Path $Logs "50_rear_files_$stamp.txt") -Value $sf -Encoding ASCII
Write-Host "savedata0 files after the run: $($sf.Count)"
Write-Host "done. play probe finished, vitarecomp exit=$script:LastRc"
exit $script:LastRc
