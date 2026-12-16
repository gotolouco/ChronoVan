# Phase 2 job (D54, D68): build PCSA00068 with the shadow atlas patch (D52 a, b and the reduced c): patches\shadow_build\shadow_build.patch is applied on the Project Nativ base commit 1707e50 in tools\nativ, and the result is copied to out\PCSA00068_shadow. The five working-tree files that the patch touches are saved first and put back afterwards (hashes compared). out\PCSA00068_hotkey and out\PCSA00068_shadow are not touched. Exit code is vitarecomp's. Run by tools\runner.ps1 (D19).
# The diag switches (D36, D45, D48, D50) and the unbuilt F11 edits (D42) stay out of this build.
$ErrorActionPreference = 'Continue'
$Root = Split-Path -Parent $PSScriptRoot
$Nativ = Join-Path $Root 'tools\nativ'
$Lib  = Join-Path $env:LOCALAPPDATA 'ProjectNativ\Nativ\library'
$Py = @((Join-Path $Nativ '.venv\Scripts\python.exe'), (Join-Path $Root '.venv\Scripts\python.exe')) | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $Py) { Write-Error 'no .venv python found under tools\nativ or the project root'; exit 2 }
$Dst = Join-Path $Lib 'decrypted\PCSA00068\recomp'
$Src = Join-Path $Root 'out\PCSA00068_libsmart'   # the build with libsmart in MODULES (logs/20_libsmart_build.md)
New-Item -ItemType Directory -Force $Dst | Out-Null
$Pack = Join-Path $Lib 'packs\PCSA00068\pack.toml'
$Utf8 = New-Object System.Text.UTF8Encoding($false)
if (Test-Path "$Pack.bak") { Copy-Item "$Pack.bak" $Pack -Force } elseif (Test-Path $Pack) { Copy-Item $Pack "$Pack.bak" }
$txt = [IO.File]::ReadAllText($Pack, $Utf8)
if ($txt -notmatch '(?m)^MODULES\s*=.*libsmart') {
  $lines = $txt -split "`r?`n" | Where-Object { $_ -notmatch '^GENERATED' }
  $txt = ($lines -join "`n") -replace '(?m)^MODULES\s*=.*$', 'MODULES = "libc libgxm_es4 libgpu_es4 libfios2 libsmart"'
  [IO.File]::WriteAllText($Pack, $txt, $Utf8)
}
$env:TARGET = ''
$env:ATIV_DUMP = $Lib
$Logs = Join-Path $Root 'logs'
function Stage($name, $argsList, $extraEnv) {
  $t0 = Get-Date
  foreach ($k in $extraEnv.Keys) { Set-Item "env:$k" $extraEnv[$k] }
  $log = Join-Path $Logs ("20_$name.log")
  if (Test-Path $log) { $i = 1; while (Test-Path (Join-Path $Logs ("20_${name}_retry$i.log"))) { $i++ }; $log = Join-Path $Logs ("20_${name}_retry$i.log") }
  Push-Location $Nativ
  & $Py 'pipeline\vitarecomp.py' @argsList *> $log
  $rc = $LASTEXITCODE
  $script:LastRc = $rc
  Pop-Location
  foreach ($k in $extraEnv.Keys) { Remove-Item "env:$k" -ErrorAction SilentlyContinue }
  $secs = [int]((Get-Date) - $t0).TotalSeconds
  "$name`t${secs}s`texit=$rc`t$(Get-Date -Format s)" | Add-Content (Join-Path $Logs '20_stage_times.tsv')
  Write-Host "$name exit=$rc ${secs}s -> $log"
}
[Threading.Thread]::CurrentThread.CurrentCulture = [Globalization.CultureInfo]::InvariantCulture
$gh = Join-Path $Dst 'game_host.exe'
if (Test-Path $gh) { Write-Host ("before: game_host.exe sha256 " + (Get-FileHash $gh -Algorithm SHA256).Hash) }
Write-Host ("seeds.txt: " + ((Get-Content (Join-Path $Lib 'decrypted\PCSA00068\analysis\seeds.txt') -ErrorAction SilentlyContinue) -join ' | '))
$Rt = Join-Path $Nativ 'runtime'
$BaseCommit = '1707e5053045694b11986464cfa5819efdcf0e70'   # the Nativ commit that the patches in patches\ are made against
$Patch = Join-Path $Root 'patches\shadow_build\shadow_build.patch'
$Saved = Join-Path $Root 'tools\patches\shadow\saved'
$Map = @(@('gfx_gpu.c','gfx'), @('gfx_soft.c','gfx'), @('gfx_coverage.c','debug'), @('window.c','ui'), @('overlay.cpp','ui'))
if (-not (Test-Path -LiteralPath $Patch)) { Write-Error ('patch not found: ' + $Patch); exit 2 }
& git -C $Nativ cat-file -e "$BaseCommit^{commit}" 2>$null
if ($LASTEXITCODE -ne 0) { Write-Error "Nativ commit $BaseCommit not found in $Nativ"; exit 2 }
function Restore-Tree {
  foreach ($m in $Map) {
    $sv = Join-Path $Saved $m[0]; $wt = Join-Path $Rt ($m[1] + '\' + $m[0])
    if (Test-Path $sv) { Copy-Item $sv $wt -Force; (Get-Item $wt).LastWriteTime = Get-Date; $ok = (Get-FileHash $sv).Hash -eq (Get-FileHash $wt).Hash; Write-Host ("restored " + $m[0] + " ok=" + $ok) }
  }
}
New-Item -ItemType Directory -Force $Saved | Out-Null
foreach ($m in $Map) {
  $sv = Join-Path $Saved $m[0]; $wt = Join-Path $Rt ($m[1] + '\' + $m[0])
  if (Test-Path $sv) { Write-Error ("saved copy of " + $m[0] + " already exists (an earlier run did not restore?): " + $sv); exit 3 }
}
foreach ($m in $Map) { Copy-Item (Join-Path $Rt ($m[1] + '\' + $m[0])) (Join-Path $Saved $m[0]) -Force }
try {
# the base sources of those files, worktree only (the index of tools\nativ is not touched), then the shadow patch on top; whitespace is ignored so a CRLF checkout applies too
$rel = $Map | ForEach-Object { 'runtime/' + $_[1] + '/' + $_[0] }
& git -C $Nativ restore "--source=$BaseCommit" --worktree -- $rel
if ($LASTEXITCODE -ne 0) { throw "git restore of the base sources failed (exit $LASTEXITCODE)" }
& git -C $Nativ apply --ignore-whitespace $Patch
if ($LASTEXITCODE -ne 0) { throw 'shadow_build.patch does not apply on the base commit' }
foreach ($m in $Map) { $wt = Join-Path $Rt ($m[1] + '\' + $m[0]); (Get-Item $wt).LastWriteTime = Get-Date }   # (a fresh mtime: the build recompiles what changed)
$script:LastRc = 0
foreach ($st in 'build') {
  Stage "shadowbuild_$st" @($st, 'PCSA00068') @{}
  if ($script:LastRc -ne 0) { Write-Host "stage $st failed with exit $script:LastRc, stopping"; Restore-Tree; exit $script:LastRc }
}
if (Test-Path $gh) { Write-Host ("after: game_host.exe sha256 " + (Get-FileHash $gh -Algorithm SHA256).Hash + ", " + (Get-Item $gh).Length + " bytes, " + (Get-Item $gh).LastWriteTime.ToString('s')) }
$New = Join-Path $Root 'out\PCSA00068_shadow'
New-Item -ItemType Directory -Force $New | Out-Null
Get-ChildItem $Dst -File | Where-Object { $_.Name -match '\.(exe|img|dll)$' } | ForEach-Object { Copy-Item $_.FullName (Join-Path $New $_.Name) -Force }
Write-Host ("copied to " + $New + ": " + (@(Get-ChildItem $New -File).Count) + " files")
} finally { Restore-Tree; Get-ChildItem $Saved -File | Remove-Item -Force }
Write-Host 'done. shadow build finished, exit=0'
exit 0
