# Self-check of Repair-VenvHome (tools\lib\common.ps1): a venv after the ChronoVan folder was moved. Works in %TEMP% only.
#   powershell -ExecutionPolicy Bypass -File tools\selftest_venv_home.ps1
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'lib\common.ps1')
$utf8 = New-Object System.Text.UTF8Encoding($false)
$tmp = Join-Path $env:TEMP ('chronovan_venv_' + [Guid]::NewGuid().ToString('N'))
$venvDir = Join-Path $tmp 'venv'
$oldDir = Join-Path $tmp 'old'
$newDir = Join-Path $tmp ('new $1 ' + [char]0xE9)   # a "$" and an accent must survive (no literal: 5.1 reads this file as ANSI)
$goneDir = Join-Path $tmp 'gone'
$venvIni = Join-Path $venvDir 'pyvenv.cfg'
$script:bad = 0

function Get-Ini([string]$Dir) { "home = $Dir`r`ninclude-system-site-packages = true`r`nversion = 3.13.0`r`n" }
# writes a pyvenv.cfg with home = Before, repairs it with PythonDir, compares the bytes (a BOM would show) with home = After
function Test-Case([string]$What, [string]$Before, [string]$PythonDir, [string]$After) {
  [IO.File]::WriteAllText($venvIni, (Get-Ini $Before), $utf8)
  Repair-VenvHome -VenvDir $venvDir -PythonDir $PythonDir
  $got = [Convert]::ToBase64String([IO.File]::ReadAllBytes($venvIni))
  $want = [Convert]::ToBase64String($utf8.GetBytes((Get-Ini $After)))
  if ($got -ceq $want) { Write-Host "ok    $What" } else { $script:bad++; Write-Host "FAIL  $What" }
}

try {
  foreach ($d in $venvDir, $oldDir, $newDir) { $null = [IO.Directory]::CreateDirectory($d) }
  [IO.File]::WriteAllText((Join-Path $oldDir 'python.exe'), '')
  [IO.File]::WriteAllText((Join-Path $newDir 'python.exe'), '')
  Test-Case 'home still there: untouched' $oldDir $newDir $oldDir
  Test-Case 'folder moved: home repointed' $goneDir $newDir $newDir
  Test-Case 'old drive gone: home repointed' 'Q:\no\such\python' $newDir $newDir
  Test-Case 'no bundled Python: untouched' $goneDir $goneDir $goneDir
} finally {
  if (Test-Path -LiteralPath $tmp) { Remove-Item -LiteralPath $tmp -Recurse -Force }
}
Write-Host "$script:bad failed"
if ($script:bad -gt 0) { exit 1 } else { exit 0 }
