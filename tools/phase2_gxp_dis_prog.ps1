# Disassemble shader programs already dumped as out\gxp\<address>.gxp, with the usse_dis.exe that phase2_gxp_dis.ps1 builds (D49).
# Replaces phase2_gxp_dis2/3/4.ps1 (D55, D57, D62), which differed only in the addresses. Reads only the dumped files; output is
# out\gxp\<address>.<Tag>.txt, plain ASCII. Parameters are not passed by tools\runner.ps1: run it by hand.
#   powershell -ExecutionPolicy Bypass -File tools\phase2_gxp_dis_prog.ps1 -Fprog 10ae0bb0 -Vprog 10ae0830 -Tag dis4
param([string[]]$Fprog = @(), [string[]]$Vprog = @(), [string]$Tag = 'prog')
$ErrorActionPreference = 'Continue'
. (Join-Path $PSScriptRoot 'lib\common.ps1')
$Root = Assert-Project
$addrs = @(@($Fprog) + @($Vprog) | ForEach-Object { "$_".Split(',') } | ForEach-Object { $_.Trim().ToLower() } | Where-Object { $_ -ne '' })
if ($addrs.Count -eq 0) { Write-Error 'give at least one address: -Fprog <hex> and/or -Vprog <hex> (comma lists work too)'; exit 2 }
foreach ($a in $addrs) { if ($a -notmatch '^[0-9a-f]{8}$') { Write-Error "not an 8-digit hex program address: $a"; exit 2 } }
if ($Tag -notmatch '^[A-Za-z0-9_]+$') { Write-Error "bad -Tag (letters, digits, _): $Tag"; exit 2 }
$gx = Join-Path $Root 'out\gxp'
$exe = Join-Path $gx 'usse_dis.exe'
if (-not (Test-Path $exe)) { Write-Error "missing $exe (run phase2_gxp_dis.ps1 first)"; exit 2 }
$utf8 = New-Object System.Text.UTF8Encoding($false)
$missing = 0
foreach ($a in $addrs) {
  $f = Join-Path $gx "$a.gxp"
  if (Test-Path $f) {
    $out = @(& $exe $f 2>&1 | ForEach-Object { "$_" })
    [IO.File]::WriteAllText((Join-Path $gx "$a.$Tag.txt"), (($out -join "`r`n") + "`r`n"), $utf8)
    Write-Host "$a disassembled, $($out.Count) lines -> $a.$Tag.txt"
  } else { Write-Host "$a.gxp missing"; $missing++ }
}
Write-Host "done. gxp dis ($Tag) finished, $missing missing"
exit 0
