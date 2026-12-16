# Phase 2 reseed (D20): vitarecomp analyze, recompile, build for the title in project.psd1 on the Windows PC, so the function the analysis missed
# (seeds.txt, found by job 002) is compiled in. Stops at the first failing stage with exit 1 (the stage's own code is in the message and 20_stage_times.tsv). It does NOT copy the old
# build over the library. On success the new build is copied to out\<TitleId>_seed1. Rollback: D20 in DECISIONS.md. Run by tools\runner.ps1.
$ErrorActionPreference = 'Continue'
. (Join-Path $PSScriptRoot 'lib\common.ps1')
$Root = Assert-Project
Assert-NativLock
$Title = $script:Cfg.TitleId
$Lib = $script:P.Library
$Dst = $script:P.RecompDir
New-Item -ItemType Directory -Force $Dst | Out-Null
$Pack = $script:P.PackPath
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
[Threading.Thread]::CurrentThread.CurrentCulture = [Globalization.CultureInfo]::InvariantCulture
$gh = Join-Path $Dst 'game_host.exe'
if (Test-Path $gh) { Write-Host ("before: game_host.exe sha256 " + (Get-FileHash $gh -Algorithm SHA256).Hash) }
Write-Host ("seeds.txt: " + ((Get-Content (Join-Path $Lib "decrypted\$Title\analysis\seeds.txt") -ErrorAction SilentlyContinue) -join ' | '))
foreach ($st in 'analyze', 'recompile', 'build') {
  try { Invoke-Stage -Name "reseed_$st" -StageArgs @($st, $Title) }
  catch { Write-Host "$($_.Exception.Message), stopping"; exit 1 }
}
if (Test-Path $gh) { Write-Host ("after: game_host.exe sha256 " + (Get-FileHash $gh -Algorithm SHA256).Hash + ", " + (Get-Item $gh).Length + " bytes, " + (Get-Item $gh).LastWriteTime.ToString('s')) }
$New = Join-Path $Root "out\${Title}_seed1"
New-Item -ItemType Directory -Force $New | Out-Null
Get-ChildItem $Dst -File | Where-Object { $_.Name -match '\.(exe|img|dll)$' } | ForEach-Object { Copy-Item $_.FullName (Join-Path $New $_.Name) -Force }
Write-Host ("copied to " + $New + ": " + (@(Get-ChildItem $New -File).Count) + " files")
Write-Host 'done. reseed finished, exit=0'
exit 0
