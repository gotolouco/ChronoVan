# Phase 2 input probe 2: answer No to "Want the full story?" and skip cutscenes to reach gameplay.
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
# START at 400, CIRCLE (mask 2000, hex) at 480 to answer No, then START and CROSS alternately for 30 frames every 100 frames to skip cutscenes and menus. A picture every 200 frames, 6000 frames.
$in = '400-440:8,480-520:2000,700-730:8,800-830:4000,900-930:8,1000-1030:4000,1100-1130:8,1200-1230:4000,1300-1330:8,1400-1430:4000,1500-1530:8,1600-1630:4000,1700-1730:8,1800-1830:4000,1900-1930:8,2000-2030:4000,2100-2130:8,2200-2230:4000,2300-2330:8,2400-2430:4000,2500-2530:8,2600-2630:4000,2700-2730:8,2800-2830:4000,2900-2930:8,3000-3030:4000,3100-3130:8,3200-3230:4000,3300-3330:8,3400-3430:4000,3500-3530:8,3600-3630:4000,3700-3730:8,3800-3830:4000,3900-3930:8,4000-4030:4000,4100-4130:8,4200-4230:4000,4300-4330:8,4400-4430:4000,4500-4530:8,4600-4630:4000,4700-4730:8,4800-4830:4000,4900-4930:8,5000-5030:4000,5100-5130:8,5200-5230:4000,5300-5330:8,5400-5430:4000,5500-5530:8,5600-5630:4000,5700-5730:8,5800-5830:4000,5900-5930:8'
Stage 'inputprobe2' @('test','PCSA00068') @{ TEST_FRAMES='6000'; TIMEOUT='900'; SHOT_EVERY='200'; TEST_INPUT=$in; EXTRA_ENV='RECOMP_LOG_CTRL=1' }
Write-Host 'done. Tell Claude: probe2 ready.'
