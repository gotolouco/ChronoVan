# Phase 2 input probe 3: the same inputs for 20000 frames (about 11 minutes) to get through the prologue movies and reach the first level.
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
# Same as probe 2 but 20000 frames; a picture every 500 frames. Look for Levels\... files opened in the game log to know gameplay began.
$in = '400-440:8,480-520:2000,700-730:8,800-830:4000,900-930:8,1000-1030:4000,1100-1130:8,1200-1230:4000,1300-1330:8,1400-1430:4000,1500-1530:8,1600-1630:4000,1700-1730:8,1800-1830:4000,1900-1930:8,2000-2030:4000,2100-2130:8,2200-2230:4000,2300-2330:8,2400-2430:4000,2500-2530:8,2600-2630:4000,2700-2730:8,2800-2830:4000,2900-2930:8,3000-3030:4000,3100-3130:8,3200-3230:4000,3300-3330:8,3400-3430:4000,3500-3530:8,3600-3630:4000,3700-3730:8,3800-3830:4000,3900-3930:8,4000-4030:4000,4100-4130:8,4200-4230:4000,4300-4330:8,4400-4430:4000,4500-4530:8,4600-4630:4000,4700-4730:8,4800-4830:4000,4900-4930:8,5000-5030:4000,5100-5130:8,5200-5230:4000,5300-5330:8,5400-5430:4000,5500-5530:8,5600-5630:4000,5700-5730:8,5800-5830:4000,5900-5930:8,6000-6030:4000,6100-6130:8,6200-6230:4000,6300-6330:8,6400-6430:4000,6500-6530:8,6600-6630:4000,6700-6730:8,6800-6830:4000,6900-6930:8,7000-7030:4000,7100-7130:8,7200-7230:4000,7300-7330:8,7400-7430:4000,7500-7530:8,7600-7630:4000,7700-7730:8,7800-7830:4000,7900-7930:8,8000-8030:4000,8100-8130:8,8200-8230:4000,8300-8330:8,8400-8430:4000,8500-8530:8,8600-8630:4000,8700-8730:8,8800-8830:4000,8900-8930:8,9000-9030:4000,9100-9130:8,9200-9230:4000,9300-9330:8,9400-9430:4000,9500-9530:8,9600-9630:4000,9700-9730:8,9800-9830:4000,9900-9930:8,10000-10030:4000,10100-10130:8,10200-10230:4000,10300-10330:8,10400-10430:4000,10500-10530:8,10600-10630:4000,10700-10730:8,10800-10830:4000,10900-10930:8,11000-11030:4000,11100-11130:8,11200-11230:4000,11300-11330:8,11400-11430:4000,11500-11530:8,11600-11630:4000,11700-11730:8,11800-11830:4000,11900-11930:8,12000-12030:4000,12100-12130:8,12200-12230:4000,12300-12330:8,12400-12430:4000,12500-12530:8,12600-12630:4000,12700-12730:8,12800-12830:4000,12900-12930:8,13000-13030:4000,13100-13130:8,13200-13230:4000,13300-13330:8,13400-13430:4000,13500-13530:8,13600-13630:4000,13700-13730:8,13800-13830:4000,13900-13930:8,14000-14030:4000,14100-14130:8,14200-14230:4000,14300-14330:8,14400-14430:4000,14500-14530:8,14600-14630:4000,14700-14730:8,14800-14830:4000,14900-14930:8,15000-15030:4000,15100-15130:8,15200-15230:4000,15300-15330:8,15400-15430:4000,15500-15530:8,15600-15630:4000,15700-15730:8,15800-15830:4000,15900-15930:8,16000-16030:4000,16100-16130:8,16200-16230:4000,16300-16330:8,16400-16430:4000,16500-16530:8,16600-16630:4000,16700-16730:8,16800-16830:4000,16900-16930:8,17000-17030:4000,17100-17130:8,17200-17230:4000,17300-17330:8,17400-17430:4000,17500-17530:8,17600-17630:4000,17700-17730:8,17800-17830:4000,17900-17930:8,18000-18030:4000,18100-18130:8,18200-18230:4000,18300-18330:8,18400-18430:4000,18500-18530:8,18600-18630:4000,18700-18730:8,18800-18830:4000,18900-18930:8,19000-19030:4000,19100-19130:8,19200-19230:4000,19300-19330:8,19400-19430:4000,19500-19530:8,19600-19630:4000,19700-19730:8,19800-19830:4000,19900-19930:8'
Stage 'inputprobe3' @('test','PCSA00068') @{ TEST_FRAMES='20000'; TIMEOUT='1500'; SHOT_EVERY='500'; TEST_INPUT=$in; EXTRA_ENV='RECOMP_LOG_CTRL=0' }
Write-Host 'done. Tell Claude: probe3 ready.'
