# Phase 2 input probe: one long run with START held for 40 frames at several points, controller reads logged.
# Usage:  powershell -ExecutionPolicy Bypass -File tools\phase2_windows.ps1
# It copies the cross-built binaries from out\PCSA00068 into Nativ's library only if they are absent, then runs
# vitarecomp stages and writes one raw log per stage under logs\. It does not delete or overwrite game files.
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
  Pop-Location
  foreach ($k in $extraEnv.Keys) { Remove-Item "env:$k" -ErrorAction SilentlyContinue }
  $secs = [int]((Get-Date) - $t0).TotalSeconds
  "$name`t${secs}s`texit=$rc`t$(Get-Date -Format s)" | Add-Content (Join-Path $Logs '20_stage_times.tsv')
  Write-Host "$name exit=$rc ${secs}s -> $log"
}
# START (mask 8, hex) held 40 frames at 400, 700, 1000, 1300; CROSS (mask 4000, hex) held 40 frames after each; RECOMP_LOG_CTRL=1 logs the first 20 scripted presses as the game reads them.
$in = '400-440:8,480-520:4000,700-740:8,780-820:4000,1000-1040:8,1080-1120:4000,1300-1340:8,1380-1420:4000,1600-1640:4000,1800-1840:4000,2000-2040:4000,2200-2240:4000'
Stage 'inputprobe' @('test','PCSA00068') @{ TEST_FRAMES='3600'; TIMEOUT='900'; SHOT_EVERY='200'; TEST_INPUT=$in; EXTRA_ENV='RECOMP_LOG_CTRL=1' }
Write-Host 'done. Tell Claude: probe ready.'
