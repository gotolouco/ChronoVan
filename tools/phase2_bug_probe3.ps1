# Phase 2 job (D59): as phase2_bug_probe2.ps1, plus the token SYNTH=1 in line 3 of tools\bug_probe.txt, which replays out\recordings\synth_laser\input_<tag>.txt (the load route followed by the recorded walk of Chief's first session from present 15300, shifted onto the load end of the saved game) with RECOMP_INPUT_PLAY, to reach the laser scene without any manual play. Run by tools\runner.ps1 (D19).
$ErrorActionPreference = 'Continue'
$Root = Split-Path -Parent $PSScriptRoot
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
$cfg = @(Get-Content (Join-Path $Root 'tools\bug_probe.txt') -ErrorAction Stop)
if ($cfg.Count -lt 6) { Write-Error 'tools\bug_probe.txt needs 6 lines'; exit 2 }
$slot = $cfg[0].Trim(); $tag = $cfg[1].Trim(); $envx = $cfg[2].Trim(); $frames = $cfg[3].Trim(); $inx = $cfg[4].Trim(); $every = $cfg[5].Trim()
if ($slot -notmatch '^[2-8]:\d{1,2}$' -or $tag -notmatch '^[A-Za-z0-9_]+$' -or $frames -notmatch '^\d{3,5}$' -or $every -notmatch '^\d{1,4}$') { Write-Error "bad bug_probe.txt values: $slot $tag $frames $every"; exit 2 }
if ($envx -notmatch '^[A-Za-z0-9_=,:;.\- ]*$') { Write-Error "bad env text: $envx"; exit 2 }
if ($inx -notmatch '^[0-9a-fA-F:,\-]*$') { Write-Error "bad input text: $inx"; exit 2 }
$parts = @('700-730:8', '800-830:8', '1000-1010:40', '1100-1110:4000', '1400-1410:4000', '1700-1710:4000')
if ($inx -ne '') { $parts += $inx }
$in = $parts -join ','
$sp = $slot.Split(':'); $dslot = [int]$sp[0]
$saveDir = Join-Path $Root ("out\saves\bug_slot" + $sp[1])
if (-not (Test-Path (Join-Path $saveDir ("data{0:D4}.bin" -f $dslot)))) { Write-Error "missing $saveDir"; exit 2 }
$TW = Join-Path $Dst 'test_win'
$play = ''
if ($envx -match 'SYNTH=1') { $envx = ($envx -replace 'SYNTH=1', '').Trim(); $play = ' RECOMP_INPUT_PLAY=' + (Join-Path $Root ("out\recordings\synth_laser\input_$tag.txt")) }
$e = ('RECOMP_LOG_CTRL=0 RECOMP_CLOCK=fixed ' + $envx + $play).Trim()
Write-Host "slot=$slot tag=$tag env=$e frames=$frames input=$inx every=$every"
Stage "bug_$tag" @('test','PCSA00068') @{ TEST_FRAMES=$frames; TIMEOUT='1700'; SHOT_EVERY=$every; TEST_INPUT=$in; TEST_SAVES=$saveDir; EXTRA_ENV=$e }
$rc = $script:LastRc
$out = Join-Path $Root "out\shots\bug_$tag"
New-Item -ItemType Directory -Force $out | Out-Null
Get-ChildItem $TW -Filter 'shot_*.ppm' | ForEach-Object { Copy-Item $_.FullName (Join-Path $out $_.Name) -Force }
Get-ChildItem $TW -Filter 'dump_*_0?_*' -ErrorAction SilentlyContinue | ForEach-Object { Copy-Item $_.FullName (Join-Path $out $_.Name) -Force }
Copy-Item (Join-Path $TW 'test.log') (Join-Path $out 'test.log') -Force -ErrorAction SilentlyContinue
Write-Host "shots for $tag copied to $out"
Write-Host "done. bug probe finished, exit=$rc"
exit $rc
