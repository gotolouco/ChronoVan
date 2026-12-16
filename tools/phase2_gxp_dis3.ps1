# Phase 2 job (D57): disassemble the depth-reading light-volume programs of the rooftop frame (10ae5fc0 with 10ae55e0, 10adbaf0 with 10adb6a0) with the usse_dis.exe built by phase2_gxp_dis.ps1 (out\gxp, D49): fragment program 10ad6ad0 and vertex program 10ad6660. Reads only the .gxp files already dumped. Output is plain ASCII in out\gxp\<name>.dis3.txt.
$ErrorActionPreference = 'Continue'
$Root = Split-Path -Parent $PSScriptRoot
$gx = Join-Path $Root 'out\gxp'
$exe = Join-Path $gx 'usse_dis.exe'
if (-not (Test-Path $exe)) { Write-Error "missing $exe (run phase2_gxp_dis.ps1 first)"; exit 2 }
foreach ($a in '10ae5fc0', '10ae55e0', '10adbaf0', '10adb6a0') {
  $f = Join-Path $gx "$a.gxp"
  if (Test-Path $f) {
    $out = & $exe $f 2>&1 | ForEach-Object { "$_" }
    [IO.File]::WriteAllText((Join-Path $gx "$a.dis3.txt"), (($out -join "`r`n") + "`r`n"), (New-Object System.Text.UTF8Encoding($false)))
    Write-Host "$a disassembled, $(@($out).Count) lines"
  } else { Write-Host "$a.gxp missing" }
}
Write-Host 'done. gxp dis3 finished'
exit 0
