<#
 tools\collect-diagnostics.ps1 - packs what a bug report needs into one ZIP (AUDIT B-08, E-15). Compatible with Windows PowerShell 5.1.
   powershell -ExecutionPolicy Bypass -File tools\collect-diagnostics.ps1
 The ZIP (out\diag_<stamp>.zip) holds: session.log and the *.json reports of the game folder, the GPU / driver and CPU names,
 the SHA-256 of the play build's game_host.exe (the build with status "play" in builds.json) and tools\nativ.lock.
 No save, no screenshot and no game file goes into it. Read it before you attach it: session.log can show local paths.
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
New-Item -ItemType Directory -Force (Split-Path -Parent $out) | Out-Null
Compress-Archive -Path (Join-Path $tmp '*') -DestinationPath $out
Remove-Item $tmp -Recurse -Force -ErrorAction SilentlyContinue
Write-Host "attach this to the bug report: $out"
