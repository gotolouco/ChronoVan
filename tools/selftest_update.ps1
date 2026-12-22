# Self-check of tools\update.ps1 on fake installs in %TEMP%: no network, no launcher start, nothing real is touched.
#   powershell -ExecutionPolicy Bypass -File tools\selftest_update.ps1
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
Add-Type -AssemblyName System.IO.Compression.FileSystem
$updater = Join-Path $PSScriptRoot 'update.ps1'
$utf8 = New-Object System.Text.UTF8Encoding($false)
$tmp = Join-Path $env:TEMP ('chronovan_update_' + [Guid]::NewGuid().ToString('N'))
$script:bad = 0
$script:n = 0

function Check([string]$What, [bool]$Ok) {
  if ($Ok) { Write-Host "ok    $What" } else { $script:bad++; Write-Host "FAIL  $What" }
}
function Put([string]$Dir, [string]$Rel, [string]$Text) {
  $f = Join-Path $Dir $Rel.Replace('/', '\')
  $null = [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($f))
  [IO.File]::WriteAllText($f, $Text, $utf8)
}
function Get-Text([string]$Dir, [string]$Rel) {
  $f = Join-Path $Dir $Rel.Replace('/', '\')
  if ([IO.File]::Exists($f)) { return [IO.File]::ReadAllText($f) }
  return $null
}
function Write-Manifest([string]$Dir, [string]$Version, [hashtable]$Files) {
  $list = @($Files.Keys | ForEach-Object { @{ path = $_; sha256 = (Get-FileHash -LiteralPath (Join-Path $Dir $_.Replace('/', '\')) -Algorithm SHA256).Hash } })
  Put $Dir 'manifest.json' (@{ version = $Version; files = $list } | ConvertTo-Json -Depth 4)
}

$v1 = @{ 'ChronoVan.exe' = 'exe1'; 'SDL3.dll' = 'dll'; 'tools/update.ps1' = 'u1'; 'tools/nativ.lock' = "Commit=aaa`nNativRelease=r1`n"
         'overrides/T/pack.toml' = 'pack1'; 'docs/gone.md' = 'gone'; 'README.md' = 'one'; '.chronovan' = '' }
$v2 = @{ 'ChronoVan.exe' = 'exe2'; 'SDL3.dll' = 'dll'; 'tools/update.ps1' = 'u2'; 'tools/nativ.lock' = "Commit=aaa`nNativRelease=r1`n"
         'overrides/T/pack.toml' = 'pack2'; 'docs/new.md' = 'new'; 'README.md' = 'two'; '.chronovan' = '' }
$mine = @('tools/nativ/x', 'tools/git/x', 'out/saves/x', 'logs/x', 'pkg/x', 'firmware/x', 'my notes.txt')

function New-Install {
  $script:n++
  $dir = Join-Path $tmp "install$script:n"
  foreach ($k in $v1.Keys) { Put $dir $k $v1[$k] }
  foreach ($k in $mine) { Put $dir $k 'mine' }
  Write-Manifest $dir 'v1.0' $v1
  return $dir
}
# a release zip with its .sha256; Extra changes the folder before (-Late: after) the manifest is written
function New-Zip([string]$Version, [hashtable]$Files, [scriptblock]$Extra = $null, [switch]$Late) {
  $script:n++
  $src = Join-Path $tmp "src$script:n"
  foreach ($k in $Files.Keys) { Put $src $k $Files[$k] }
  if ($Extra -and -not $Late) { & $Extra $src }
  Write-Manifest $src $Version $Files
  if ($Extra -and $Late) { & $Extra $src }
  $zip = Join-Path $tmp "r$script:n.zip"
  [IO.Compression.ZipFile]::CreateFromDirectory($src, $zip)
  [IO.File]::WriteAllText("$zip.sha256", (Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash)
  return $zip
}
function Invoke-Updater([string]$Install, [string[]]$More) {
  $old = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
  try {
    $script:out = & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $updater -Root $Install -DataDir "$Install.data" -NoRelaunch @More 2>&1 | Out-String
    return $LASTEXITCODE
  } finally { $ErrorActionPreference = $old }
}
function Test-Untouched([string]$Install) {
  foreach ($k in $v1.Keys) { if ((Get-Text $Install $k) -cne $v1[$k]) { return $false } }
  return ((Get-Text $Install 'docs/new.md') -eq $null) -and -not (Test-Path -LiteralPath (Join-Path $Install 'logs\build_stale'))
}
function Test-Mine([string]$Install) {
  foreach ($k in $mine) { if ((Get-Text $Install $k) -cne 'mine') { return $false } }
  return $true
}

try {
  $good = New-Zip 'v1.1' $v2

  $i = New-Install
  $rc = Invoke-Updater $i @('-Apply', '-FromLocalZip', $good)
  Check 'apply: exit 0' ($rc -eq 0)
  if ($rc -ne 0) { Write-Host $script:out }
  Check 'apply: replaced, added, removed' ((Get-Text $i 'ChronoVan.exe') -eq 'exe2' -and (Get-Text $i 'docs/new.md') -eq 'new' -and (Get-Text $i 'docs/gone.md') -eq $null)
  Check 'apply: old exe kept as .old, rebuild marked' ((Get-Text $i 'ChronoVan.exe.old') -eq 'exe1' -and (Test-Path -LiteralPath (Join-Path $i 'logs\build_stale')))
  Check 'apply: your files survive' (Test-Mine $i)
  Check 'apply: staging removed' (-not (Test-Path -LiteralPath "$i.data\update\local"))
  $rc = Invoke-Updater $i @('-Rollback')
  Check 'rollback: previous files back' ($rc -eq 0 -and (Test-Untouched $i) -and (Test-Mine $i))

  $i = New-Install
  $null = Invoke-Updater $i @('-Apply', '-FromLocalZip', $good)
  $mf = Join-Path $i 'logs\update_pending.json'
  [IO.File]::WriteAllText($mf, ([IO.File]::ReadAllText($mf) -replace '"swapped"', '"writing"'), $utf8)
  [IO.File]::Delete((Join-Path $i 'ChronoVan.exe'))
  $rc = Invoke-Updater $i @('-Repair')
  Check 'cut short: repair restores, marker gone' ($rc -eq 0 -and (Test-Untouched $i) -and -not (Test-Path -LiteralPath $mf))

  $i = New-Install
  $held = [IO.File]::Open((Join-Path $i 'README.md'), 'Open', 'Read', 'Read')
  try { $rc = Invoke-Updater $i @('-Apply', '-FromLocalZip', $good) } finally { $held.Dispose() }
  Check 'a write fails half way: previous files back' ($rc -ne 0 -and (Test-Untouched $i))

  $tampered = New-Zip 'v1.1' $v2   # (not $bad: that is $script:bad, the failure count)
  Add-Content -LiteralPath $tampered -Value 'x'
  $i = New-Install
  $rc = Invoke-Updater $i @('-Apply', '-FromLocalZip', $tampered)
  Check 'tampered zip: refused, untouched, staging removed' ($rc -ne 0 -and (Test-Untouched $i) -and -not (Test-Path -LiteralPath "$i.data\update\local"))

  $zip = New-Zip 'v1.1' $v2 { param($d) Put $d 'README.md' 'changed after the manifest' } -Late
  $i = New-Install
  Check 'file differs from manifest: refused' ((Invoke-Updater $i @('-Apply', '-FromLocalZip', $zip)) -ne 0 -and (Test-Untouched $i))

  $zip = New-Zip 'v1.1' $v2
  Remove-Item -LiteralPath "$zip.sha256"
  $i = New-Install
  Check 'no digest: refused' ((Invoke-Updater $i @('-Apply', '-FromLocalZip', $zip)) -ne 0 -and (Test-Untouched $i))

  $zip = New-Zip 'v0.9' $v2
  $i = New-Install
  Check 'older version: refused' ((Invoke-Updater $i @('-Apply', '-FromLocalZip', $zip)) -ne 0 -and (Test-Untouched $i))

  $other = $v2.Clone(); $other['tools/nativ.lock'] = "Commit=bbb`nNativRelease=r1`n"
  $zip = New-Zip 'v1.1' $other
  $i = New-Install
  Check 'other Nativ commit: refused' ((Invoke-Updater $i @('-Apply', '-FromLocalZip', $zip)) -ne 0 -and (Test-Untouched $i))

  $evil = $v2.Clone(); $evil['out/saves/x'] = 'theirs'
  $zip = New-Zip 'v1.1' $evil
  $i = New-Install
  Check 'zip that writes out\: refused' ((Invoke-Updater $i @('-Apply', '-FromLocalZip', $zip)) -ne 0 -and (Test-Untouched $i) -and (Test-Mine $i))

  $i = New-Install
  $null = [IO.Directory]::CreateDirectory((Join-Path $i '.git'))
  Check 'Git checkout: refused' ((Invoke-Updater $i @('-Apply', '-FromLocalZip', $good)) -ne 0 -and (Test-Untouched $i))
  Check 'Git checkout with -Force: applied' ((Invoke-Updater $i @('-Apply', '-FromLocalZip', $good, '-Force')) -eq 0)

  $i = New-Install
  $me = Get-Process -Id $PID
  Put $i 'logs/build_running' (@{ pid = $PID; started = $me.StartTime.ToFileTimeUtc() } | ConvertTo-Json)
  Check 'build running: refused' ((Invoke-Updater $i @('-Apply', '-FromLocalZip', $good)) -ne 0 -and (Test-Untouched $i))
  Put $i 'logs/build_running' (@{ pid = $PID; started = 1 } | ConvertTo-Json)
  Check 'stale build lock: applied' ((Invoke-Updater $i @('-Apply', '-FromLocalZip', $good)) -eq 0)
} finally {
  if (Test-Path -LiteralPath $tmp) { Remove-Item -LiteralPath $tmp -Recurse -Force -ErrorAction SilentlyContinue }
}
Write-Host "$script:bad failed"
if ($script:bad -gt 0) { exit 1 } else { exit 0 }
