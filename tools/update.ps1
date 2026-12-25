<#
 tools\update.ps1 - the launcher's updater. Compatible with Windows PowerShell 5.1. ASCII only (5.1 reads it as ANSI).
 Self-contained on purpose: it replaces tools\lib\common.ps1, so it must not load it.
   -Check                        prints latest=<tag>; always exits 0 (no network is not an error)
   -Apply -Version vX.Y.Z        downloads that release, checks the SHA-256 digest of the asset, then swaps the files in
   -Apply -FromLocalZip <zip>    the same from a file; the digest comes from -Digest or from <zip>.sha256
   -Rollback                     puts back what the last update replaced
   -Repair                       the same, only if an update was cut short
   -Force                        allow a Git checkout (it overwrites your files) and the same version again
   -NoRelaunch                   do not start the launcher afterwards
 Output lines start with "update: " (the launcher reads them). A failure is "update: error: <reason>", exit 1.
 State: <install>\logs\update_pending.json (marker), <install>\logs\build_stale (rebuild needed),
 <DataDir>\update\previous\ (what -Rollback restores), <DataDir>\update\<version>\ (staging, removed afterwards).
 Only the paths in the zip's manifest.json are written.
#>
param(
  [switch]$Check, [switch]$Apply, [switch]$Rollback, [switch]$Repair, [switch]$Force, [switch]$NoRelaunch,
  [string]$Version = '', [string]$FromLocalZip = '', [string]$Digest = '', [string]$Root = '', [string]$DataDir = '',
  [int]$LauncherPid = 0
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
try { [Console]::OutputEncoding = New-Object System.Text.UTF8Encoding($false) } catch { }
$Utf8 = New-Object System.Text.UTF8Encoding($false)
$Repo = 'gotolouco/ChronoVan'
# never written by an update, whatever a manifest says
$Denied = @('tools/nativ/', 'tools/git/', 'out/', 'logs/', 'pkg/', 'firmware/', 'jobs/', '.git/')

if (-not $Root) { $Root = Split-Path -Parent $PSScriptRoot }
$Root = [IO.Path]::GetFullPath($Root).TrimEnd('\')
# the launcher's data folder (launcher\src\project.cpp data_dir)
if (-not $DataDir) { $DataDir = Join-Path ([Environment]::GetFolderPath('LocalApplicationData')) 'ChronoVan\Launcher' }
$DataDir = [IO.Path]::GetFullPath($DataDir).TrimEnd('\')
$Logs = Join-Path $Root 'logs'
$Marker = Join-Path $Logs 'update_pending.json'
$Stale = Join-Path $Logs 'build_stale'
$UpdateDir = Join-Path $DataDir 'update'
$Previous = Join-Path $UpdateDir 'previous'
$script:Quiet = $false   # true once the launcher that started this script has gone: log to the file only

function Say([string]$Text) {
  try { [IO.File]::AppendAllText((Join-Path $Logs 'update.log'), ((Get-Date -Format 's') + " $Text`r`n"), $Utf8) } catch { }
  if (-not $script:Quiet) { try { Write-Host "update: $Text" } catch { } }
}

function Read-Json([string]$Path) { return [IO.File]::ReadAllText($Path, $Utf8) | ConvertFrom-Json }

function Get-Target([string]$Rel) { return Join-Path $Root ($Rel.Replace('/', '\')) }

function Get-Sha([string]$Path) { return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash }

function New-ParentDir([string]$Path) { $null = [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($Path)) }

# one rename that replaces To (From is on the same drive)
function Move-File([string]$From, [string]$To) {
  if (-not [IO.File]::Exists($To)) { [IO.File]::Move($From, $To); return }
  try { [IO.File]::Replace($From, $To, [NullString]::Value) }
  catch { [IO.File]::Delete($To); [IO.File]::Move($From, $To) }   # a drive without ReplaceFile (some USB formats)
}

function Write-Text([string]$Path, [string]$Text) {
  New-ParentDir $Path
  $bytes = $Utf8.GetBytes($Text)
  $fs = [IO.File]::Open("$Path.tmp", 'Create', 'Write', 'None')
  try { $fs.Write($bytes, 0, $bytes.Length); $fs.Flush($true) } finally { $fs.Dispose() }
  Move-File "$Path.tmp" $Path
}

# a running program or a loaded DLL cannot be overwritten on Windows, only renamed: it goes to .old, which the launcher
# deletes after a good start
function Move-Aside([string]$Path) {
  $old = "$Path.old"
  if ([IO.File]::Exists($old)) { try { [IO.File]::Delete($old) } catch { $old = "$Path.$([Guid]::NewGuid().ToString('N')).old" } }
  [IO.File]::Move($Path, $old)
}

# New lies beside To
function Set-File([string]$New, [string]$To) {
  if ($To -match '\.(exe|dll)$' -and [IO.File]::Exists($To)) { Move-Aside $To; [IO.File]::Move($New, $To) }
  else { Move-File $New $To }
}

# "v0.3" and "v0.3.0" are the same version; v0.3.10 is newer than v0.3.9
function Get-VersionKey([string]$Tag) {
  if ($Tag -notmatch '^v?(\d{1,6})\.(\d{1,6})(\.(\d{1,6}))?(-[0-9A-Za-z.\-]+)?$') { throw "not a version: '$Tag'" }
  $third = 0
  if ($Matches.ContainsKey(4)) { $third = [int]$Matches[4] }
  return New-Object Version -ArgumentList ([int]$Matches[1]), ([int]$Matches[2]), $third
}

function Get-InstalledVersion {
  $mf = Join-Path $Root 'manifest.json'
  if (Test-Path -LiteralPath $mf) { return [string](Read-Json $mf).version }
  $cl = Join-Path $Root 'CHANGELOG.md'
  if (Test-Path -LiteralPath $cl) {
    $m = [regex]::Match([IO.File]::ReadAllText($cl, $Utf8), '(?m)^## \[(v[^\]]+)\]')
    if ($m.Success) { return $m.Groups[1].Value }
  }
  return ''
}

function Assert-RelPath([string]$Rel) {
  # (a trailing dot or space is dropped by Windows: "logs./x" would be logs\x)
  if (-not $Rel -or $Rel -match '[:\\*?"<>|]' -or $Rel -match '(^/)|(/$)|(//)' -or $Rel -match '[. ](/|$)') {
    throw "unsafe path in the update: '$Rel'"
  }
  foreach ($d in $Denied) {
    if (("$Rel/").StartsWith($d, [StringComparison]::OrdinalIgnoreCase)) { throw "the update may not write '$Rel'" }
  }
}

function Read-Manifest([string]$Path) {
  $m = Read-Json $Path
  if (-not $m.PSObject.Properties['version'] -or -not $m.PSObject.Properties['files']) { throw "bad manifest: $Path" }
  $map = @{}   # path -> SHA-256 (keys ignore case, as NTFS does)
  foreach ($f in @($m.files)) { Assert-RelPath $f.path; $map[[string]$f.path] = [string]$f.sha256 }
  return New-Object psobject -Property @{ Version = [string]$m.version; Files = $map }
}

# held open for the whole operation: freed by Windows if this process is killed
function Lock-Update {
  $null = [IO.Directory]::CreateDirectory($UpdateDir)
  try { return [IO.File]::Open((Join-Path $UpdateDir 'lock'), 'OpenOrCreate', 'ReadWrite', 'None') }
  catch { throw 'another update is running' }
}

# the same test as tools\build.ps1: a dead process, or another one with its id, is not a running build
function Test-BuildRunning {
  $f = Join-Path $Logs 'build_running'
  if (-not (Test-Path -LiteralPath $f)) { return $false }
  try {
    $l = Read-Json $f
    $proc = Get-Process -Id ([int]$l.pid) -ErrorAction SilentlyContinue
    return [bool]($proc -and [Math]::Abs($proc.StartTime.ToFileTimeUtc() - [long]$l.started) -lt 10000000)
  } catch { return $false }
}

function Get-MarkerState {
  if (-not (Test-Path -LiteralPath $Marker)) { return '' }
  try { return [string](Read-Json $Marker).state } catch { return 'writing' }
}

function Assert-CanChange {
  if ((Test-Path -LiteralPath (Join-Path $Root '.git')) -and -not $Force) {
    throw 'this folder is a Git checkout: update it with git (-Force overwrites your files)'
  }
  if (Test-BuildRunning) { throw 'a build is running: wait for it to finish' }
  foreach ($d in $Root, (Join-Path $Root 'tools')) {
    $probe = Join-Path $d ".update_probe_$PID"
    try { [IO.File]::WriteAllText($probe, ''); [IO.File]::Delete($probe) }
    catch { throw "cannot write in ${d}: move ChronoVan to a folder you can write to (not Program Files or a read-only drive)" }
  }
  if (Get-Process -Name game_host -ErrorAction SilentlyContinue) { Say 'warning: the game is running' }
}

# puts back what the last update replaced. Safe to run twice: previous\ is kept, and files already back are skipped.
function Restore-Previous {
  $planFile = Join-Path $Previous 'plan.json'
  if (-not (Test-Path -LiteralPath $planFile)) { throw 'there is no previous version to go back to' }
  $plan = Read-Json $planFile
  if ($plan.root -ne $Root -and (Test-Path -LiteralPath (Join-Path $plan.root '.chronovan'))) {
    throw "the previous version kept here belongs to another ChronoVan folder: $($plan.root)"
  }
  $cutShort = (Get-MarkerState) -eq 'writing'
  $back = @($plan.replaced) + @($plan.removed)
  foreach ($rel in $back) {
    if (-not (Test-Path -LiteralPath (Join-Path $Previous "files\$($rel.Replace('/', '\'))"))) { throw "saved copy missing: $rel" }
  }
  foreach ($rel in @($plan.added)) {
    Assert-RelPath $rel
    $to = Get-Target $rel
    if ([IO.File]::Exists($to)) { if ($to -match '\.(exe|dll)$') { Move-Aside $to } else { [IO.File]::Delete($to) } }
  }
  foreach ($rel in $back) {
    Assert-RelPath $rel
    $to = Get-Target $rel
    $saved = Join-Path $Previous "files\$($rel.Replace('/', '\'))"
    if ([IO.File]::Exists($to) -and (Get-Sha $to) -eq (Get-Sha $saved)) { continue }
    New-ParentDir $to
    [IO.File]::Copy($saved, "$to.new", $true)
    Set-File "$to.new" $to
  }
  foreach ($rel in @($plan.added) + @($plan.replaced)) {   # left by a swap that was cut short
    $n = (Get-Target $rel) + '.new'
    if ([IO.File]::Exists($n)) { [IO.File]::Delete($n) }
  }
  if ($plan.touchesBuild) {
    if (Test-Path -LiteralPath $Stale) { if (-not $plan.staleBefore) { [IO.File]::Delete($Stale) } }
    elseif (-not $cutShort) { Write-Text $Stale "$($plan.from)`n" }   # a build was made since the update: it is stale now
    # a version whose build.ps1 keeps no copies of its inputs never refreshes ours: after a rebuild there they would
    # describe a build that is gone, and a later launcher would take the old one for current
    $builder = Join-Path $Root 'tools\build.ps1'
    if (-not $cutShort -and -not ((Test-Path -LiteralPath $builder) -and (Select-String -LiteralPath $builder -SimpleMatch '$dest.inputs' -Quiet))) {
      try { Get-ChildItem -LiteralPath (Join-Path $Root 'out') -Directory -Filter '*.inputs' -ErrorAction SilentlyContinue | Remove-Item -Recurse -Force }
      catch { Say "warning: files restored, but the build copies could not be cleared (out\*.inputs): press Rebuild after your next update. $($_.Exception.Message)" }
    }
  }
  if (Test-Path -LiteralPath $Marker) { [IO.File]::Delete($Marker) }
  return [string]$plan.from
}

# starts the launcher once the one that ran this script has gone; returns the process
function Start-Launcher {
  if ($LauncherPid -gt 0) { Wait-Process -Id $LauncherPid -Timeout 60 -ErrorAction SilentlyContinue }
  $si = New-Object Diagnostics.ProcessStartInfo
  $si.FileName = Join-Path $Root 'ChronoVan.exe'
  $si.WorkingDirectory = $Root
  $si.UseShellExecute = $true   # (inherits no handle of this process)
  return [Diagnostics.Process]::Start($si)
}

function Get-Release([string]$Path) {
  [Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12
  return Invoke-RestMethod -Uri "https://api.github.com/repos/$Repo/releases/$Path" -TimeoutSec 5 -UseBasicParsing -UserAgent 'ChronoVan-updater'
}

function Save-Url([string]$Url, [string]$Path) {
  $req = [Net.HttpWebRequest]::Create($Url)
  $req.UserAgent = 'ChronoVan-updater'
  $req.Timeout = 30000
  $req.ReadWriteTimeout = 30000
  $res = $req.GetResponse()
  try {
    $from = $res.GetResponseStream()
    $to = [IO.File]::Open($Path, 'Create')
    try {
      $buf = New-Object byte[] 65536
      $got = 0L
      $shown = -10
      while (($n = $from.Read($buf, 0, $buf.Length)) -gt 0) {
        $to.Write($buf, 0, $n)
        $got += $n
        if ($res.ContentLength -gt 0) {
          $pct = [int](100 * $got / $res.ContentLength)
          if ($pct -ge $shown + 5) { $shown = $pct; Say "download $pct%" }
        }
      }
    } finally { $to.Dispose() }
  } finally { $res.Close() }
}

function Expand-Checked([string]$Zip, [string]$Dest) {
  Add-Type -AssemblyName System.IO.Compression.FileSystem
  $z = [IO.Compression.ZipFile]::OpenRead($Zip)
  try {
    foreach ($e in $z.Entries) {
      $rel = $e.FullName.Replace('\', '/')   # (Compress-Archive of 5.1 can write backslashes)
      if ($rel.EndsWith('/')) { continue }
      Assert-RelPath $rel
      $out = Join-Path $Dest $rel.Replace('/', '\')
      New-ParentDir $out
      [IO.Compression.ZipFileExtensions]::ExtractToFile($e, $out, $true)
    }
  } finally { $z.Dispose() }
}

function Get-Lockfile([string]$Dir) {
  $f = Join-Path $Dir 'tools\nativ.lock'
  if (-not (Test-Path -LiteralPath $f)) { return $null }
  return ConvertFrom-StringData ([IO.File]::ReadAllText($f, $Utf8))
}

# download or copy, verify, expand, check, back up, swap. Returns the version replaced.
function Install-Release([string]$StageRoot) {
  $from = Get-InstalledVersion
  $zip = Join-Path $StageRoot 'update.zip'
  $files = Join-Path $StageRoot 'files'
  if ($FromLocalZip) {
    if (-not (Test-Path -LiteralPath $FromLocalZip)) { throw "no such file: $FromLocalZip" }
    $want = $Digest
    if (-not $want -and (Test-Path -LiteralPath "$FromLocalZip.sha256")) { $want = [IO.File]::ReadAllText("$FromLocalZip.sha256") }
    if (-not $want) { throw "no digest for this zip: put $([IO.Path]::GetFileName($FromLocalZip)).sha256 beside it, or pass -Digest" }
    [IO.File]::Copy((Resolve-Path -LiteralPath $FromLocalZip).Path, $zip, $true)
  } else {
    $rel = Get-Release "tags/$Version"
    $name = "ChronoVan-$Version-windows.zip"
    $asset = @($rel.assets | Where-Object { $_.name -eq $name })
    if ($asset.Count -ne 1) { throw "the release $Version has no asset named $name" }
    if (-not $asset[0].PSObject.Properties['digest'] -or "$($asset[0].digest)" -notmatch '^sha256:') {
      throw "GitHub gives no SHA-256 digest for ${name}: nothing was installed"
    }
    $want = [string]$asset[0].digest
    $url = [string]$asset[0].browser_download_url
    if (-not $url.StartsWith("https://github.com/$Repo/")) { throw "unexpected download address: $url" }
    Say 'downloading'
    Save-Url $url $zip
  }
  $m = [regex]::Match($want.Trim(), '^(sha256:)?([0-9a-fA-F]{64})(\s|$)')
  if (-not $m.Success) { throw 'the digest is not a SHA-256' }
  if ((Get-Sha $zip) -ne $m.Groups[2].Value) { throw 'checksum mismatch: the zip is damaged or was changed; nothing was installed' }

  Say 'checking'
  Expand-Checked $zip $files
  $manifestPath = Join-Path $files 'manifest.json'
  if (-not (Test-Path -LiteralPath $manifestPath)) { throw 'the zip has no manifest.json (releases before v0.3.1 cannot be applied)' }
  $new = Read-Manifest $manifestPath
  if ($Version -and $new.Version -ne $Version) { throw "the zip is $($new.Version), not $Version" }
  foreach ($k in $new.Files.Keys) {
    $f = Join-Path $files $k.Replace('/', '\')
    if (-not (Test-Path -LiteralPath $f) -or (Get-Sha $f) -ne $new.Files[$k]) { throw "the zip does not match its manifest: $k" }
  }
  foreach ($need in 'ChronoVan.exe', 'SDL3.dll', 'tools/update.ps1') {
    if (-not $new.Files.ContainsKey($need)) { throw "the zip has no ${need}" }
  }
  if ($from) {
    $a = Get-VersionKey $new.Version
    $b = Get-VersionKey $from
    if ($a -lt $b) { throw "$($new.Version) is older than the installed $from (Roll back is the way back)" }
    if ($a -eq $b -and -not $Force) { throw "already at $from" }
  }
  $oldLock = Get-Lockfile $Root
  $newLock = Get-Lockfile $files
  if ($oldLock) {
    if (-not $newLock) { throw 'the zip has no tools\nativ.lock' }
    foreach ($k in 'Commit', 'NativRelease') {
      if ($oldLock[$k] -ne $newLock[$k]) {
        throw "this release needs another Project Nativ ($k changed), which the updater cannot install: download it from the releases page"
      }
    }
  }

  # what changes on disk
  $added = @(); $replaced = @(); $removed = @()
  foreach ($k in $new.Files.Keys) {
    $to = Get-Target $k
    if (-not [IO.File]::Exists($to)) { $added += $k }
    elseif ((Get-Sha $to) -ne $new.Files[$k]) { $replaced += $k }
  }
  $oldManifest = Join-Path $Root 'manifest.json'
  if (Test-Path -LiteralPath $oldManifest) {
    $old = Read-Manifest $oldManifest
    foreach ($k in $old.Files.Keys) {
      if (-not $new.Files.ContainsKey($k) -and [IO.File]::Exists((Get-Target $k))) { $removed += $k }
    }
  }
  # DLL and exe last, manifest.json after everything
  $order = @(@($added) + @($replaced) | Sort-Object @{ Expression = { if ($_ -eq 'ChronoVan.exe') { 2 } elseif ($_ -eq 'SDL3.dll') { 1 } else { 0 } } }, @{ Expression = { $_ } })
  $order += 'manifest.json'
  if (Test-Path -LiteralPath $oldManifest) { $replaced += 'manifest.json' } else { $added += 'manifest.json' }
  $touches = [bool](@(@($added) + @($replaced) + @($removed) | Where-Object { $_ -match '^(overrides|patches)/' }).Count)

  # keep what will be replaced or deleted
  if (Test-Path -LiteralPath $Previous) { Remove-Item -LiteralPath $Previous -Recurse -Force }
  foreach ($k in @($replaced) + @($removed)) {
    $saved = Join-Path $Previous "files\$($k.Replace('/', '\'))"
    New-ParentDir $saved
    [IO.File]::Copy((Get-Target $k), $saved, $true)
  }
  $plan = @{ root = $Root; from = $from; version = $new.Version; added = @($added); replaced = @($replaced); removed = @($removed)
             staleBefore = [bool](Test-Path -LiteralPath $Stale); touchesBuild = $touches }
  Write-Text (Join-Path $Previous 'plan.json') ($plan | ConvertTo-Json -Depth 5)
  Write-Text (Join-Path $Previous 'info.txt') "root=$Root`nfrom=$from`nversion=$($new.Version)`n"
  $copy = Join-Path $UpdateDir 'update.ps1'   # what -Repair runs from, should the installed one be damaged
  if ($PSCommandPath -ne $copy) { [IO.File]::Copy($PSCommandPath, $copy, $true) }

  Say 'writing'
  $mark = @{ version = $new.Version; from = $from; stage = $StageRoot; files = @($order); state = 'writing' }
  Write-Text $Marker ($mark | ConvertTo-Json -Depth 4)
  try {
    # every new file beside its target first: a failure here (disk full) has changed nothing yet
    foreach ($k in $order) {
      $to = Get-Target $k
      New-ParentDir $to
      [IO.File]::Copy((Join-Path $files $k.Replace('/', '\')), "$to.new", $true)
    }
    if ($touches) { Write-Text $Stale "$($new.Version)`n" }
    foreach ($k in $order) { $to = Get-Target $k; Set-File "$to.new" $to }
    foreach ($k in $removed) { [IO.File]::Delete((Get-Target $k)) }
    $mark.state = 'swapped'
    Write-Text $Marker ($mark | ConvertTo-Json -Depth 4)
  } catch {
    Say "writing failed: $($_.Exception.Message)"
    $null = Restore-Previous
    Say 'the previous files are back'
    throw
  }
  Say "installed $($new.Version)"
  return $from
}

if ($Check) {
  try {
    $rel = Get-Release 'latest'
    $null = Get-VersionKey $rel.tag_name
    Write-Host "latest=$($rel.tag_name)"
  } catch { Say "check failed: $($_.Exception.Message)" }
  exit 0
}

$held = $null
$stageRoot = ''
try {
  if (-not (Test-Path -LiteralPath (Join-Path $Root '.chronovan'))) { throw "not a ChronoVan folder: $Root" }
  try { $null = [IO.Directory]::CreateDirectory($Logs) } catch { }   # Assert-CanChange names the problem
  if (@(@([bool]$Apply, [bool]$Rollback, [bool]$Repair) | Where-Object { $_ }).Count -ne 1) {
    throw 'use one of -Check, -Apply, -Rollback, -Repair'
  }

  if ($Repair) {
    if ((Get-MarkerState) -ne 'writing') { Say 'nothing to repair'; exit 0 }
    $held = Lock-Update
    $back = Restore-Previous
    Say "repaired: $back is back"
    exit 0
  }

  $held = Lock-Update
  if ((Get-MarkerState) -eq 'writing') { $null = Restore-Previous; Say 'repaired an update that was cut short' }
  Assert-CanChange

  if ($Rollback) {
    $planFile = Join-Path $Previous 'plan.json'
    if (-not (Test-Path -LiteralPath $planFile)) { throw 'there is no previous version to go back to' }
    $kept = [string](Read-Json $planFile).version
    if ((Get-InstalledVersion) -ne $kept) { throw "the previous version kept here is the one before $kept, which is not installed" }
    Say 'writing'
    $back = Restore-Previous
    Say "rolled back to $back"
    if (-not $NoRelaunch) { Say 'relaunch'; $script:Quiet = $true; $null = Start-Launcher }
    exit 0
  }

  if (-not $FromLocalZip) {
    if (-not $Version -or $Version -match '-') { throw '-Apply needs -Version vX.Y.Z, or -FromLocalZip' }
    $null = Get-VersionKey $Version
  }
  $stageRoot = Join-Path $UpdateDir $(if ($FromLocalZip) { 'local' } else { $Version })
  if (Test-Path -LiteralPath $stageRoot) { Remove-Item -LiteralPath $stageRoot -Recurse -Force }
  $null = [IO.Directory]::CreateDirectory($stageRoot)
  $from = Install-Release $stageRoot
  Remove-Item -LiteralPath $stageRoot -Recurse -Force -ErrorAction SilentlyContinue

  if (-not $NoRelaunch) {
    Say 'relaunch'
    $script:Quiet = $true
    $held.Dispose()   # the new launcher may start an update or a rollback while this script still watches it
    $held = $null
    # a new launcher that dies at once, or cannot start (antivirus), cannot repair anything: this script does it
    $why = ''
    try {
      $proc = Start-Launcher
      if ($proc.WaitForExit(20000) -and $proc.ExitCode -ne 0) { $why = "closed with exit code $($proc.ExitCode)" }
    } catch { $why = "could not be started ($($_.Exception.Message))" }
    if ($why) {
      $held = Lock-Update
      $null = Restore-Previous
      Write-Text (Join-Path $Logs 'update_failed') "The new version $why right after the update: $from was put back.`n"
      $LauncherPid = 0
      $null = Start-Launcher
      exit 1
    }
  }
  exit 0
} catch {
  $script:Quiet = $false
  Say "error: $($_.Exception.Message)"
  if ($stageRoot -and (Test-Path -LiteralPath $stageRoot)) { Remove-Item -LiteralPath $stageRoot -Recurse -Force -ErrorAction SilentlyContinue }
  exit 1
} finally {
  if ($held) { $held.Dispose() }
}
