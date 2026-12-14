# Phase 0 toolchain probe. Read-only. Writes logs\toolchain_probe.txt.
# Run from project root:  powershell -ExecutionPolicy Bypass -File .\tools\probe_toolchain.ps1
$ErrorActionPreference = 'Continue'
$root = Split-Path -Parent $PSScriptRoot
$out  = Join-Path $root 'logs\toolchain_probe.txt'
$lines = @("probe: $(Get-Date -Format o)", "host: $env:COMPUTERNAME")

function Probe($name, $verArgs) {
    $cmd = Get-Command $name -ErrorAction SilentlyContinue | Select-Object -First 1
    if (-not $cmd) { return "MISSING  $name" }
    $v = ''
    if ($verArgs) { try { $v = (& $cmd.Source @verArgs 2>&1 | Select-Object -First 1) -join '' } catch { $v = "version query failed: $_" } }
    return "FOUND    $name  ->  $($cmd.Source)  |  $v"
}

$lines += '== PATH tools'
$lines += Probe 'git' @('--version')
$lines += Probe 'python' @('--version')
$lines += Probe 'py' @('--version')
$lines += Probe 'python3' @('--version')
$lines += Probe 'cmake' @('--version')
$lines += Probe 'ninja' @('--version')
$lines += Probe 'cl' @()
$lines += Probe 'clang' @('--version')
$lines += Probe 'clang-cl' @('--version')
$lines += Probe 'llvm-readelf' @('--version')
$lines += Probe 'llvm-objdump' @('--version')
$lines += Probe 'pkg2zip' @()
$lines += Probe 'Vita3K' @()
$lines += Probe 'psvpfsparser' @()
$lines += Probe 'bash' @('--version')
$lines += Probe 'wsl' @('--status')

$lines += '== Visual Studio (vswhere)'
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (Test-Path $vswhere) {
    $lines += (& $vswhere -all -products * -property installationPath 2>&1)
    $lines += (& $vswhere -all -products * -find 'VC\Tools\MSVC\*\bin\Hostx64\x64\cl.exe' 2>&1)
} else { $lines += "vswhere not found at $vswhere" }

$lines += '== LLVM install dir'
foreach ($p in @("$env:ProgramFiles\LLVM\bin\clang.exe", "$env:ProgramFiles\LLVM\bin\llvm-readelf.exe")) {
    $lines += "$(if (Test-Path $p) {'FOUND  '} else {'MISSING'})  $p"
}

$lines += '== Vita tools / firmware search (names only, depth 4)'
$roots = @("$env:USERPROFILE\Downloads", "$env:USERPROFILE\Desktop", "$env:USERPROFILE\Documents", "$env:USERPROFILE\scoop\apps", "$env:APPDATA\Vita3K", "$env:LOCALAPPDATA\Vita3K")
foreach ($r in $roots) {
    if (-not (Test-Path $r)) { continue }
    Get-ChildItem -Path $r -Recurse -Depth 4 -ErrorAction SilentlyContinue -Include 'pkg2zip*','Vita3K*.exe','PSVUPDAT.PUP','*.PUP','psvpfsparser*','vitarecomp*' |
        Where-Object { $_.FullName -notlike '*\sly2_pc\*' } |
        ForEach-Object { $lines += "$($_.FullName)  ($($_.Length) bytes)" }
}

$lines += '== PKG header (magic @0x00, content_id @0x30)'
Get-ChildItem (Join-Path $root 'pkg') -Filter *.pkg -File | ForEach-Object {
    $fs = [IO.File]::OpenRead($_.FullName); $b = New-Object byte[] 0x60; [void]$fs.Read($b,0,0x60); $fs.Close()
    $lines += "$($_.Name)  magic=$([BitConverter]::ToString($b[0..3]))  content_id=$([Text.Encoding]::ASCII.GetString($b,0x30,36))"
}

$lines += '== PKG hash (sha256, may take ~1 min)'
Get-ChildItem (Join-Path $root 'pkg') -File | ForEach-Object {
    $lines += "$($_.Name)  $($_.Length)  $((Get-FileHash $_.FullName -Algorithm SHA256).Hash)"
}

$lines | Set-Content -Encoding UTF8 $out
Write-Host "Wrote $out"
