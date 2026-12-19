# Sets up, once, everything tools\build.ps1 needs except the player's own PKG, RIF and PSVUPDAT.PUP. Every download is
# pinned in tools\nativ.lock and checked by SHA-256:
#   tools\git\               MinGit, a portable Git for Windows (build.ps1 runs git archive / apply, common.ps1 git rev-parse;
#                            Assert-Project puts tools\git\cmd first on PATH)
#   tools\nativ\             Project Nativ at the locked commit (a shallow fetch of that one commit)
#   tools\nativ\toolchain\   llvm-mingw, SDL3, zlib, FFmpeg  } from Nativ's Windows release made from that same commit
#   tools\nativ\python\      standalone Python 3.13          } (Commit = tag NativRelease)
#   tools\nativ\.venv\       made from that Python; it sees its site-packages (capstone, pycryptodome)
# A part that is already there is left as it is, so a developer checkout is never touched. Each part is written to a
# .partial folder first and renamed when complete: run setup again after an interruption. One "[setup k/n] <step>" line
# per step (the launcher shows it).
#   powershell -ExecutionPolicy Bypass -File tools\setup.ps1 [-WhatIf]
[CmdletBinding(SupportsShouldProcess)]
param()
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\lib\common.ps1"
$root = Assert-Project
$lock = ConvertFrom-StringData (Get-Content (Join-Path $root 'tools\nativ.lock') -Raw)
foreach ($k in @('Commit', 'NativRelease', 'NativReleaseSha256', 'MinGit', 'MinGitSha256')) {
  if (-not $lock[$k]) { throw "tools\nativ.lock has no $k" }
}
$ProgressPreference = 'SilentlyContinue'   # (Windows PowerShell 5.1 is many times slower with the progress bar)
[Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12
Add-Type -AssemblyName System.IO.Compression.FileSystem

$nativUrl = 'https://github.com/TheLostPantheon/nativ'
$nativ = $script:P.NativPath
$gitDir = Join-Path $root 'tools\git'
$venv = Join-Path $nativ '.venv'
$tmp = Join-Path $env:TEMP 'chronovan_setup'
$steps = 5
$script:k = 0
function Step([string]$What) { $script:k++; Write-Host "[setup $script:k/$steps] $What" }

# a native program; exit code checked by hand (in 5.1 a native stderr line under 'Stop' would end the script)
function Invoke-Tool([string]$Exe, [string[]]$ToolArgs) {
  $old = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
  try { $out = & $Exe @ToolArgs 2>&1 | Out-String; $rc = $LASTEXITCODE } finally { $ErrorActionPreference = $old }
  if ($rc -ne 0) { throw "$Exe $($ToolArgs -join ' ') failed (exit $rc): $out" }
}

# downloads Url to the temp folder unless a copy with the right hash is there; returns its path
function Get-Pinned([string]$Url, [string]$Sha, [string]$Name) {
  $file = Join-Path $tmp $Name
  if ((Test-Path -LiteralPath $file) -and (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash -eq $Sha) { return $file }
  New-Item -ItemType Directory -Force $tmp | Out-Null
  $part = "$file.partial"
  Write-Host "  downloading $Url"
  (New-Object Net.WebClient).DownloadFile($Url, $part)
  $h = (Get-FileHash -LiteralPath $part -Algorithm SHA256).Hash
  if ($h -ne $Sha) { Remove-Item -LiteralPath $part -Force; throw "checksum mismatch for ${Name}: expected $Sha, got $h" }
  Move-Item -LiteralPath $part $file -Force
  return $file
}

# writes the zip entries under Prefix (a folder in the zip, '' for all) to Dest, through Dest.partial
function Expand-Part([string]$Zip, [string]$Prefix, [string]$Dest) {
  $part = "$Dest.partial"
  if (Test-Path -LiteralPath $part) { Remove-Item -LiteralPath $part -Recurse -Force }
  $z = [IO.Compression.ZipFile]::OpenRead($Zip)
  try {
    foreach ($e in $z.Entries) {
      if (-not $e.FullName.StartsWith($Prefix) -or $e.FullName.EndsWith('/')) { continue }
      $rel = $e.FullName.Substring($Prefix.Length) -replace '/', '\'
      if ($rel -match '(^|\\)\.\.(\\|$)' -or $rel -match '^[\\]|:') { throw "unsafe path in ${Zip}: $($e.FullName)" }
      $out = Join-Path $part $rel
      $dir = Split-Path -Parent $out
      if (-not (Test-Path -LiteralPath $dir)) { New-Item -ItemType Directory -Force $dir | Out-Null }
      [IO.Compression.ZipFileExtensions]::ExtractToFile($e, $out, $true)
    }
  } finally { $z.Dispose() }
  Move-Item -LiteralPath $part $Dest
}

# ---- 1. Git ----
Step 'Git'
$git = Get-Command git -ErrorAction SilentlyContinue | Select-Object -First 1
if ($git) {
  Write-Host "  ok  $($git.Source)"
} elseif ($PSCmdlet.ShouldProcess($gitDir, "install MinGit $($lock['MinGit'])")) {
  # MinGit 2.56.1.2 is tag v2.56.1.windows.2; 2.56.1 is v2.56.1.windows.1
  $v = $lock['MinGit']; $parts = $v.Split('.')   # not $p: variable names ignore case, $p would replace $script:P
  $tag = if ($parts.Count -ge 4) { "v$($parts[0]).$($parts[1]).$($parts[2]).windows.$($parts[3])" } else { "v$v.windows.1" }
  $zip = Get-Pinned "https://github.com/git-for-windows/git/releases/download/$tag/MinGit-$v-64-bit.zip" $lock['MinGitSha256'] "MinGit-$v-64-bit.zip"
  Expand-Part $zip '' $gitDir
  $env:PATH = "$(Join-Path $gitDir 'cmd');$env:PATH"
  Write-Host "  ok  $gitDir"
}

# ---- 2. Project Nativ checkout ----
Step 'Project Nativ'
if (Test-Path -LiteralPath (Join-Path $nativ '.git')) {
  Write-Host "  ok  $nativ is a checkout (left as it is)"
} elseif ((Test-Path -LiteralPath $nativ) -and @(Get-ChildItem -LiteralPath $nativ -Force).Count -gt 0) {
  throw "$nativ exists but is not a git checkout: move it somewhere else, then run setup again"
} elseif ($PSCmdlet.ShouldProcess($nativ, "fetch Project Nativ $($lock['Commit'])")) {
  $part = "$nativ.partial"
  if (Test-Path -LiteralPath $part) { Remove-Item -LiteralPath $part -Recurse -Force }
  Invoke-Tool git @('init', '-q', $part)
  Invoke-Tool git @('-C', $part, 'remote', 'add', 'origin', $nativUrl)
  Invoke-Tool git @('-C', $part, 'fetch', '-q', '--depth', '1', 'origin', $lock['Commit'])
  Invoke-Tool git @('-C', $part, 'checkout', '-q', '--detach', 'FETCH_HEAD')
  if (Test-Path -LiteralPath $nativ) { Remove-Item -LiteralPath $nativ -Force }   # the empty folder
  Move-Item -LiteralPath $part $nativ
  Write-Host "  ok  $nativ at $($lock['Commit'])"
}

# ---- 3. toolchain and Python from the matching Nativ release ----
Step "Nativ $($lock['NativRelease']) toolchain and Python"
$tc = Join-Path $nativ 'toolchain'
$py = Join-Path $nativ 'python'
$haveVenv = (Test-Path -LiteralPath (Join-Path $venv 'Scripts\python.exe')) -or
            (Test-Path -LiteralPath (Join-Path $root '.venv\Scripts\python.exe'))   # the two places Get-Python looks
$needTc = -not (Test-Path -LiteralPath (Join-Path $tc 'llvm-mingw'))
$needPy = -not $haveVenv -and -not (Test-Path -LiteralPath (Join-Path $py 'python.exe'))
if ($needTc -and (Test-Path -LiteralPath $tc)) { throw "$tc is there without llvm-mingw: move it somewhere else, then run setup again" }
if ($needPy -and (Test-Path -LiteralPath $py)) { throw "$py is there without python.exe: move it somewhere else, then run setup again" }
if (-not $needTc -and -not $needPy) {
  Write-Host "  ok  $tc"
} elseif ($PSCmdlet.ShouldProcess($nativ, "install the toolchain and Python of Nativ $($lock['NativRelease'])")) {
  $rel = $lock['NativRelease']
  $zip = Get-Pinned "$nativUrl/releases/download/$rel/ProjectNativ-$rel-windows.zip" $lock['NativReleaseSha256'] "ProjectNativ-$rel-windows.zip"
  if ($needTc) { Write-Host '  unpacking the toolchain'; Expand-Part $zip 'ProjectNativ/toolchain/' $tc }
  if ($needPy) { Write-Host '  unpacking Python'; Expand-Part $zip 'ProjectNativ/python/' $py }
  Write-Host "  ok  $tc"
}

# ---- 4. Python environment ----
Step 'Python environment'
if ($haveVenv) {
  Write-Host '  ok  .venv'
} elseif ($PSCmdlet.ShouldProcess($venv, 'create the Python environment')) {
  # the release's Python already holds requirements.txt's packages: the venv sees them, nothing is downloaded
  Invoke-Tool (Join-Path $py 'python.exe') @('-m', 'venv', '--system-site-packages', $venv)
  $vpy = Join-Path $venv 'Scripts\python.exe'
  $old = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
  try { & $vpy -c 'import capstone, Crypto' 2>&1 | Out-Null; $rc = $LASTEXITCODE } finally { $ErrorActionPreference = $old }
  if ($rc -ne 0) { Invoke-Tool $vpy @('-m', 'pip', 'install', '-q', '-r', (Join-Path $nativ 'requirements.txt')) }
  Write-Host "  ok  $venv"
}

# ---- 5. check ----
Step 'Check'
if ($WhatIfPreference) {
  Write-Host 'WhatIf: nothing was changed'
} else {
  Assert-NativLock
  $null = Get-Python
  if (Test-Path -LiteralPath $tmp) { Remove-Item -LiteralPath $tmp -Recurse -Force }
  Write-Host 'setup complete'
}
