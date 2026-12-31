<#
 tools\bench.ps1 - performance runs with the hardware recorded next to the numbers (AUDIT B-07). Compatible with Windows PowerShell 5.1.
   powershell -ExecutionPolicy Bypass -File tools\bench.ps1 -Mode paced      14000 frames, paced; the job 001 input (was phase2_fps_probe.ps1)
   powershell -ExecutionPolicy Bypass -File tools\bench.ps1 -Mode unpaced    16400 frames, fixed clock, unpaced from 13350 (was phase2_unpaced_probe.ps1)
   powershell -ExecutionPolicy Bypass -File tools\bench.ps1 -Mode stress     21900 frames from out\saves\autosave1, seed 4242, unpaced from 1900 (was phase2_stress_probe.ps1)
   -Build <name>   a build listed in builds.json (default: the one with status "play")
 Writes logs\bench_<mode>_<stamp>.csv (frame, wall seconds, fps per shot window, from the shot file times),
 logs\bench_<mode>_<stamp>.json (hardware, build and its SHA-256, Nativ commit, mode, exit code, fps mean / min / max from the
 measured frame on, frames over 40 ms from the runtime's "hitch N: frame F took T ms" lines), and copies test.log and gaps.json. Exit code is vitarecomp's.
 Unpaced and stress numbers from before 2026-12-26 are lower: they include a copy of every frame back from the GPU, and the graphics coverage record.
 tools\runner.ps1 only runs phase2_*.ps1 without parameters: run this one by hand, with the runner stopped.
#>
param([ValidateSet('paced', 'unpaced', 'stress')][string]$Mode = 'paced', [string]$Build = '')
$ErrorActionPreference = 'Continue'
. (Join-Path $PSScriptRoot 'lib\common.ps1')
$Root = Assert-Project
Assert-NativLock
$Title = $script:Cfg.TitleId
if (-not $Build) { $Build = @((Get-Content $script:P.BuildsFile -Raw | ConvertFrom-Json).builds | Where-Object { $_.status -eq 'play' })[0].name }
Use-Build $Build
Set-GamePack
$env:TARGET = ''
$env:ATIV_DUMP = $script:P.Library
[Threading.Thread]::CurrentThread.CurrentCulture = [Globalization.CultureInfo]::InvariantCulture

# ---- input of each mode (unchanged from the three probes) ----
$saves = ''
$extra = 'RECOMP_LOG_CTRL=0 RECOMP_HITCH_LOG=40'
if ($Mode -ne 'stress') {
  # START at 400, CIRCLE at 480, then START/CROSS alternating every 100 frames from 700, stopped after 11430
  $parts = @('400-440:8', '480-520:2000')
  for ($f = 700; $f -le 11400; $f += 100) {
    $mask = if ((($f - 700) / 100) % 2 -eq 0) { '8' } else { '4000' }
    $parts += ('{0}-{1}:{2}' -f $f, ($f + 30), $mask)
  }
}
if ($Mode -eq 'paced') { $frames = 14000; $timeout = 900; $every = 250; $from = 0 }
if ($Mode -eq 'unpaced') {
  # the stage A additions: autosave notice, free play, pause menu; left stick bytes lx,ly,rx,ry (128 centre, ly 0 up)
  foreach ($f in 13300, 13400, 13500, 13600) { $parts += ('{0}-{1}:4000' -f $f, ($f + 30)) }
  foreach ($f in 14000, 14200, 14400, 14600, 14800, 15000, 15200, 15400) { $parts += ('{0}-{1}:4000' -f $f, ($f + 10)) }
  $parts += '15500-15510:8000'; $parts += '15600-15610:1000'; $parts += '15700-15760:100'; $parts += '16000-16030:8'; $parts += '16150-16180:2000'
  $sticks = '13800-14500:128,0,128,128;14500-14700:255,0,128,128;14700-15500:128,0,128,128;15800-15900:128,255,128,128'
  $frames = 16400; $timeout = 1100; $every = 250; $from = 13350
  $extra += " RECOMP_CLOCK=fixed RECOMP_UNPACED=13350 RECOMP_INPUT_STICKS=$sticks"
}
if ($Mode -eq 'stress') {
  # the Load Game route, then from 1900 seeded play (seed 4242): a random button every 40 frames, a random stick direction every 60
  $parts = @('700-730:8', '800-830:8', '1000-1010:40', '1100-1110:4000', '1400-1410:4000', '1700-1710:4000')
  $rng = New-Object System.Random 4242
  $btn = @('4000', '8000', '2000', '1000', '100', '200')
  for ($f = 1900; $f -lt 21900; $f += 40) { $parts += ('{0}-{1}:{2}' -f $f, ($f + 10), $btn[$rng.Next(0, $btn.Count)]) }
  $dirs = @(@(128,0), @(255,0), @(255,128), @(255,255), @(128,255), @(0,255), @(0,128), @(0,0), @(128,128))
  $st = @()
  for ($f = 1900; $f -lt 21900; $f += 60) {
    $d = $dirs[$rng.Next(0, $dirs.Count)]
    $rx = 128; $ry = 128
    if ($rng.Next(0, 4) -eq 0) { $rx = $rng.Next(40, 216) }
    $st += ('{0}-{1}:{2},{3},{4},{5}' -f $f, ($f + 59), $d[0], $d[1], $rx, $ry)
  }
  $saves = Join-Path $script:P.SaveDir 'autosave1'
  if (-not (Test-Path (Join-Path $saves 'data0001.bin'))) { Write-Error "missing $saves (tools\phase2_savecap_probe.ps1 makes it)"; exit 2 }
  $frames = 21900; $timeout = 1200; $every = 500; $from = 1900
  $extra += " RECOMP_CLOCK=fixed RECOMP_UNPACED=1900 RECOMP_INPUT_STICKS=$($st -join ';')"
}
# without a window every frame was copied back from the GPU (about 3 ms), which play never does: keep it there. RECOMP_WAIT_STATS
# writes each thread's CPU time to the game log
if ($Mode -ne 'paced') { $extra += ' RECOMP_GPU_PRESENT_NOSYNC=1 RECOMP_WAIT_STATS=500' }
$stageEnv = @{ TEST_FRAMES = "$frames"; TIMEOUT = "$timeout"; SHOT_EVERY = "$every"; TEST_INPUT = ($parts -join ','); EXTRA_ENV = $extra; TEST_COVERAGE = '0' }   # (no graphics coverage record: play never writes one)
if ($saves) { $stageEnv['TEST_SAVES'] = $saves }

# ---- run ----
$t0 = Get-Date
$rc = 0
try { Invoke-Stage -Name "bench_$Mode" -StageArgs @('test', $Title) -Env $stageEnv }
catch { Write-Warning $_.Exception.Message; if ($_.Exception.Message -match 'exit (-?\d+)') { $rc = [int]$Matches[1] } else { $rc = 1 } }
$stamp = Get-Date -Format 'yyyyMMdd_HHmmss'
$tw = Join-Path $script:P.RecompDir 'test_win'
$shots = @(Get-ChildItem $tw -Filter 'shot_*.ppm' -ErrorAction SilentlyContinue | Where-Object { $_.LastWriteTime -ge $t0 } |
  ForEach-Object { New-Object psobject -Property @{ frame = [int]($_.BaseName -replace '\D', ''); t = $_.LastWriteTime } } | Sort-Object frame)
$rows = @(); $prev = $null
foreach ($s in $shots) {
  $fps = $null; $df = $null; $ds = $null
  if ($prev) { $df = $s.frame - $prev.frame; $ds = [math]::Round(($s.t - $prev.t).TotalSeconds, 2); if ($ds -gt 0) { $fps = [math]::Round($df / $ds, 1) } }
  $rows += New-Object psobject -Property ([ordered]@{ frame = $s.frame; wall_s = [math]::Round(($s.t - $t0).TotalSeconds, 1); d_frames = $df; d_secs = $ds; fps = $fps })
  $prev = $s
}
$csv = Join-Path $script:P.LogDir "bench_${Mode}_$stamp.csv"
$rows | Export-Csv -Path $csv -NoTypeInformation -Encoding ASCII
$win = @($rows | Where-Object { $null -ne $_.fps -and ($_.frame - $_.d_frames) -ge $from })
$fpsMean = $null; $fpsMin = $null; $fpsMax = $null
if ($win.Count -gt 0) {
  $sumF = ($win | Measure-Object d_frames -Sum).Sum; $sumS = ($win | Measure-Object d_secs -Sum).Sum
  if ($sumS -gt 0) { $fpsMean = [math]::Round($sumF / $sumS, 1) }
  $m = $win | Measure-Object fps -Minimum -Maximum; $fpsMin = $m.Minimum; $fpsMax = $m.Maximum
}
$hitches = $null
$tl = Join-Path $tw 'test.log'
if (Test-Path $tl) {
  Copy-Item $tl (Join-Path $script:P.LogDir "bench_${Mode}_game_$stamp.log") -Force
  # only the frame lines count: the "gpu hitch:" lines under them are per-event details (uploads, downloads), many per frame
  $hf = @(Select-String -Path $tl -Pattern '^\s*hitch \d+: frame (\d+) took ([\d.]+) ms' | ForEach-Object { [int]$_.Matches[0].Groups[1].Value })
  $hitches = @($hf | Where-Object { $_ -ge $from }).Count
}
# RECOMP_SAMPLE_PROF=<thread> in the environment (diag build, patches\cpu_sampler): where that thread's time goes
if ($env:RECOMP_SAMPLE_PROF) { Copy-Item (Join-Path $tw 'sample_prof.txt') (Join-Path $script:P.LogDir "bench_${Mode}_samples_$stamp.txt") -Force -ErrorAction SilentlyContinue }
Copy-Item (Join-Path $tw 'gaps.json') (Join-Path $script:P.LogDir "bench_${Mode}_gaps_$stamp.json") -Force -ErrorAction SilentlyContinue

# ---- hardware and build ----
$cpu = @(Get-CimInstance Win32_Processor | ForEach-Object { New-Object psobject -Property ([ordered]@{ name = "$($_.Name)".Trim(); cores = $_.NumberOfCores; threads = $_.NumberOfLogicalProcessors }) })
$gpu = @(Get-CimInstance Win32_VideoController | ForEach-Object { New-Object psobject -Property ([ordered]@{ name = "$($_.Name)"; driver = "$($_.DriverVersion)" }) })
$os = Get-CimInstance Win32_OperatingSystem
$ram = [math]::Round((Get-CimInstance Win32_ComputerSystem).TotalPhysicalMemory / 1GB, 1)
$exe = Join-Path $Root "out\$Build\game_host.exe"
$hash = $null; if (Test-Path $exe) { $hash = (Get-FileHash $exe -Algorithm SHA256).Hash }
$lock = ConvertFrom-StringData (Get-Content (Join-Path $Root 'tools\nativ.lock') -Raw)
$report = [ordered]@{
  mode = $Mode; date = (Get-Date -Format s); exit = $rc
  build = $Build; build_sha256 = $hash; nativ_commit = $lock['Commit']
  frames = $frames; measured_from_frame = $from; shots = $shots.Count; windows = $win.Count
  fps_mean = $fpsMean; fps_min = $fpsMin; fps_max = $fpsMax; hitch_frames_over_40ms = $hitches
  cpu = $cpu; gpu = $gpu; ram_gb = $ram; os = "$($os.Caption) $($os.Version)"
  csv = (Split-Path -Leaf $csv)
}
$json = Join-Path $script:P.LogDir "bench_${Mode}_$stamp.json"
[IO.File]::WriteAllText($json, (New-Object psobject -Property $report | ConvertTo-Json -Depth 4), (New-Object System.Text.UTF8Encoding($false)))
Write-Host ("bench {0}: fps mean {1} (min {2}, max {3}) over {4} windows from frame {5}; frames over 40 ms {6}; exit {7}" -f $Mode, $fpsMean, $fpsMin, $fpsMax, $win.Count, $from, $hitches, $rc)
Write-Host "report: $json"
exit $rc
