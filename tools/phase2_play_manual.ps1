# Phase 2 job: play by hand (stage E). No scripted input. Starts the game in a window with sound, keyboard or controller, the way a player would: vitarecomp run PCSA00068.
#   powershell -ExecutionPolicy Bypass -File tools\phase2_play_manual.ps1            (from a PowerShell window: you see the game's log lines there)
#   powershell -ExecutionPolicy Bypass -File tools\phase2_play_manual.ps1 -WithSave  (first puts the save kept by job 010, out\saves\autosave1, into the game's save folder if that folder is empty, so Main Menu > Load Game goes straight to the Museum Heist street)
#   -NoRecord  does not record your input. By default it records every controller, touch and motion read to out\recordings\play_<stamp>\input.txt, with a copy of the save as it was at the start, so a run of yours can be replayed headless (RECOMP_INPUT_RECORD).
# Controls (docs/player-guide.md): arrow keys d-pad, WASD left stick, Space/C/F/E = Cross/Circle/Square/Triangle, Enter = Start, Tab = Select, mouse buttons or Q/R = L/R, Alt+click = front touch. F10 or Esc opens the host menu.
# The game's log goes to logs\40_play_manual_<stamp>.log when you close it. Uses the build in out\PCSA00068_hotkey (f32m plus F3 / L3 = tap on the Binocucom icon, D34; out\PCSA00068_f32m is the rollback). Exit code is the game's. Do not run it while the job runner is busy with a probe (one game_host at a time).
#   -ShotEvery N  a screenshot every N presented frames (default 300, about every 10 s at 30 fps; 0 = none), converted to PNG and kept in logs\manual_captures\<stamp>\ while you play. Each file is <frame>_<time>.png. F5 in the game still marks the log and saves the last 180 frames (captures\f5_<frame>\); F12 saves a frame capture.
#   F11 in the game = bug mark: a screenshot of that frame and a copy of the save folder, both stamped with the date and time: out\saves\bug_<yyyymmdd_hhmmss>\ (the save files and screenshot.png; the copy is the game's last save at that moment, for the exact place also use Save Game) and logs\manual_captures\<stamp>\bug_<stamp>.png.
#   Saves: the save folder as it was at the start is backed up to out\saves\live_backup_<stamp>; every time the game writes the save while you play (pause menu > Save Game, autosave) a copy goes to out\saves\manual_<stamp>\save_<n>_<time>\, and one more at exit (save_final). A bug you see just before saving is then in the copy whose time matches the PNGs.
param([switch]$WithSave, [switch]$NoRecord, [int]$ShotEvery = 300, [string]$Build = 'PCSA00068_shadow')   # -Build PCSA00068_hotkey = the previous build (D54)
$ErrorActionPreference = 'Continue'
$Root = Split-Path -Parent $PSScriptRoot
$Nativ = Join-Path $Root 'tools\nativ'
$Lib  = Join-Path $env:LOCALAPPDATA 'ProjectNativ\Nativ\library'
$Py = @((Join-Path $Nativ '.venv\Scripts\python.exe'), (Join-Path $Root '.venv\Scripts\python.exe')) | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $Py) { Write-Error 'no .venv python found under tools\nativ or the project root'; exit 2 }
$Dst = Join-Path $Lib 'decrypted\PCSA00068\recomp'
$Src = Join-Path $Root ("out\$Build")   # default out\PCSA00068_shadow: f32m + F3 / L3 hotkey (D34) + the shadow atlas fix (D52, D54); out\PCSA00068_hotkey is the build before it, and the rollback   # the build with libsmart in MODULES (logs/20_libsmart_build.md)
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
[Threading.Thread]::CurrentThread.CurrentCulture = [Globalization.CultureInfo]::InvariantCulture
$Recomp = $Dst
$saveDir = Join-Path $Recomp 'fs\savedata0'
$keep = Join-Path $Root 'out\saves\autosave1'
if ($WithSave) {
  if ((Test-Path $saveDir) -and (@(Get-ChildItem $saveDir -Force -ErrorAction SilentlyContinue).Count -gt 0)) { Write-Host "save folder not empty, left alone: $saveDir" }
  elseif (Test-Path (Join-Path $keep 'data0001.bin')) { New-Item -ItemType Directory -Force $saveDir | Out-Null; Copy-Item (Join-Path $keep '*') $saveDir -Force; Write-Host "save copied to $saveDir" }
  else { Write-Host "no kept save at $keep" }
}
$stamp = Get-Date -Format 'yyyyMMdd_HHmmss'
$extra = ''
# backup of the live save folder as it is now (D41)
$bk = $null
if ((Test-Path $saveDir) -and (@(Get-ChildItem $saveDir -Force -ErrorAction SilentlyContinue).Count -gt 0)) {
  $bk = Join-Path $Root "out\saves\live_backup_$stamp"
  New-Item -ItemType Directory -Force $bk | Out-Null
  Copy-Item (Join-Path $saveDir '*') $bk -Recurse -Force
  Write-Host "save folder backed up to $bk"
}
if (-not $NoRecord) {
  $rec = Join-Path $Root "out\recordings\play_$stamp"
  New-Item -ItemType Directory -Force $rec | Out-Null
  if (Test-Path $saveDir) { Copy-Item $saveDir (Join-Path $rec 'savedata0') -Recurse -Force }
  $extra = "RECOMP_INPUT_RECORD=$(Join-Path $rec 'input.txt')"
  Write-Host "recording your input to $rec"
}
# screenshots (RECOMP_SHOT writes shot_NNNNN.ppm in the game's folder) and save copies, collected by a helper job while you play
$capDir = Join-Path $Logs "manual_captures\$stamp"
$saveCopies = Join-Path $Root "out\saves\manual_$stamp"
if ($ShotEvery -gt 0) {
  New-Item -ItemType Directory -Force $capDir | Out-Null
  Get-ChildItem $Recomp -Filter 'shot_*.ppm' -File -ErrorAction SilentlyContinue | ForEach-Object { Move-Item $_.FullName (Join-Path $capDir ('stale_' + $_.Name)) -Force }   # (left by an earlier run)
  $extra = (($extra + " RECOMP_SHOT=$ShotEvery").Trim())
  Write-Host "screenshots every $ShotEvery frames -> $capDir"
}
if ($extra) { $env:EXTRA_ENV = $extra }
$conv = Join-Path $Root 'tools\ppm2png.py'
$collect = {
  param($Recomp, $capDir, $saveDir, $saveCopies, $Py, $conv, $stopFile, $doShots, $bugRoot)
  $script:lastWrite = $null; $script:n = 0
  function Sweep($final) {
    if ($doShots) {
      Get-ChildItem $Recomp -Filter 'shot_*.ppm' -File -ErrorAction SilentlyContinue | Where-Object { $final -or ((Get-Date) - $_.LastWriteTime).TotalSeconds -gt 3 } | ForEach-Object {
        $fr = $_.BaseName -replace '\D', ''
        $dst = Join-Path $capDir ('{0}_{1}.png' -f $fr, $_.LastWriteTime.ToString('HHmmss'))
        & $Py $conv $_.FullName $dst 2>$null
        if ($LASTEXITCODE -eq 0 -and (Test-Path $dst)) { Remove-Item $_.FullName -Force -ErrorAction SilentlyContinue }
      }
    }
    $f = Get-ChildItem $saveDir -Recurse -File -Force -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending | Select-Object -First 1
    if ($f -and ($final -or ($script:lastWrite -ne $f.LastWriteTime -and ((Get-Date) - $f.LastWriteTime).TotalSeconds -gt 2))) {
      if ($script:lastWrite -ne $f.LastWriteTime -or $final) {
        $script:n++; $name = if ($final) { 'save_final' } else { 'save_{0:D2}_{1}' -f $script:n, $f.LastWriteTime.ToString('HHmmss') }
        $d = Join-Path $saveCopies $name; New-Item -ItemType Directory -Force $d | Out-Null
        Copy-Item (Join-Path $saveDir '*') $d -Recurse -Force -ErrorAction SilentlyContinue
        $script:lastWrite = $f.LastWriteTime
      }
    }
  }
  # F11 in the game (the bug mark, D42) leaves bug_<stamp>.mark and bug_<stamp>_f<frame>.ppm in the game's folder: the save folder is copied to <bugRoot>\bug_<stamp>\ with screenshot.png, and the picture also goes to the captures folder
  function Marks {
    Get-ChildItem $Recomp -Filter 'bug_*.mark' -File -ErrorAction SilentlyContinue | ForEach-Object {
      $lines = @(Get-Content $_.FullName -ErrorAction SilentlyContinue)
      if ($lines.Count -lt 2) { return }
      $stamp = $lines[0].Trim(); $ppm = Join-Path $Recomp $lines[1].Trim()
      if (-not (Test-Path $ppm) -and ((Get-Date) - $_.LastWriteTime).TotalSeconds -lt 10) { return }   # (the shot is written by the next presented frame)
      $d = Join-Path $bugRoot "bug_$stamp"; New-Item -ItemType Directory -Force $d | Out-Null
      Copy-Item (Join-Path $saveDir '*') $d -Recurse -Force -ErrorAction SilentlyContinue
      if (Test-Path $ppm) {
        & $Py $conv $ppm (Join-Path $d 'screenshot.png') 2>$null
        if ($LASTEXITCODE -eq 0 -and (Test-Path (Join-Path $d 'screenshot.png'))) {
          New-Item -ItemType Directory -Force $capDir | Out-Null
          Copy-Item (Join-Path $d 'screenshot.png') (Join-Path $capDir "bug_$stamp.png") -Force
          Remove-Item $ppm -Force -ErrorAction SilentlyContinue
        }
      }
      Remove-Item $_.FullName -Force -ErrorAction SilentlyContinue
    }
  }
  # (the save folder's newest file as it is when the helper starts is not a new save)
  $f0 = Get-ChildItem $saveDir -Recurse -File -Force -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending | Select-Object -First 1
  if ($f0) { $script:lastWrite = $f0.LastWriteTime }
  $tick = 0
  while (-not (Test-Path $stopFile)) { Start-Sleep -Seconds 1; Marks; $tick++; if ($tick % 8 -eq 0) { Sweep $false } }
  Sweep $true
  Marks
}
$stopFile = Join-Path $env:TEMP "sly4_manual_stop_$stamp"
Remove-Item $stopFile -ErrorAction SilentlyContinue
$helper = Start-Job -ScriptBlock $collect -ArgumentList $Recomp, $capDir, $saveDir, $saveCopies, $Py, $conv, $stopFile, ($ShotEvery -gt 0), (Join-Path $Root 'out\saves')
Write-Host 'starting the game: close its window to stop. Log lines follow.'
Push-Location $Nativ
& $Py 'pipeline\vitarecomp.py' 'run' 'PCSA00068'
$rc = $LASTEXITCODE
Pop-Location
Remove-Item env:EXTRA_ENV -ErrorAction SilentlyContinue
New-Item -ItemType File -Force $stopFile | Out-Null
Write-Host 'collecting the last screenshots and the final save copy...'
$null = Wait-Job $helper -Timeout 120
Receive-Job $helper -ErrorAction SilentlyContinue | Out-Null
Remove-Job $helper -Force -ErrorAction SilentlyContinue
Remove-Item $stopFile -ErrorAction SilentlyContinue
if ($ShotEvery -gt 0) { Write-Host ("screenshots kept: " + @(Get-ChildItem $capDir -Filter '*.png' -ErrorAction SilentlyContinue).Count + " in $capDir") }
if (Test-Path $saveCopies) { Write-Host ("save copies in " + $saveCopies + ": " + ((Get-ChildItem $saveCopies -Directory | ForEach-Object { $_.Name }) -join ', ')) }
$sl = Join-Path $Recomp 'session.log'
if (Test-Path $sl) { Copy-Item $sl (Join-Path $Logs "40_play_manual_$stamp.log") -Force; Write-Host "game log copied to logs\40_play_manual_$stamp.log" }
Write-Host "game exited with $rc"
exit $rc
