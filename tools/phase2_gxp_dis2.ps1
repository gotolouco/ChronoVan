# Phase 2 job (D55): disassemble the cone programs of the rooftop frame with the usse_dis.exe built by phase2_gxp_dis.ps1 (out\gxp, D49): fragment program 10ad6ad0 and vertex program 10ad6660. Reads only the .gxp files already dumped. Output is plain ASCII in out\gxp\<name>.dis2.txt.
$ErrorActionPreference = 'Continue'
$Root = Split-Path -Parent $PSScriptRoot
$gx = Join-Path $Root 'out\gxp'
$exe = Join-Path $gx 'usse_dis.exe'
if (-not (Test-Path $exe)) { Write-Error "missing $exe (run phase2_gxp_dis.ps1 first)"; exit 2 }
foreach ($a in '10ad6ad0', '10ad6660') {
  $f = Join-Path $gx "$a.gxp"
  if (Test-Path $f) {
    $out = & $exe $f 2>&1 | ForEach-Object { "$_" }
    [IO.File]::WriteAllText((Join-Path $gx "$a.dis2.txt"), (($out -join "`r`n") + "`r`n"), (New-Object System.Text.UTF8Encoding($false)))
    Write-Host "$a disassembled, $(@($out).Count) lines"
  } else { Write-Host "$a.gxp missing" }
}
Write-Host 'done. gxp dis2 finished'
exit 0
