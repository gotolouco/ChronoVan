# Phase 2 job (D62): runs the diag build with no save and no input, to look at the main menu (the title screen with its rays), which does not depend on a replay. tools\menu_probe.txt has 5 lines: tag, extra game env (K=V K=V), frames, shot every, TEST_INPUT text (may be empty). Output out\shots\menu_<tag> (shots, test.log, dump_*_0?_* files). Run by tools\runner.ps1 (D19).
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
$cfg = @(Get-Content (Join-Path $Root 'tools\menu_probe.txt') -ErrorAction Stop)
if ($cfg.Count -lt 5) { Write-Error 'tools\menu_probe.txt needs 5 lines'; exit 2 }
$tag = $cfg[0].Trim(); $envx = $cfg[1].Trim(); $frames = $cfg[2].Trim(); $every = $cfg[3].Trim(); $inx = $cfg[4].Trim()
if ($tag -notmatch '^[A-Za-z0-9_]+$' -or $frames -notmatch '^\d{3,5}$' -or $every -notmatch '^\d{1,4}$') { Write-Error "bad menu_probe.txt values: $tag $frames $every"; exit 2 }
if ($envx -notmatch '^[A-Za-z0-9_=,:;.\- ]*$') { Write-Error "bad env text: $envx"; exit 2 }
if ($inx -notmatch '^[0-9a-fA-F:,\-]*$') { Write-Error "bad input text: $inx"; exit 2 }
$TW = Join-Path $Dst 'test_win'
$e = ('RECOMP_LOG_CTRL=0 RECOMP_CLOCK=fixed ' + $envx).Trim()
$vars = @{ TEST_FRAMES=$frames; TIMEOUT='1700'; SHOT_EVERY=$every; EXTRA_ENV=$e }
if ($inx -ne '') { $vars['TEST_INPUT'] = $inx }
Write-Host "tag=$tag env=$e frames=$frames every=$every input=$inx"
Stage "menu_$tag" @('test','PCSA00068') $vars
$rc = $script:LastRc
$out = Join-Path $Root "out\shots\menu_$tag"
New-Item -ItemType Directory -Force $out | Out-Null
Get-ChildItem $TW -Filter 'shot_*.ppm' | ForEach-Object { Copy-Item $_.FullName (Join-Path $out $_.Name) -Force }
Get-ChildItem $TW -Filter 'dump_iso_*' -ErrorAction SilentlyContinue | ForEach-Object { Copy-Item $_.FullName (Join-Path $out $_.Name) -Force }
Get-ChildItem $TW -Filter 'dump_cone_*' -ErrorAction SilentlyContinue | ForEach-Object { Copy-Item $_.FullName (Join-Path $out $_.Name) -Force }
Copy-Item (Join-Path $TW 'test.log') (Join-Path $out 'test.log') -Force -ErrorAction SilentlyContinue
Write-Host "done. menu probe finished, exit=$rc"
exit $rc
