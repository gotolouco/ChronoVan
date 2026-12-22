# Phase 2 job: parse every tools\phase2_*.ps1 and tools\runner.ps1 with PowerShell's own parser and report syntax errors. Starts nothing, changes nothing. Exit 0 if all parse, 1 if any does not.
. (Join-Path $PSScriptRoot 'lib\common.ps1')
$Root = Assert-Project   # (no Assert-NativLock here: CI has no tools\nativ checkout)
$bad = 0
$files = @(Get-ChildItem (Join-Path $Root 'tools') -Filter 'phase2_*.ps1' -File) + @(Get-Item (Join-Path $Root 'tools\runner.ps1')) + @(Get-ChildItem (Join-Path $Root 'tools\lib') -Filter '*.ps1' -File) + @(Get-Item (Join-Path $Root 'tools\build.ps1')) + @(Get-Item (Join-Path $Root 'tools\collect-diagnostics.ps1')) + @(Get-Item (Join-Path $Root 'tools\bench.ps1')) + @(Get-Item (Join-Path $Root 'tools\setup.ps1')) + @(Get-Item (Join-Path $Root 'tools\check-pack.ps1')) + @(Get-Item (Join-Path $Root 'tools\release.ps1')) + @(Get-Item (Join-Path $Root 'tools\seed-check.ps1')) + @(Get-Item (Join-Path $Root 'tools\selftest_venv_home.ps1')) + @(Get-Item (Join-Path $Root 'tools\update.ps1')) + @(Get-Item (Join-Path $Root 'tools\selftest_update.ps1'))
foreach ($f in $files) {
  $tokens = $null; $errs = $null
  [void][System.Management.Automation.Language.Parser]::ParseFile($f.FullName, [ref]$tokens, [ref]$errs)
  if ($errs -and $errs.Count -gt 0) {
    $bad++
    Write-Host ("PARSE ERRORS in {0}: {1}" -f $f.Name, $errs.Count)
    foreach ($e in ($errs | Select-Object -First 3)) { Write-Host ("  line {0}: {1}" -f $e.Extent.StartLineNumber, $e.Message) }
  } else { Write-Host ("ok  {0}" -f $f.Name) }
}
Write-Host ("checked {0} files, {1} with errors" -f $files.Count, $bad)
if ($bad -gt 0) { exit 1 } else { exit 0 }
