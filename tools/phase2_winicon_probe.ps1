# Phase 2 job (goal: Binocucom icon): a WINDOWED run of out\PCSA00068_f32m for 100 s, volume 0.03, from the save the user's manual play left (copied into the game's save folder first), the job 013 load route typed as input, then three touches of a finger on the Binocucom icon pushed through SDL (RECOMP_FINGER_SCRIPT: the window's own touchscreen path, not the headless script) at frames 2000, 2200 and 2400, with RECOMP_SHOT=25 so the pictures can be read.
# A game window opens for about 100 s. The script stops exactly the process tree it started (taskkill /T /F /PID), moves the shot_*.ppm files that the game wrote in its folder to out\shots\winicon and copies session.log to logs\54_winicon_<stamp>.log. Exit 0 if the game ran the whole window.
param()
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
[Threading.Thread]::CurrentThread.CurrentCulture = [Globalization.CultureInfo]::InvariantCulture
$Recomp = $Dst
$saveDir = Join-Path $Recomp 'fs\savedata0'
$keep = Join-Path $Root 'out\saves\autosave1'
$manual = Join-Path $Root 'out\saves\manual1'
if (Test-Path (Join-Path $manual 'data0001.bin')) {
  New-Item -ItemType Directory -Force $saveDir | Out-Null
  $bk = Join-Path $Root ('out\saves\live_backup_' + (Get-Date -Format 'yyyyMMdd_HHmmss'))
  New-Item -ItemType Directory -Force $bk | Out-Null
  Copy-Item (Join-Path $saveDir '*') $bk -Force -ErrorAction SilentlyContinue
  Copy-Item (Join-Path $manual '*') $saveDir -Force
  Write-Host "save folder backed up to $bk and set to manual1"
} elseif ($false) {
  if ((Test-Path $saveDir) -and (@(Get-ChildItem $saveDir -Force -ErrorAction SilentlyContinue).Count -gt 0)) { Write-Host "save folder not empty, left alone: $saveDir" }
  elseif (Test-Path (Join-Path $keep 'data0001.bin')) { New-Item -ItemType Directory -Force $saveDir | Out-Null; Copy-Item (Join-Path $keep '*') $saveDir -Force; Write-Host "save copied to $saveDir" }
  else { Write-Host "no kept save at $keep" }
}
$stamp = Get-Date -Format 'yyyyMMdd_HHmmss'
$route = '700-730:8,800-830:8,1000-1010:40,1100-1110:4000,1400-1410:4000,1700-1710:4000'
$fing = "2000:down:0:0.065,0.956;2020:up:0:0.065,0.956;2200:down:0:0.065,0.956;2220:up:0:0.065,0.956;2400:down:0:0.065,0.956;2430:up:0:0.065,0.956"
$env:EXTRA_ENV = "RECOMP_VOLUME=0.03 RECOMP_INPUT=$route RECOMP_LOG_TOUCH=1 RECOMP_SHOT=25 RECOMP_FINGER_SCRIPT=$fing"
$psi = New-Object System.Diagnostics.ProcessStartInfo
$psi.FileName = $Py
$psi.Arguments = 'pipeline\vitarecomp.py run PCSA00068'
$psi.WorkingDirectory = $Nativ
$psi.UseShellExecute = $false
$psi.RedirectStandardOutput = $true
$psi.RedirectStandardError = $true
$p = New-Object System.Diagnostics.Process
$p.StartInfo = $psi
$outFile = Join-Path $Logs "54_winicon_out_$stamp.txt"
$null = $p.Start()
$outTask = $p.StandardOutput.ReadToEndAsync()
$errTask = $p.StandardError.ReadToEndAsync()
$done = $p.WaitForExit(100000)
$early = $done
if (-not $done) { & taskkill /T /F /PID $p.Id | Out-Null; Start-Sleep -Seconds 3 }
Remove-Item env:EXTRA_ENV -ErrorAction SilentlyContinue
$txt = ''
try { $txt = $outTask.Result + "`n" + $errTask.Result } catch { $txt = "could not read output: $_" }
Set-Content -Path $outFile -Value $txt -Encoding UTF8
$sl = Join-Path $Recomp 'session.log'
if (Test-Path $sl) { Copy-Item $sl (Join-Path $Logs "54_winicon_$stamp.log") -Force }
$sd = Join-Path $Root 'out\shots\winicon'
New-Item -ItemType Directory -Force $sd | Out-Null
Get-ChildItem $Recomp -Filter 'shot_*.ppm' -File | ForEach-Object { Move-Item $_.FullName (Join-Path $sd $_.Name) -Force }
Write-Host ("game ran " + $(if ($early) { "and exited by itself before 100 s" } else { "for the full 100 s window and was stopped" }))
Select-String -Path $outFile, (Join-Path $Logs "54_winicon_$stamp.log") -Pattern 'touch:|finger script|replaying|shot' -ErrorAction SilentlyContinue | Select-Object -First 40 | ForEach-Object { Write-Host $_.Line }
if ($early) { exit 1 } else { exit 0 }
