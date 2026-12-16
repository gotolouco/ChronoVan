# Phase 2 job (D49): disassemble the fragment program 10ba9a70 and its stencil-marking partner 10ad9620 (with their vertex programs 10ba95c0 and 10ad9210) of the rooftop draws. Step 1 runs out\PCSA00068_diag on the slot 8 save for 1300 frames with RECOMP_DUMP_GXP=<out\gxp>, which writes every registered shader program as <address>.gxp; step 2 compiles runtime\debug\usse_dis.c with the project's llvm-mingw clang into out\gxp\usse_dis.exe (first try: log in out\gxp\compile.log); step 3 disassembles the four programs into out\gxp\<address>.dis.txt. Changes no runtime source and no existing build. Run by tools\runner.ps1 (D19).
$ErrorActionPreference = 'Continue'
$Root = Split-Path -Parent $PSScriptRoot
$Nativ = Join-Path $Root 'tools\nativ'
$Lib  = Join-Path $env:LOCALAPPDATA 'ProjectNativ\Nativ\library'
$Py = @((Join-Path $Nativ '.venv\Scripts\python.exe'), (Join-Path $Root '.venv\Scripts\python.exe')) | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $Py) { Write-Error 'no .venv python found under tools\nativ or the project root'; exit 2 }
$Dst = Join-Path $Lib 'decrypted\PCSA00068\recomp'
$Src = Join-Path $Root 'out\PCSA00068_diag'
if (-not (Test-Path $Src)) { Write-Error "missing $Src"; exit 2 }
New-Item -ItemType Directory -Force $Dst | Out-Null
Get-ChildItem $Src -File | ForEach-Object { Copy-Item $_.FullName (Join-Path $Dst $_.Name) -Force }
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
  Write-Host "$name exit=$rc $([int]((Get-Date) - $t0).TotalSeconds)s -> $log"
}
$script:LastRc = 0
$gx = Join-Path $Root 'out\gxp'
New-Item -ItemType Directory -Force $gx | Out-Null
$saveDir = Join-Path $Root 'out\saves\bug_slot8'
if (-not (Test-Path (Join-Path $saveDir 'data0008.bin'))) { Write-Error "missing $saveDir"; exit 2 }
$in = '700-730:8,800-830:8,1000-1010:40,1100-1110:4000,1400-1410:4000,1700-1710:4000'
$gxf = $gx.Replace('\','/')
Stage 'gxp_dump' @('test','PCSA00068') @{ TEST_FRAMES='1300'; TIMEOUT='600'; SHOT_EVERY='1300'; TEST_INPUT=$in; TEST_SAVES=$saveDir; EXTRA_ENV="RECOMP_LOG_CTRL=0 RECOMP_CLOCK=fixed RECOMP_DUMP_GXP=$gxf" }
Write-Host ("gxp files: " + @(Get-ChildItem $gx -Filter '*.gxp').Count)
$clang = Join-Path $Nativ 'toolchain\llvm-mingw\bin\clang.exe'
$rt = Join-Path $Nativ 'runtime'
$exe = Join-Path $gx 'usse_dis.exe'
$cl = Join-Path $gx 'compile.log'
$inc = @('core','gfx','audio','media','input','net','ui','platform','debug','..\recompiler','..') | ForEach-Object { '-I' + (Join-Path $rt $_) }
& $clang -O1 -std=gnu11 -w @inc (Join-Path $rt 'debug\usse_dis.c') (Join-Path $rt 'gfx\usse.c') -o $exe -lm *> $cl
Write-Host "compile exit=$LASTEXITCODE (log $cl)"
if (Test-Path $exe) {
  foreach ($a in '10ba9a70','10ad9620','10ba95c0','10ad9210') {
    $f = Join-Path $gx "$a.gxp"
    if (Test-Path $f) { & $exe $f *> (Join-Path $gx "$a.dis.txt"); Write-Host "$a disassembled exit=$LASTEXITCODE" } else { Write-Host "$a.gxp missing" }
  }
}
Write-Host 'done. gxp dis finished'
exit 0
