<#
 release.ps1 -Version v0.3.1: check the pack, then make the release zip (launcher\build.ps1 -Package).
 Stops before the zip if tools\check-pack.ps1 fails, so a release never leaves without its function seeds.
 The zip holds git HEAD: commit first. (launcher\build.ps1 -Package runs the same check by itself.)
#>
[CmdletBinding()]
param([Parameter(Mandatory = $true)][string]$Version)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
& (Join-Path $PSScriptRoot 'check-pack.ps1')
if ($LASTEXITCODE -ne 0) { throw 'release stopped: the pack check failed, no zip was made' }
& (Join-Path $root 'launcher\build.ps1') -Package -Version $Version
