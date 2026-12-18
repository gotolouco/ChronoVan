# Phase 2 job (2026-12-17, effects that build up around Sly): replays Chief's recorded session out\recordings\play_20261217_014612
# (RECOMP_INPUT_PLAY, from the save copy kept with it) once per line of tools\fx_replay.txt, "tag|build|switches|clock", up to
# present 12150, where the captures show yellow faceted shards bursting around Sly (11880-12120). clock "paced" plays in real time like
# the session (D57: a fixed clock did not follow a recorded session); "fixed" uses RECOMP_CLOCK=fixed. switches: a comma list of fragment
# programs to drop (RECOMP_GPU_SKIP_FPROG, diag build) or KEY=VALUE environment. Shots every 30 from present 11700 to
# out\shots\fxr_<tag>. The play build goes back into the library at the end. Run by tools\runner.ps1 (D19). Diagnostic only.
$ErrorActionPreference = 'Continue'
. (Join-Path $PSScriptRoot 'lib\common.ps1')
$Root = Assert-Project
$Title = $script:Cfg.TitleId
$env:TARGET = ''
$env:ATIV_DUMP = $script:P.Library
[Threading.Thread]::CurrentThread.CurrentCulture = [Globalization.CultureInfo]::InvariantCulture
$rec = Join-Path $Root 'out\recordings\play_20261217_014612'
$saveDir = Join-Path $rec 'savedata0'
$inp = Join-Path $rec 'input.txt'
if (-not (Test-Path $inp) -or -not (Test-Path $saveDir)) { Write-Error "missing recording in $rec"; exit 2 }
$lines = @(Get-Content (Join-Path $Root 'tools\fx_replay.txt') -ErrorAction Stop | Where-Object { $_ -match '\S' -and $_ -notmatch '^\s*#' })
$tw = Join-Path $script:P.RecompDir 'test_win'
$worst = 0
foreach ($ln in $lines) {
  $f4 = $ln.Split('|'); $tag = $f4[0].Trim(); $bld = ''; $sw = ''; $clk = 'paced'
  if ($f4.Count -gt 1) { $bld = $f4[1].Trim() }
  if ($f4.Count -gt 2) { $sw = $f4[2].Trim() }
  if ($f4.Count -gt 3) { $clk = $f4[3].Trim() }
  if ($tag -notmatch '^[A-Za-z0-9_]+$' -or $bld -notmatch '^[A-Za-z0-9_]+$' -or $sw -notmatch '^[A-Za-z0-9_=,:.\- ]*$' -or @('paced', 'fixed') -notcontains $clk) { Write-Error "bad fx_replay line: $ln"; exit 2 }
  Use-Build $bld
  Set-GamePack
  $e = "RECOMP_LOG_CTRL=0 RECOMP_INPUT_PLAY=$inp RECOMP_SHOT_FROM=11700 RECOMP_GPU_STATS=1"
  if ($clk -eq 'fixed') { $e += ' RECOMP_CLOCK=fixed' }
  if ($sw -match '=') { $e += " $sw" } elseif ($sw -ne '') { $e += " RECOMP_GPU_SKIP_FPROG=$sw" }
  Get-ChildItem $tw -Filter 'shot_*.ppm' -ErrorAction SilentlyContinue | Remove-Item -Force -ErrorAction SilentlyContinue
  Write-Host "variant $tag build=$bld switches=[$sw] clock=$clk"
  $rc = 0
  try { Invoke-Stage -Name "fxr_$tag" -StageArgs @('test', $Title) -Env @{ TEST_FRAMES = '12150'; TIMEOUT = '900'; SHOT_EVERY = '30'; TEST_SAVES = $saveDir; EXTRA_ENV = $e } }
  catch { Write-Warning $_.Exception.Message; if ($_.Exception.Message -match 'exit (-?\d+)') { $rc = [int]$Matches[1] } else { $rc = 1 } }
  if ($rc -gt $worst) { $worst = $rc }
  $out = Join-Path $Root "out\shots\fxr_$tag"
  New-Item -ItemType Directory -Force $out | Out-Null
  Get-ChildItem $tw -Filter 'shot_*.ppm' -ErrorAction SilentlyContinue | ForEach-Object { Copy-Item $_.FullName (Join-Path $out $_.Name) -Force }
  Copy-Item (Join-Path $tw 'test.log') (Join-Path $out 'test.log') -Force -ErrorAction SilentlyContinue
}
$play = @((Get-Content $script:P.BuildsFile -Raw | ConvertFrom-Json).builds | Where-Object { $_.status -eq 'play' })[0].name
Use-Build $play
Set-GamePack
Write-Host "done. fx replay finished, worst exit=$worst; library back on $play"
exit $worst
