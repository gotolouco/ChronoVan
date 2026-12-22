# Shared helpers for the tools\ scripts. Dot-source it: . (Join-Path $PSScriptRoot 'lib\common.ps1')
# Compatible with Windows PowerShell 5.1 (runner, jogar.bat and CI use 5.1).
Set-StrictMode -Version Latest

# The launcher reads this output through a pipe. Windows PowerShell writes it in the console's code page (850 here), which
# breaks accents in its own messages: send UTF-8. No console, no change.
try { [Console]::OutputEncoding = New-Object System.Text.UTF8Encoding($false) } catch { }

$script:Root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)

function Assert-Project {
    if (-not (Test-Path (Join-Path $script:Root 'project.psd1')) -or
        -not (Test-Path (Join-Path $script:Root '.chronovan'))) {
        throw "not the ChronoVan root: $script:Root"
    }
    $script:Cfg = Import-PowerShellDataFile (Join-Path $script:Root 'project.psd1')
    if (-not $script:Cfg.TitleId) { throw 'project.psd1 has no TitleId' }

    # full paths are resolved here, never in the .psd1
    $lib = Join-Path $env:LOCALAPPDATA $script:Cfg.LibraryLeaf
    $script:P = @{
        Root       = $script:Root
        NativPath  = Join-Path $script:Root $script:Cfg.NativPath
        Library    = $lib
        RecompDir  = Join-Path $lib (Join-Path 'decrypted' (Join-Path $script:Cfg.TitleId 'recomp'))
        PackPath   = Join-Path $lib (Join-Path 'packs' (Join-Path $script:Cfg.TitleId 'pack.toml'))
        SaveDir    = Join-Path $script:Root $script:Cfg.SaveDir
        LogDir     = Join-Path $script:Root $script:Cfg.LogDir
        BuildsFile = Join-Path $script:Root $script:Cfg.BuildsFile
    }
    # the portable Git that tools\setup.ps1 installs: first on PATH for this script and everything it starts
    $git = Join-Path $script:Root 'tools\git\cmd'
    if ((Test-Path -LiteralPath $git) -and -not ($env:PATH -like "$git;*")) { $env:PATH = "$git;$env:PATH" }
    return $script:Root
}

# A venv stores the absolute path of the Python it was made from (pyvenv.cfg, "home ="). After the ChronoVan folder is moved
# or renamed that Python is gone, and the venv's python.exe exits 103 ("did not find executable"): point home at the Python
# that moved with the folder. Only when the old one is gone: a venv made from a system Python that is still there is left alone.
function Repair-VenvHome {
    param([Parameter(Mandatory)][string]$VenvDir, [Parameter(Mandatory)][string]$PythonDir)
    $venvIni = Join-Path $VenvDir 'pyvenv.cfg'
    if (-not (Test-Path -LiteralPath $venvIni) -or -not (Test-Path -LiteralPath (Join-Path $PythonDir 'python.exe'))) { return }
    $utf8 = New-Object System.Text.UTF8Encoding($false)   # no BOM: it would become part of the first key
    $text = [IO.File]::ReadAllText($venvIni, $utf8)
    $line = [regex]::Match($text, '(?m)^home[ \t]*=[ \t]*([^\r\n]*)')
    if (-not $line.Success) { return }
    $old = $line.Groups[1]
    # (not Join-Path: in 5.1 it throws when the old path's drive is gone)
    if ([IO.File]::Exists([IO.Path]::Combine($old.Value, 'python.exe'))) { return }
    # (not -replace: a "$" in a folder name would be read as a group reference)
    $text = $text.Substring(0, $old.Index) + $PythonDir + $text.Substring($old.Index + $old.Length)
    try { [IO.File]::WriteAllText($venvIni, $text, $utf8) }
    catch { throw "the ChronoVan folder was moved and $venvIni could not be updated: $($_.Exception.Message)" }
    Write-Host "the ChronoVan folder was moved: $venvIni now points at $PythonDir"
}

function Get-Python {
    $c = @((Join-Path $script:P.NativPath '.venv\Scripts\python.exe'),
           (Join-Path $script:P.Root '.venv\Scripts\python.exe')) |
        Where-Object { Test-Path $_ } | Select-Object -First 1
    if (-not $c) { throw 'no .venv python found (see docs/BUILDING.md section 3)' }
    Repair-VenvHome -VenvDir (Split-Path -Parent (Split-Path -Parent $c)) -PythonDir (Join-Path $script:P.NativPath 'python')
    return $c
}

function Assert-NativLock {
    # tools\nativ.lock is key=value (E-13), not a .psd1, so it is read with ConvertFrom-StringData
    $lock = ConvertFrom-StringData (Get-Content (Join-Path $script:P.Root 'tools\nativ.lock') -Raw -ErrorAction Stop)
    if (-not $lock['Commit']) { throw 'tools\nativ.lock has no Commit' }
    $out = & git -C $script:P.NativPath rev-parse HEAD 2>$null
    if ($LASTEXITCODE -ne 0 -or -not $out) { throw "cannot read the Nativ commit in $($script:P.NativPath) (git missing, or not a checkout)" }
    $head = "$out".Trim()
    if ($head -ne $lock['Commit']) { throw "Nativ is at $head, the lock requires $($lock['Commit'])" }
}

function Get-Build {
    param([Parameter(Mandatory)][string]$Name)
    $b = (Get-Content $script:P.BuildsFile -Raw | ConvertFrom-Json).builds |
        Where-Object { $_.name -eq $Name }
    if (-not $b) { throw "unknown build: $Name" }
    return $b
}

function Use-Build {
    param([Parameter(Mandatory)][string]$Name)
    $null = Get-Build $Name
    $src = Join-Path $script:P.Root "out\$Name"
    if (-not (Test-Path $src)) { throw "missing build: $src" }
    New-Item -ItemType Directory -Force $script:P.RecompDir | Out-Null
    Copy-Item (Join-Path $src '*') $script:P.RecompDir -Force -ErrorAction Stop
}

function Set-GamePack {
    # overrides\<TitleId>\pack.toml over the generated pack (B-06); without it, the older regex edit (libsmart in MODULES, no GENERATED)
    $override = Join-Path $script:P.Root (Join-Path 'overrides' (Join-Path $script:Cfg.TitleId 'pack.toml'))
    if (Test-Path -LiteralPath $override) { Copy-Item -LiteralPath $override $script:P.PackPath -Force -ErrorAction Stop; return }
    Write-Warning "no ${override}: falling back to the regex edit of the generated pack"
    $utf8 = New-Object System.Text.UTF8Encoding($false)
    $txt = [IO.File]::ReadAllText($script:P.PackPath, $utf8)
    if ($txt -notmatch '(?m)^MODULES\s*=.*libsmart') {
        $lines = $txt -split "`r?`n" | Where-Object { $_ -notmatch '^GENERATED' }
        $txt = ($lines -join "`n") -replace '(?m)^MODULES\s*=.*$', 'MODULES = "libc libgxm_es4 libgpu_es4 libfios2 libsmart"'
        [IO.File]::WriteAllText($script:P.PackPath, $txt, $utf8)
    }
}

function Invoke-Stage {
    param(
        [Parameter(Mandatory)][string]$Name,
        [Parameter(Mandatory)][string[]]$StageArgs,
        [hashtable]$Env = @{}
    )
    $log = Join-Path $script:P.LogDir "20_$Name.log"
    $t0 = Get-Date
    foreach ($k in $Env.Keys) { Set-Item "env:$k" $Env[$k] }
    $py = Get-Python
    Push-Location $script:P.NativPath
    # (in 5.1 a native stderr line under ErrorActionPreference 'Stop' ends the caller before the log is written: keep 'Continue' here)
    $eap = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
    try {
        & $py 'pipeline\vitarecomp.py' @StageArgs *> $log
        $rc = $LASTEXITCODE
    } finally {
        $ErrorActionPreference = $eap
        Pop-Location
        foreach ($k in $Env.Keys) { Remove-Item "env:$k" -ErrorAction SilentlyContinue }
    }
    "$Name`t$([int]((Get-Date) - $t0).TotalSeconds)s`texit=$rc" |
        Add-Content (Join-Path $script:P.LogDir '20_stage_times.tsv')
    if ($rc -ne 0) { throw "stage $Name failed (exit $rc), see $log" }
}
