<#
 tools\collect-diagnostics.ps1 - packs what a bug report needs into one ZIP (AUDIT B-08, E-15). Compatible with Windows PowerShell 5.1.
   powershell -ExecutionPolicy Bypass -File tools\collect-diagnostics.ps1
 The ZIP (out\diag_<stamp>.zip) holds: session.log and the *.json reports of the game folder, the GPU / driver and CPU names,
 the SHA-256 of the play build's game_host.exe (the build with status "play" in builds.json) and tools\nativ.lock.
 No save, no screenshot and no game file goes into it. Your home folder in the text files is replaced by %USERPROFILE%;
 read the ZIP before you attach it anyway.
#>
. "$PSScriptRoot\lib\common.ps1"
$root = Assert-Project
$stamp = Get-Date -Format 'yyyyMMdd_HHmmss'
$out = Join-Path $root "out\diag_$stamp.zip"
$tmp = New-Item -ItemType Directory -Force (Join-Path $env:TEMP "chronovan_diag_$stamp") | Select-Object -ExpandProperty FullName
Copy-Item (Join-Path $script:P.RecompDir 'session.log') $tmp -ErrorAction SilentlyContinue
Copy-Item (Join-Path $script:P.RecompDir '*.json') $tmp -ErrorAction SilentlyContinue
Get-CimInstance Win32_VideoController | Select-Object Name, DriverVersion | Out-File (Join-Path $tmp 'gpu.txt') -Encoding utf8
Get-CimInstance Win32_Processor | Select-Object Name | Out-File (Join-Path $tmp 'cpu.txt') -Encoding utf8
$play = @((Get-Content $script:P.BuildsFile -Raw | ConvertFrom-Json).builds | Where-Object { $_.status -eq 'play' })
if ($play.Count -gt 0) {
  $exe = Join-Path $root ("out\" + $play[0].name + "\game_host.exe")
  if (Test-Path $exe) { ($play[0].name + ' ' + (Get-FileHash $exe -Algorithm SHA256).Hash) | Out-File (Join-Path $tmp 'build.txt') -Encoding utf8 }
}
Copy-Item (Join-Path $root 'tools\nativ.lock') $tmp
# local paths: the home folder (with your user name) becomes %USERPROFILE% in every text file, in both slash forms
$homeB = $env:USERPROFILE.TrimEnd('\'); $homeF = $homeB.Replace('\', '/')
$utf8 = New-Object System.Text.UTF8Encoding($false)
Get-ChildItem $tmp -File | Where-Object { @('.log', '.json', '.txt', '.lock') -contains $_.Extension.ToLower() } | ForEach-Object {
  $t = [IO.File]::ReadAllText($_.FullName)
  $t2 = [regex]::Replace($t, [regex]::Escape($homeB), '%USERPROFILE%', 'IgnoreCase')
  $t2 = [regex]::Replace($t2, [regex]::Escape($homeF), '%USERPROFILE%', 'IgnoreCase')
  if ($t2 -ne $t) { [IO.File]::WriteAllText($_.FullName, $t2, $utf8) }
}
New-Item -ItemType Directory -Force (Split-Path -Parent $out) | Out-Null
Compress-Archive -Path (Join-Path $tmp '*') -DestinationPath $out
Remove-Item $tmp -Recurse -Force -ErrorAction SilentlyContinue
Write-Host "attach this to the bug report: $out"
