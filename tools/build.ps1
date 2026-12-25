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
      afterwards, whatever happens). Before that copy, your files go to logs\build_saved\<stamp>\ and the marker
      logs\build_restore_pending (JSON) names them; a build that was ended by force (no finally block) is put back
      from there by the next build, before anything else (a marker of another Nativ commit is refused)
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

# ---- 0. one build at a time: logs\build_running (JSON) names the running build's process ----
# Checked before the restore below, so that two builds never work on tools\nativ at once. A lock whose process is gone
# (or is another process that got its id: the start time differs) is what a build ended by force leaves: ignored.
$running = Join-Path $script:P.LogDir 'build_running'
if (Test-Path -LiteralPath $running) {
  $l = Get-Content -LiteralPath $running -Raw | ConvertFrom-Json
  $proc = Get-Process -Id ([int]$l.pid) -ErrorAction SilentlyContinue   # (not $p: names are case-insensitive, $p is $script:P)
  $alive = $proc -and [int]$l.pid -ne $PID -and [Math]::Abs($proc.StartTime.ToFileTimeUtc() - [long]$l.started) -lt 10000000
  if ($alive -and -not $dryRun) { throw "another build is running (process $($l.pid), started $($l.stamp)): wait for it, or end it first" }
  if ($alive) { Write-Warning "another build is running (process $($l.pid)): this dry run changes nothing" }
  else { Write-Warning "a build that did not finish left $running (process $($l.pid) is gone): ignored" }
}
$lockOurs = $false
if (-not $dryRun) {
  $tsv = Join-Path $script:P.LogDir '20_stage_times.tsv'
  $lockJson = @{ pid = $PID; stamp = (Get-Date -Format 'yyyyMMdd_HHmmss'); started = (Get-Process -Id $PID).StartTime.ToFileTimeUtc()
             stages_offset = $(if (Test-Path -LiteralPath $tsv) { (Get-Item -LiteralPath $tsv).Length } else { 0 }) } | ConvertTo-Json
  New-Item -ItemType Directory -Force $script:P.LogDir | Out-Null
  [IO.File]::WriteAllText($running, $lockJson, (New-Object System.Text.UTF8Encoding($false)))
  $lockOurs = $true
}
try {   # (to the end of the script: the lock goes whatever happens; the body below is not indented for it)

# ---- 0. an interrupted build: put tools\nativ back first ----
# The originals and the marker live in logs\, never in %TEMP%: a reboot or Storage Sense can empty that, and a forced
# end (Task Manager, power loss, the launcher's last resort) is exactly when they are needed.
$pending = Join-Path $script:P.LogDir 'build_restore_pending'
$lockCommit = (ConvertFrom-StringData (Get-Content (Join-Path $root 'tools\nativ.lock') -Raw))['Commit']
function Restore-Nativ {
  if (-not (Test-Path -LiteralPath $pending)) { return }   # nothing to do: a second run is harmless
  $m = Get-Content -LiteralPath $pending -Raw | ConvertFrom-Json
  # not $m.saved, an absolute path: the ChronoVan folder may have been moved since that build
  $savedDir = Join-Path $script:P.LogDir "build_saved\$($m.stamp)"
  if ($m.commit -ne $lockCommit) {
    throw "$pending was written for Nativ $($m.commit), but tools\nativ.lock requires ${lockCommit}: put tools\nativ back by hand from $savedDir, then delete $pending"
  }
  foreach ($f in @($m.present)) {
    $sv = Join-Path $savedDir $f
    if (-not (Test-Path -LiteralPath $sv)) { throw "saved copy missing: $sv ($pending kept)" }
    $wt = Join-Path $script:P.NativPath $f
    Copy-Item -LiteralPath $sv $wt -Force
    (Get-Item -LiteralPath $wt).LastWriteTime = Get-Date
  }
  foreach ($f in @($m.absent)) {   # files the build added: they were not there before
    $wt = Join-Path $script:P.NativPath $f
    if (Test-Path -LiteralPath $wt) { Remove-Item -LiteralPath $wt -Force }
  }
  Remove-Item -LiteralPath $pending -Force
  try { Remove-Item -LiteralPath $savedDir -Recurse -Force } catch { Write-Warning "could not delete ${savedDir}: $_" }
  Write-Host "your working files in $($script:P.NativPath) are back"
}
if (Test-Path -LiteralPath $pending) {
  if ($dryRun) { Write-Warning "an interrupted build left ${pending}: the real build puts tools\nativ back first (WhatIf: not done)" }
  else { Write-Host "an interrupted build left ${pending}: putting tools\nativ back first"; Restore-Nativ }
}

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
# what this build is made from, read now (a build takes long and the files may change meanwhile): step 4 keeps a copy
$madeFrom = [ordered]@{}
foreach ($rel in @('patches\set.json') + @($want | ForEach-Object { Join-Path 'patches' $man.files.$_ }) + @("overrides\$title\pack.toml")) {
  $f = Join-Path $root $rel
  if (Test-Path -LiteralPath $f) { $madeFrom[$rel] = [IO.File]::ReadAllBytes($f) }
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
$saved = Join-Path $script:P.LogDir "build_saved\$stamp"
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
# a. your files first; b. the marker, flushed to disk; c. only then the patched files
$present = @(); $absent = @()
foreach ($f in $files) {
  $wt = Join-Path $script:P.NativPath $f
  if (Test-Path -LiteralPath $wt) {
    $sv = Join-Path $saved $f
    New-Item -ItemType Directory -Force (Split-Path -Parent $sv) | Out-Null
    Copy-Item -LiteralPath $wt $sv -Force
    $present += $f
  } else { $absent += $f }
}
$json = @{ stamp = $stamp; commit = $lockCommit; saved = $saved; present = $present; absent = $absent } | ConvertTo-Json
$bytes = (New-Object System.Text.UTF8Encoding($false)).GetBytes($json)
$fs = [IO.File]::Open($pending, [IO.FileMode]::Create, [IO.FileAccess]::Write, [IO.FileShare]::None)
try { $fs.Write($bytes, 0, $bytes.Length); $fs.Flush($true) } finally { $fs.Dispose() }
try {
  foreach ($f in $files) {
    $wt = Join-Path $script:P.NativPath $f
    Copy-Item -LiteralPath (Join-Path $base $f) $wt -Force
    (Get-Item -LiteralPath $wt).LastWriteTime = Get-Date   # (a fresh mtime: the build recompiles what changed)
  }
  Invoke-Stage -Name 'build_analyze' -StageArgs @('analyze', $title)
  Invoke-Stage -Name 'build_recompile' -StageArgs @('recompile', $title)
  Invoke-Stage -Name 'build_build' -StageArgs @('build', $title)
} finally {
  Restore-Nativ   # from the marker just written: the same path as after a forced end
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
# the launcher asks for a rebuild when these copies differ from the files in the folder (out\<build>.inputs: beside the
# build, not in it, because everything in the build folder is copied into the game library)
$kept = "$dest.inputs"
if (Test-Path -LiteralPath $kept) { Remove-Item -LiteralPath $kept -Recurse -Force }
foreach ($rel in $madeFrom.Keys) {
  $to = Join-Path $kept $rel
  New-Item -ItemType Directory -Force (Split-Path -Parent $to) | Out-Null
  [IO.File]::WriteAllBytes($to, $madeFrom[$rel])
}
$hash = (Get-FileHash (Join-Path $dest 'game_host.exe') -Algorithm SHA256).Hash
Write-Host "build in $dest ($($built.Count) files)"
Write-Host "SHA-256 $hash"
# an update that changed overrides\ or patches\ left logs\build_stale: a new play build clears it
if ((Get-Build "${title}_$Set").status -eq 'play') {
  $staleMark = Join-Path $script:P.LogDir 'build_stale'
  if (Test-Path -LiteralPath $staleMark) { Remove-Item -LiteralPath $staleMark -Force }
}

} finally {
  if ($lockOurs -and (Test-Path -LiteralPath $running)) { Remove-Item -LiteralPath $running -Force }
}
