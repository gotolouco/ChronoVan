<#
 check-pack.ps1: the release gate for overrides\<TitleId>\pack.toml. Exit 0 if the pack passes; otherwise one "FAIL <reason>"
 line and exit 1. Nothing is changed.

 It reads the pack the way the release zip holds it (git HEAD, because the zip is `git archive HEAD`) and checks it with
 Nativ's own packconf through tools\check_pack.py: it parses for every version, FUNCTION_SEEDS holds at least one
 "0x<hex>:<kind>" word (the functions the static analysis misses: without them a clean install can stop with exit code 2),
 MODULES holds libsmart, and there is no GENERATED setting.

   check-pack.ps1                  the committed pack: what the zip will hold
   check-pack.ps1 -WorkingTree     the file on disk (after seed-check.ps1 -Apply, before the commit)
   check-pack.ps1 -Ref <ref>       another commit or tag
   -Version 1.00                   the game version whose settings are checked
#>
[CmdletBinding()]
param([string]$Version = '1.00', [string]$Ref = 'HEAD', [switch]$WorkingTree)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'lib\common.ps1')
$Root = Assert-Project
$Title = $script:Cfg.TitleId
$Py = Get-Python
if (-not (Get-Command git -ErrorAction SilentlyContinue)) { Write-Host 'FAIL git is not on PATH (the check reads the pack from git)'; exit 1 }

$argList = @((Join-Path $PSScriptRoot 'check_pack.py'), $Root, (Join-Path $script:P.NativPath 'pipeline'), "overrides/$Title/pack.toml", $Version)
if ($WorkingTree) { $argList += '--worktree' } else { $argList += @('--ref', $Ref) }

$eap = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
$global:LASTEXITCODE = $null
try {
  & $Py @argList 2>&1 | ForEach-Object { Write-Host "$_" }
  $code = $LASTEXITCODE
} finally { $ErrorActionPreference = $eap }
if ($code -ne 0) { Write-Host 'check-pack: the pack did not pass'; exit 1 }   # also when Python did not start ($null)
exit 0
