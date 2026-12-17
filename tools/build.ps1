<#
 tools\build.ps1 - one command from your own inputs to a build in out\<TitleId>_<Set> (AUDIT B-01, E-11).
 Compatible with Windows PowerShell 5.1.
   powershell -ExecutionPolicy Bypass -File tools\build.ps1 -Pkg <pkg> -Rif <rif> -Pup <pup> -Set shadow
   ... -WhatIf   checks everything that changes nothing (project, Nativ lock, inputs, patch set, every patch applied in order
                 on the base sources in a temp folder) and lists what a real run would do.
 Steps of a real run:
   1. checks: project.psd1, tools\nativ.lock, PKG magic 7F 50 4B 47, RIF 512 bytes, PUP present, the patch set of -Set
      against the rules of patches\set.json (replaces / requires / contains / onlyOn)
   2. the base sources of every file the set touches, taken from the lock's commit (git archive, read only), with the
      set's patches applied in set.json order in a temp folder (git apply --check, then git apply, one by one)
   3. vitarecomp firmware, add, import; overrides\<TitleId>\pack.toml copied over the generated pack; analyze, recompile,
      build, with the patched files copied into tools\nativ\runtime for the duration (your working files are put back
      afterwards, whatever happens)
   4. *.exe, *.img and *.dll of the build checked and copied to out\<TitleId>_<Set>; an older folder of that name is kept
      as out\<TitleId>_<Set>.prev_<stamp>; the SHA-256 of game_host.exe is printed
 pack.toml fallback (only when overrides\<TitleId>\pack.toml is missing): the generated pack is rewritten as the older
 phase2 scripts did it, by regex: the GENERATED line dropped, libsmart added to MODULES, written as UTF-8 without BOM (D17).
#>
[CmdletBinding(SupportsShouldProcess = $true)]
param(
  [Parameter(Mandatory = $true)][string]$Pkg,
  [Parameter(Mandatory = $true)][string]$Rif,
  [Parameter(Mandatory = $true)][string]$Pup,
  [ValidateSet('f32m', 'hotkey', 'shadow', 'diag')][string]$Set = 'shadow'
)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\lib\common.ps1"
$root = Assert-Project
Assert-NativLock
$title = $script:Cfg.TitleId
$dryRun = [bool]$WhatIfPreference

# native commands: exit code checked by hand (in 5.1 a native stderr line under 'Stop' would end the script)
function Invoke-Native {
  param([Parameter(Mandatory = $true)][string]$Exe, [string[]]$NativeArgs = @())
  $old = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
  try { $out = & $Exe @NativeArgs 2>&1 | Out-String; $rc = $LASTEXITCODE } finally { $ErrorActionPreference = $old }
  return New-Object psobject -Property @{ Rc = $rc; Out = $out }
}

# ---- 1. inputs ----
function Test-Input {
  param([string]$Path, [string]$What)
  if (Test-Path -LiteralPath $Path -PathType Leaf) { return $true }
  if ($dryRun) { Write-Warning "$What not found: $Path (WhatIf: not checked)"; return $false }
  throw "$What not found: $Path"
}
if (Test-Input $Pkg 'PKG') {
  $fs = [IO.File]::OpenRead((Resolve-Path -LiteralPath $Pkg).Path)
  try { $magic = New-Object byte[] 4; $null = $fs.Read($magic, 0, 4) } finally { $fs.Dispose() }
  if (($magic -join ',') -ne '127,80,75,71') { throw "PKG has no magic 7F 50 4B 47: $Pkg" }
}
if (Test-Input $Rif 'RIF licence') {
  if ((Get-Item -LiteralPath $Rif).Length -ne 512) { throw "RIF licence is not 512 bytes: $Rif" }
}
$null = Test-Input $Pup 'firmware PUP'
# absolute paths: the stages run from inside tools\nativ, where a relative path would point elsewhere
foreach ($n in 'Pkg', 'Rif', 'Pup') {
  $v = Get-Variable -Name $n -ValueOnly
  if (Test-Path -LiteralPath $v) { Set-Variable -Name $n -Value (Resolve-Path -LiteralPath $v).Path }
}
$null = Get-Build "${title}_$Set"   # the output name must be listed in builds.json

# ---- 2. patch set ----
$man = Get-Content (Join-Path $root 'patches\set.json') -Raw | ConvertFrom-Json
$lock = ConvertFrom-StringData (Get-Content (Join-Path $root 'tools\nativ.lock') -Raw)
if ($man.base -ne $lock['Commit']) { throw "patches\set.json base $($man.base) is not the Nativ lock commit $($lock['Commit'])" }
$want = @($man.sets.$Set)
if (-not $want) { throw "patches\set.json has no set '$Set'" }
foreach ($r in $man.rules) {   # (no $p here: variables are case-insensitive, $p would overwrite $script:P from common.ps1)
  $pname = $r.patch
  $has = $want -contains $pname
  if ($has -and $r.PSObject.Properties['onlyOn']) { throw "set '$Set' contains $pname, which is only for $($r.onlyOn): remove it from patches\set.json sets.$Set" }
  if ($has -and $r.PSObject.Properties['replaces']) {
    foreach ($x in $r.replaces) { if ($want -contains $x) { throw "set '$Set' has both $pname and ${x}: $pname replaces $x, apply one or the other" } }
  }
  if ($has -and $r.PSObject.Properties['requires']) {
    foreach ($x in $r.requires) { if (-not ($want -contains $x)) { throw "set '$Set' has $pname without $x, which it requires: add $x before it" } }
  }
  if ($has -and $r.PSObject.Properties['contains']) {
    foreach ($x in $r.contains) { if ($want -contains $x) { throw "set '$Set' has both $pname and ${x}: $pname already contains $x, drop $x" } }
  }
}
$order = @($man.order)
foreach ($x in $want) { if (-not ($order -contains $x)) { throw "patch $x of set '$Set' is not in patches\set.json order" } }
$sorted = @($order | Where-Object { $want -contains $_ })
for ($i = 0; $i -lt $want.Count; $i++) { if ($want[$i] -ne $sorted[$i]) { throw "set '$Set' is out of order: expected $($sorted -join ', ')" } }
$patches = foreach ($x in $want) {
  $f = Join-Path $root (Join-Path 'patches' $man.files.$x)
  if (-not (Test-Path -LiteralPath $f)) { throw "patch file missing: $f" }
  $f
}
$files = @($patches | ForEach-Object { Get-Content -LiteralPath $_ | Where-Object { $_ -match '^\+\+\+ b/(\S+)' } | ForEach-Object { $Matches[1] } } | Sort-Object -Unique)
Write-Host "set '$Set': $($want -join ' -> ') ($($files.Count) files)"

$stamp = Get-Date -Format 'yyyyMMdd_HHmmss'
$tmp = Join-Path $env:TEMP "chronovan_build_$stamp"
$base = Join-Path $tmp 'base'
New-Item -ItemType Directory -Force $base -WhatIf:$false | Out-Null   # (temp work: also under -WhatIf)
$zip = Join-Path $tmp 'base.zip'
$r = Invoke-Native git (@('-C', $script:P.NativPath, 'archive', '--format=zip', '-o', $zip, $man.base, '--') + $files)
if ($r.Rc -ne 0) { throw "git archive of the base sources failed (exit $($r.Rc)): $($r.Out)" }
Expand-Archive -LiteralPath $zip -DestinationPath $base -Force -WhatIf:$false
Push-Location $base
try {
  foreach ($pf in $patches) {
    $c = Invoke-Native git @('apply', '--check', '--ignore-whitespace', $pf)
    if ($c.Rc -ne 0) { throw "patch does not apply at its place in set '$Set': $(Split-Path -Leaf $pf)`n$($c.Out)" }
    $a = Invoke-Native git @('apply', '--ignore-whitespace', $pf)
    if ($a.Rc -ne 0) { throw "git apply failed: $(Split-Path -Leaf $pf)`n$($a.Out)" }
    Write-Host "  ok  $(Split-Path -Leaf $pf)"
  }
} finally { Pop-Location }

if ($dryRun) {
  Write-Host "WhatIf: would run vitarecomp firmware, add, import; copy overrides\$title\pack.toml; analyze, recompile, build"
  Write-Host "WhatIf: would copy $($files.Count) patched files into $($script:P.NativPath) for the build, then put yours back"
  Write-Host "WhatIf: would publish *.exe, *.img, *.dll to $(Join-Path $root "out\${title}_$Set")"
  Write-Host "patched sources left for inspection in $base"
  return
}

# ---- 3. stages ----
$env:TARGET = ''
$env:ATIV_DUMP = $script:P.Library
$saved = Join-Path $tmp 'saved'
New-Item -ItemType Directory -Force $saved | Out-Null
Invoke-Stage -Name 'build_firmware' -StageArgs @('firmware', $Pup)
Invoke-Stage -Name 'build_add' -StageArgs @('add', $Pkg, '--license', $Rif, '--no-build')
Invoke-Stage -Name 'build_import' -StageArgs @('import', $title)
$override = Join-Path $root "overrides\$title\pack.toml"
if (Test-Path -LiteralPath $override) {
  Copy-Item -LiteralPath $override $script:P.PackPath -Force
} else {
  Write-Warning "no ${override}: falling back to the regex edit of the generated pack"
  $utf8 = New-Object System.Text.UTF8Encoding($false)
  $txt = [IO.File]::ReadAllText($script:P.PackPath, $utf8)
  if ($txt -notmatch '(?m)^MODULES\s*=.*libsmart') {
    $lines = $txt -split "`r?`n" | Where-Object { $_ -notmatch '^GENERATED' }
    $txt = ($lines -join "`n") -replace '(?m)^MODULES\s*=.*$', 'MODULES = "libc libgxm_es4 libgpu_es4 libfios2 libsmart"'
    [IO.File]::WriteAllText($script:P.PackPath, $txt, $utf8)
  }
}
try {
  foreach ($f in $files) {
    $wt = Join-Path $script:P.NativPath $f
    $sv = Join-Path $saved $f
    New-Item -ItemType Directory -Force (Split-Path -Parent $sv) | Out-Null
    if (Test-Path -LiteralPath $wt) { Copy-Item -LiteralPath $wt $sv -Force }
    Copy-Item -LiteralPath (Join-Path $base $f) $wt -Force
    (Get-Item -LiteralPath $wt).LastWriteTime = Get-Date   # (a fresh mtime: the build recompiles what changed)
  }
  Invoke-Stage -Name 'build_analyze' -StageArgs @('analyze', $title)
  Invoke-Stage -Name 'build_recompile' -StageArgs @('recompile', $title)
  Invoke-Stage -Name 'build_build' -StageArgs @('build', $title)
} finally {
  foreach ($f in $files) {
    $sv = Join-Path $saved $f
    if (Test-Path -LiteralPath $sv) {
      $wt = Join-Path $script:P.NativPath $f
      Copy-Item -LiteralPath $sv $wt -Force
      (Get-Item -LiteralPath $wt).LastWriteTime = Get-Date
    }
  }
  Write-Host "your working files in $($script:P.NativPath) are back"
}

# ---- 4. publish ----
$built = @(Get-ChildItem -LiteralPath $script:P.RecompDir -File | Where-Object { @('.exe', '.img', '.dll') -contains $_.Extension.ToLower() })
foreach ($ext in '.exe', '.img', '.dll') {
  if (-not ($built | Where-Object { $_.Extension.ToLower() -eq $ext })) { throw "the build has no $ext in $($script:P.RecompDir): not published" }
}
if (-not ($built | Where-Object { $_.Name -eq 'game_host.exe' })) { throw "the build has no game_host.exe: not published" }
$dest = Join-Path $root "out\${title}_$Set"
if (Test-Path -LiteralPath $dest) {
  $prev = "$dest.prev_$stamp"
  Rename-Item -LiteralPath $dest -NewName (Split-Path -Leaf $prev)
  Write-Host "older build kept as $prev"
}
New-Item -ItemType Directory -Force $dest | Out-Null
$built | ForEach-Object { Copy-Item -LiteralPath $_.FullName $dest -Force }
$hash = (Get-FileHash (Join-Path $dest 'game_host.exe') -Algorithm SHA256).Hash
Write-Host "build in $dest ($($built.Count) files)"
Write-Host "SHA-256 $hash"
