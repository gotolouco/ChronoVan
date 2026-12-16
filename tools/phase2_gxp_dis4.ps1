# Phase 2 job (D62): disassemble the menu ray programs (fragment 10ae0bb0 with vertex 10ae0830, sprite 10ad6ad0 already done) with the usse_dis.exe built by phase2_gxp_dis.ps1 (out\gxp, D49). Reads only the .gxp files already dumped. Output is plain ASCII in out\gxp\<name>.dis4.txt.
$ErrorActionPreference = 'Continue'
$Root = Split-Path -Parent $PSScriptRoot
$gx = Join-Path $Root 'out\gxp'
$exe = Join-Path $gx 'usse_dis.exe'
if (-not (Test-Path $exe)) { Write-Error "missing $exe (run phase2_gxp_dis.ps1 first)"; exit 2 }
foreach ($a in '10ae0bb0', '10ae0830') {
  $f = Join-Path $gx "$a.gxp"
  if (Test-Path $f) {
    $out = & $exe $f 2>&1 | ForEach-Object { "$_" }
    [IO.File]::WriteAllText((Join-Path $gx "$a.dis4.txt"), (($out -join "`r`n") + "`r`n"), (New-Object System.Text.UTF8Encoding($false)))
    Write-Host "$a disassembled, $(@($out).Count) lines"
  } else { Write-Host "$a.gxp missing" }
}
Write-Host 'done. gxp dis4 finished'
exit 0
