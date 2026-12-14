# Phase 2 reseed (D20): vitarecomp analyze, recompile, build for PCSA00068 on the Windows PC, so the function the analysis missed
# (seeds.txt, found by job 002) is compiled in. Stops at the first failing stage; exit code is that stage's. It does NOT copy the old
# build over the library. On success the new build is copied to out\PCSA00068_seed1. Rollback: D20 in DECISIONS.md. Run by tools\runner.ps1.
$ErrorActionPreference = 'Continue'
$Root = 'C:\Users\Goto\Documents\sly4_pc'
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
$script:LastRc = 0
foreach ($st in 'analyze', 'recompile', 'build') {
  Stage "reseed_$st" @($st, 'PCSA00068') @{}
  if ($script:LastRc -ne 0) { Write-Host "stage $st failed with exit $script:LastRc, stopping"; exit $script:LastRc }
}
if (Test-Path $gh) { Write-Host ("after: game_host.exe sha256 " + (Get-FileHash $gh -Algorithm SHA256).Hash + ", " + (Get-Item $gh).Length + " bytes, " + (Get-Item $gh).LastWriteTime.ToString('s')) }
$New = Join-Path $Root 'out\PCSA00068_seed1'
New-Item -ItemType Directory -Force $New | Out-Null
Get-ChildItem $Dst -File | Where-Object { $_.Name -match '\.(exe|img|dll)$' } | ForEach-Object { Copy-Item $_.FullName (Join-Path $New $_.Name) -Force }
Write-Host ("copied to " + $New + ": " + (@(Get-ChildItem $New -File).Count) + " files")
Write-Host 'done. reseed finished, exit=0'
exit 0
