<#
 seed-check.ps1: turn "the run found a function the analysis missed" into the line to paste in overrides\<TitleId>\pack.toml.

 When a game run stops at code the build does not have, vitarecomp prints
   the run found a function the analysis missed: 0x8165924c thumb in seeds.txt (re-run analyze, recompile, build)
 and the game closes with exit code 2. This reads that line, keeps the pack's current FUNCTION_SEEDS and appends the new
 address (never duplicated, never reordered), prints the whole line and writes it to logs\seed_suggestion.txt.

   seed-check.ps1                 newest log with such a line: the game's session.log, then logs\*.log
   seed-check.ps1 -Log <file>     a log a player sent (the launcher's Log > Save as, or the game log)
   seed-check.ps1 -Apply          also change the pack on disk (UTF-8 without BOM, line endings kept), then run
                                  check-pack.ps1 -WorkingTree; if that fails the pack is put back. Commit is yours.
 A line that ends "in <module>.txt" is a firmware module's seed: it is listed but is not for the pack.
 This tool does not add the FUNCTION_SEEDS key; the pack already has it.
#>
[CmdletBinding()]
param([string]$Log = '', [string]$Version = '1.00', [switch]$Apply)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'lib\common.ps1')
$Root = Assert-Project
$Title = $script:Cfg.TitleId
$utf8 = New-Object System.Text.UTF8Encoding($false)
$pat = 'the run found a function the analysis missed: (0x[0-9A-Fa-f]+) (\w+) in (\S+)'
$pack = Join-Path $Root (Join-Path 'overrides' (Join-Path $Title 'pack.toml'))
if (-not (Test-Path -LiteralPath $pack)) { throw "no pack override: $pack" }

# ---- the log ----
if ($Log) {
  if (-not (Test-Path -LiteralPath $Log)) { throw "no such log: $Log" }
  $cands = @($Log)
} else {
  $cands = @()
  $sl = Join-Path $script:P.RecompDir 'session.log'
  if (Test-Path -LiteralPath $sl) { $cands += $sl }
  if (Test-Path -LiteralPath $script:P.LogDir) {
    $cands += @(Get-ChildItem -LiteralPath $script:P.LogDir -Filter '*.log' -File | Sort-Object LastWriteTime -Descending |
                Select-Object -First 15 | ForEach-Object { $_.FullName })
  }
}
$found = $null; $used = ''
foreach ($f in $cands) {
  $t = Get-Content -LiteralPath $f -Raw -Encoding UTF8
  if (-not $t) { continue }
  $mm = [regex]::Matches($t, $pat)
  if ($mm.Count -gt 0) { $found = $mm; $used = $f; break }
}
if (-not $used) { Write-Host ("FAIL no 'the run found a function the analysis missed' line in: " + ($cands -join ', ')); exit 1 }
Write-Host ("log: $used (" + (Get-Item -LiteralPath $used).LastWriteTime + ")")

# ---- the pack's current seeds ----
$text = Get-Content -LiteralPath $pack -Raw -Encoding UTF8
$rx = New-Object System.Text.RegularExpressions.Regex('(?m)^(FUNCTION_SEEDS\s*=\s*")([^"\r\n]*)(")')
$pm = $rx.Match($text)
if (-not $pm.Success) { Write-Host 'FAIL the pack has no FUNCTION_SEEDS line; this tool does not add keys: add the first one by hand'; exit 1 }
$cur = @($pm.Groups[2].Value -split '\s+' | Where-Object { $_ })

function Get-SeedKey([string]$word) {
  try { return ([Convert]::ToInt64(($word -split ':')[0].Substring(2), 16)).ToString('x') } catch { return $word.ToLower() }
}
$have = @{}
foreach ($w in $cur) { $have[(Get-SeedKey $w)] = $true }

$add = New-Object System.Collections.Generic.List[string]
$notes = New-Object System.Collections.Generic.List[string]
foreach ($m in $found) {
  $word = $m.Groups[1].Value + ':' + $m.Groups[2].Value
  $where = $m.Groups[3].Value
  if ($where -ne 'seeds.txt') { $notes.Add("not for the pack: $word is an offset in $where, a firmware module's seed (report it to Project Nativ)"); continue }
  $k = Get-SeedKey $word
  if ($have.ContainsKey($k)) { $notes.Add("already in the pack (or listed twice): $word"); continue }
  $have[$k] = $true
  $add.Add($word)
}

$val = (@($cur) + @($add)) -join ' '
$line = 'FUNCTION_SEEDS = "' + $val + '"'
New-Item -ItemType Directory -Force $script:P.LogDir | Out-Null
[IO.File]::WriteAllText((Join-Path $script:P.LogDir 'seed_suggestion.txt'), $line + "`r`n", $utf8)
foreach ($n in $notes) { Write-Host "WARN $n" }
if ($add.Count -eq 0) { Write-Host 'nothing new to add: the pack has every address in that log'; Write-Host $line; exit 0 }
Write-Host ("new: " + ($add -join ' '))
Write-Host $line
Write-Host '(also in logs\seed_suggestion.txt)'
if (-not $Apply) { Write-Host 'Paste it over the FUNCTION_SEEDS line of overrides\<TitleId>\pack.toml, or run again with -Apply.'; exit 0 }

# ---- -Apply: the same line, written without a BOM, then checked ----
$newText = $rx.Replace($text, ('${1}' + $val + '${3}'), 1)
$nameRx = '(?m)^NAME\s*=.*$'
if ([regex]::Match($newText, $nameRx).Value -ne [regex]::Match($text, $nameRx).Value) { throw 'NAME would change: nothing was written' }
[IO.File]::WriteAllText($pack, $newText, $utf8)
$b = [IO.File]::ReadAllBytes($pack)
if ($b.Length -ge 3 -and $b[0] -eq 0xEF -and $b[1] -eq 0xBB -and $b[2] -eq 0xBF) {
  [IO.File]::WriteAllText($pack, $text, $utf8)
  throw 'the pack got a BOM: it was put back'
}
$global:LASTEXITCODE = $null
& (Join-Path $PSScriptRoot 'check-pack.ps1') -WorkingTree -Version $Version
if ($LASTEXITCODE -ne 0) {
  [IO.File]::WriteAllText($pack, $text, $utf8)
  throw 'the pack check failed after the change: the pack was put back'
}
Write-Host "applied to $pack. Review git diff, commit it, then rebuild."
