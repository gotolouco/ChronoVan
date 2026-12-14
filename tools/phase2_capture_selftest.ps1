# Phase 2 job (D41): self-test of the screenshot and save-copy helper that tools\phase2_play_manual.ps1 starts while you play. No game runs. It cuts the helper's script block out of that file, runs it as a job against temporary folders with a fake shot (a copy of out\shots\still_off\shot_02300.ppm) and a fake save, then checks that a PNG and save copies appear. Exit 0 when all checks pass. Run by tools\runner.ps1 (D19).
$ErrorActionPreference = 'Continue'
$Root = 'C:\Users\Goto\Documents\sly4_pc'
$Py = @((Join-Path $Root 'tools\nativ\.venv\Scripts\python.exe'), (Join-Path $Root '.venv\Scripts\python.exe')) | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $Py) { Write-Error 'no .venv python found'; exit 2 }
$src = Join-Path $Root 'tools\phase2_play_manual.ps1'
$text = [IO.File]::ReadAllText($src)
$m = [regex]::Match($text, '(?s)\$collect = \{(.*?)\r?\n\}\r?\n\$stopFile')
if (-not $m.Success) { Write-Error 'helper block not found in phase2_play_manual.ps1'; exit 2 }
$collect = [scriptblock]::Create($m.Groups[1].Value)
$tmp = Join-Path $env:TEMP ('sly4_selftest_' + (Get-Date -Format 'HHmmss'))
$rec = Join-Path $tmp 'recomp'; $cap = Join-Path $tmp 'cap'; $sd = Join-Path $rec 'fs\savedata0'; $copies = Join-Path $tmp 'copies'
New-Item -ItemType Directory -Force $rec, $cap, $sd | Out-Null
Set-Content (Join-Path $sd 'data0001.bin') 'old save' -Encoding ASCII
$stop = Join-Path $tmp 'stop'
$job = Start-Job -ScriptBlock $collect -ArgumentList $rec, $cap, $sd, $copies, $Py, (Join-Path $Root 'tools\ppm2png.py'), $stop, $true
Start-Sleep -Seconds 3
Copy-Item (Join-Path $Root 'out\shots\still_off\shot_02300.ppm') (Join-Path $rec 'shot_00300.ppm')
Start-Sleep -Seconds 1
Set-Content (Join-Path $sd 'data0001.bin') 'new save' -Encoding ASCII    # a save written while playing
Start-Sleep -Seconds 22
New-Item -ItemType File -Force $stop | Out-Null
$null = Wait-Job $job -Timeout 60
Receive-Job $job -ErrorAction SilentlyContinue | Out-Null
Remove-Job $job -Force -ErrorAction SilentlyContinue
$png = @(Get-ChildItem $cap -Filter '*.png' -ErrorAction SilentlyContinue)
$left = @(Get-ChildItem $rec -Filter 'shot_*.ppm' -ErrorAction SilentlyContinue)
$dirs = @(Get-ChildItem $copies -Directory -ErrorAction SilentlyContinue | ForEach-Object { $_.Name })
Write-Host ("png files: " + ($png | ForEach-Object { $_.Name + ' ' + $_.Length }) -join ', ')
Write-Host ("ppm left behind: " + $left.Count)
Write-Host ("save copies: " + ($dirs -join ', '))
$ok = $true
if ($png.Count -ne 1 -or $png[0].Length -lt 1000) { Write-Host 'FAIL: expected one PNG'; $ok = $false }
if ($left.Count -ne 0) { Write-Host 'FAIL: the PPM was not removed'; $ok = $false }
if (-not ($dirs -match '^save_01_')) { Write-Host 'FAIL: no save_01 copy for the save written during play'; $ok = $false }
if (-not ($dirs -contains 'save_final')) { Write-Host 'FAIL: no save_final copy'; $ok = $false }
$c = Get-ChildItem $copies -Directory | Where-Object { $_.Name -like 'save_01_*' } | Select-Object -First 1
if ($c -and ((Get-Content (Join-Path $c.FullName 'data0001.bin') -Raw) -notmatch 'new save')) { Write-Host 'FAIL: save_01 does not hold the new save'; $ok = $false }
Remove-Item $tmp -Recurse -Force -ErrorAction SilentlyContinue
if ($ok) { Write-Host 'done. capture helper self-test passed'; exit 0 } else { exit 1 }
