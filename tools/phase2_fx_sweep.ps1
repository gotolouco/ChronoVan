# Phase 2 job (goal of 2026-12-17: effects that build up on jumps, near enemies, on coins): one run per line of tools\fx_sweep.txt,
# "tag|build|switches", on the save out\saves\bug_slot12 (data0003.bin, Chief's session manual_20261217_003302, 00:39). switches is a
# comma list of fragment programs to drop (RECOMP_GPU_SKIP_FPROG, diag build only) or, if it holds '=', extra game environment; empty =
# control. Input: the Load Game route, then from 2000 a walk (left stick) with a jump (CROSS) every 120 frames to 2700, so the jump
# effects build up. Fixed clock, unpaced from 1900. Shots every 50 from frame 1950 kept in out\shots\fx_<tag>. The play build goes back
# into the library at the end. Run by tools\runner.ps1 (D19). Diagnostic only: no runtime source change.
$ErrorActionPreference = 'Continue'
. (Join-Path $PSScriptRoot 'lib\common.ps1')
$Root = Assert-Project
$Title = $script:Cfg.TitleId
$env:TARGET = ''
$env:ATIV_DUMP = $script:P.Library
[Threading.Thread]::CurrentThread.CurrentCulture = [Globalization.CultureInfo]::InvariantCulture
$saveDir = Join-Path $script:P.SaveDir 'bug_slot12'
if (-not (Test-Path (Join-Path $saveDir 'data0003.bin'))) { Write-Error "missing $saveDir"; exit 2 }
$lines = @(Get-Content (Join-Path $Root 'tools\fx_sweep.txt') -ErrorAction Stop | Where-Object { $_ -match '\S' -and $_ -notmatch '^\s*#' })
$parts = @('700-730:8', '800-830:8', '1000-1010:40', '1100-1110:4000', '1400-1410:4000', '1700-1710:4000')
for ($f = 2000; $f -lt 2700; $f += 120) { $parts += ('{0}-{1}:4000' -f $f, ($f + 8)) }
$in = $parts -join ','
$sticks = '2000-2300:128,0,128,128;2300-2450:255,0,128,128;2450-2700:128,0,128,128'
$tw = Join-Path $script:P.RecompDir 'test_win'
$worst = 0
foreach ($ln in $lines) {
  $f3 = $ln.Split('|'); $tag = $f3[0].Trim(); $bld = ''; $sw = ''
  if ($f3.Count -gt 1) { $bld = $f3[1].Trim() }
  if ($f3.Count -gt 2) { $sw = $f3[2].Trim() }
  if ($tag -notmatch '^[A-Za-z0-9_]+$' -or $bld -notmatch '^[A-Za-z0-9_]+$' -or $sw -notmatch '^[A-Za-z0-9_=,:.\- ]*$') { Write-Error "bad fx_sweep line: $ln"; exit 2 }
  Use-Build $bld
  Set-GamePack
  $e = "RECOMP_LOG_CTRL=0 RECOMP_CLOCK=fixed RECOMP_UNPACED=1900 RECOMP_GPU_STATS=1 RECOMP_INPUT_STICKS=$sticks"
  if ($sw -match '=') { $e += " $sw" } elseif ($sw -ne '') { $e += " RECOMP_GPU_SKIP_FPROG=$sw" }
  Get-ChildItem $tw -Filter 'shot_*.ppm' -ErrorAction SilentlyContinue | Remove-Item -Force -ErrorAction SilentlyContinue
  Write-Host "variant $tag build=$bld switches=[$sw]"
  $rc = 0
  try { Invoke-Stage -Name "fx_$tag" -StageArgs @('test', $Title) -Env @{ TEST_FRAMES = '2700'; TIMEOUT = '900'; SHOT_EVERY = '50'; TEST_INPUT = $in; TEST_SAVES = $saveDir; EXTRA_ENV = $e } }
  catch { Write-Warning $_.Exception.Message; if ($_.Exception.Message -match 'exit (-?\d+)') { $rc = [int]$Matches[1] } else { $rc = 1 } }
  if ($rc -gt $worst) { $worst = $rc }
  $out = Join-Path $Root "out\shots\fx_$tag"
  New-Item -ItemType Directory -Force $out | Out-Null
  Get-ChildItem $tw -Filter 'shot_*.ppm' -ErrorAction SilentlyContinue | Where-Object { [int]($_.BaseName -replace '\D', '') -ge 1950 } | ForEach-Object { Copy-Item $_.FullName (Join-Path $out $_.Name) -Force }
  Copy-Item (Join-Path $tw 'test.log') (Join-Path $out 'test.log') -Force -ErrorAction SilentlyContinue
}
$play = @((Get-Content $script:P.BuildsFile -Raw | ConvertFrom-Json).builds | Where-Object { $_.status -eq 'play' })[0].name
Use-Build $play
Set-GamePack
Write-Host "done. fx sweep finished, worst exit=$worst; library back on $play"
exit $worst
