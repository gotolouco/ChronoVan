# Phase 2 job: parse every .ps1 in tools\, tools\lib\ and launcher\ with PowerShell's own parser and report syntax errors. Starts nothing, changes nothing. Exit 0 if all parse, 1 if any does not.
. (Join-Path $PSScriptRoot 'lib\common.ps1')
$Root = Assert-Project   # (no Assert-NativLock here: CI has no tools\nativ checkout)
$bad = 0
$files = @('tools', 'tools\lib', 'launcher' | ForEach-Object { Get-ChildItem (Join-Path $Root $_) -Filter '*.ps1' -File })   # (not tools\archive: superseded probes)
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
