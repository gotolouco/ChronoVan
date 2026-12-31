<#
 launcher\build.ps1 - builds the ChronoVan launcher (Phase 1, Windows) with Project Nativ's own toolchain.
 Compatible with Windows PowerShell 5.1.
   powershell -ExecutionPolicy Bypass -File launcher\build.ps1 [-DebugBuild] [-Clean]
   powershell -ExecutionPolicy Bypass -File launcher\build.ps1 -Package [-Version v0.3]
 -Package also writes out\ChronoVan-<version>-windows.zip for the release: the committed tree of HEAD as git archive
 gives it (export-ignore paths left out, then the development files named in $drop below) with ChronoVan.exe and SDL3.dll at its root. <version> defaults to
 git describe --tags --always. Uncommitted changes are not in the zip.
 Needs tools\nativ set up (docs/BUILDING.md section 3): llvm-mingw and SDL 3 from tools\nativ\toolchain, Dear ImGui and
 stb_image from tools\nativ\third_party. Nothing new to install.
 Output: out\launcher\ChronoVan.exe with SDL3.dll beside it (out\ is ignored by git; the release attaches the exe).
 Dear ImGui objects are cached in out\launcher\obj and rebuilt when their source is newer; the launcher's own sources are
 compiled every time (a header change must reach them).
#>
param([switch]$DebugBuild, [switch]$Clean, [switch]$Package, [string]$Version = '')
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if (-not (Test-Path -LiteralPath (Join-Path $root '.chronovan'))) { throw "not the ChronoVan root: $root" }

$nativ = Join-Path $root 'tools\nativ'
$bin = Join-Path $nativ 'toolchain\llvm-mingw\bin'
$cxx = Join-Path $bin 'x86_64-w64-mingw32-clang++.exe'
$windres = Join-Path $bin 'x86_64-w64-mingw32-windres.exe'
$sdl = Join-Path $nativ 'toolchain\SDL3\x86_64-w64-mingw32'
$imgui = Join-Path $nativ 'third_party\imgui'
$stb = Join-Path $nativ 'third_party\stb'
$need = @($cxx, $windres, (Join-Path $sdl 'include\SDL3\SDL_process.h'), (Join-Path $sdl 'lib\libSDL3.dll.a'),
          (Join-Path $sdl 'bin\SDL3.dll'), (Join-Path $imgui 'imgui.cpp'), (Join-Path $imgui 'backends\imgui_impl_sdlgpu3.cpp'), (Join-Path $stb 'stb_image.h'))
foreach ($p in $need) {
  if (-not (Test-Path -LiteralPath $p)) { throw "missing $p (set up Project Nativ first: docs/BUILDING.md section 3)" }
}

$out = Join-Path $root 'out\launcher'
$obj = Join-Path $out 'obj'
if ($Clean -and (Test-Path -LiteralPath $obj)) { Remove-Item -LiteralPath $obj -Recurse -Force }
New-Item -ItemType Directory -Force $obj | Out-Null

# native tools: exit code checked by hand (in 5.1 a native stderr line, such as a compiler warning, under 'Stop' would end the script)
function Invoke-Tool {
  param([string]$Exe, [string[]]$ToolArgs, [string]$What)
  $eap = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
  try { $text = & $Exe @ToolArgs 2>&1 | ForEach-Object { "$_" }; $rc = $LASTEXITCODE }
  finally { $ErrorActionPreference = $eap }
  if ($text) { $text | ForEach-Object { Write-Host "    $_" } }
  if ($rc -ne 0) { throw "$What failed (exit $rc)" }
}

$flags = @('-std=c++17', '-Wall', "-I$imgui", "-I$(Join-Path $imgui 'backends')", "-I$(Join-Path $sdl 'include')", "-I$stb",
           '-DIMGUI_DISABLE_WIN32_DEFAULT_IME_FUNCTIONS')   # SDL handles text input; no imm32 needed
if ($DebugBuild) { $flags += @('-O0', '-g') } else { $flags += @('-O2', '-DNDEBUG') }

$third = @('imgui.cpp', 'imgui_draw.cpp', 'imgui_tables.cpp', 'imgui_widgets.cpp' | ForEach-Object { Join-Path $imgui $_ }) +
         @('imgui_impl_sdl3.cpp', 'imgui_impl_sdlgpu3.cpp' | ForEach-Object { Join-Path $imgui "backends\$_" })
$own = @(Get-ChildItem -LiteralPath (Join-Path $PSScriptRoot 'src') -Filter '*.cpp' | ForEach-Object { $_.FullName })
if ($own.Count -eq 0) { throw 'no sources in launcher\src' }

$objs = @()
foreach ($s in ($third + $own)) {
  $o = Join-Path $obj ([IO.Path]::GetFileNameWithoutExtension($s) + '.o')
  $objs += $o
  $cached = ($third -contains $s) -and (Test-Path -LiteralPath $o) -and
            ((Get-Item -LiteralPath $o).LastWriteTimeUtc -gt (Get-Item -LiteralPath $s).LastWriteTimeUtc)
  if ($cached) { continue }
  Write-Host "  c++  $(Split-Path -Leaf $s)"
  Invoke-Tool $cxx ($flags + @('-c', $s, '-o', $o)) "compiling $(Split-Path -Leaf $s)"
}

# resources: the icon (assets\chronovan.ico, made from the ChronoVan logo) and the manifest (UTF-8 code page,
# per-monitor DPI). windres wants forward slashes inside the .rc text.
$rc = Join-Path $obj 'chronovan.rc'
$res = Join-Path $obj 'chronovan_res.o'
$manifest = (Join-Path $PSScriptRoot 'chronovan.manifest') -replace '\\', '/'
$icon = Join-Path $root 'assets\chronovan.ico'
$rcText = "1 24 `"$manifest`"`r`n"
if (Test-Path -LiteralPath $icon) { $rcText = "1 ICON `"$($icon -replace '\\', '/')`"`r`n" + $rcText }
else { Write-Warning "no ${icon}: the launcher is built without an icon" }
[IO.File]::WriteAllText($rc, $rcText, (New-Object Text.UTF8Encoding($false)))
Invoke-Tool $windres @($rc, '-O', 'coff', '-o', $res) 'windres'

$exe = Join-Path $out 'ChronoVan.exe'
Write-Host "  link ChronoVan.exe"
Invoke-Tool $cxx ($objs + @($res, (Join-Path $sdl 'lib\libSDL3.dll.a'), '-mwindows', '-static', '-lpthread', '-o', $exe)) 'linking'
Copy-Item -LiteralPath (Join-Path $sdl 'bin\SDL3.dll') -Destination $out -Force
Write-Host "launcher in $exe"
Write-Host "SHA-256 $((Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash)"

if (-not $Package) { return }

# release zip: HEAD's committed tree (git archive applies export-ignore) + the launcher at its root
$eap = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
try {
  if (-not $Version) { $Version = "$(& git -C $root describe --tags --always 2>$null)".Trim() }
  $dirty = "$(& git -C $root status --porcelain --untracked-files=no 2>$null)".Trim()
} finally { $ErrorActionPreference = $eap }
if (-not $Version) { throw 'no version: pass -Version or run inside the git checkout' }
if ($dirty) { Write-Warning 'uncommitted changes are not in the zip (it holds HEAD as committed)' }
# a zip without the pack's function seeds makes a clean install stop with exit code 2: check the committed pack first
$global:LASTEXITCODE = $null
& (Join-Path $root 'tools\check-pack.ps1')
if ($LASTEXITCODE -ne 0) { throw 'release stopped: tools\check-pack.ps1 failed, no zip was made' }
$stage = Join-Path $out 'package'
$src = Join-Path $out 'source.zip'
if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
New-Item -ItemType Directory -Force $stage | Out-Null
Invoke-Tool git @('-C', $root, 'archive', '--format=zip', '-o', $src, 'HEAD') 'git archive'
Expand-Archive -LiteralPath $src -DestinationPath $stage -Force
Remove-Item -LiteralPath $src -Force
# the player runs the launcher and the scripts it starts: development files stay in Git and in GitHub's source archive
$drop = @('.github', '.gitattributes', '.gitignore', 'jogar.bat', 'CONTRIBUTING.md', 'CODE_OF_CONDUCT.md', 'DECISIONS.md', 'SECURITY.md', 'launcher',
          'assets\media', 'assets\chronovan-logo.webp', 'assets\chronovan.ico',
          'docs\decisions', 'docs\DEBUG_MENU.md', 'docs\FAQ.md', 'docs\LIMITATIONS.md', 'docs\INPUT_MAP.md', 'docs\PROMPT_GLYPHS.md', 'docs\RENDER_NOTES.md', 'docs\ROADMAP.md', 'docs\STATUS.md', 'docs\UPSTREAM_PATCHES.md',
          'patches\README.md', 'patches\gxm_instancing\upstream.diff',
          'tools\bench.ps1', 'tools\phase2_syntax_check.ps1', 'tools\ppm2png.py',
          'tools\check-pack.ps1', 'tools\check_pack.py', 'tools\release.ps1', 'tools\seed-check.ps1', 'tools\selftest_venv_home.ps1', 'tools\selftest_update.ps1')
foreach ($d in $drop) { $p = Join-Path $stage $d; if (Test-Path -LiteralPath $p) { Remove-Item -LiteralPath $p -Recurse -Force } }
Get-ChildItem -LiteralPath $stage -Recurse -Force -Filter '.gitkeep' | Remove-Item -Force
# what the launcher and its scripts open at run time must still be there
$keep = @('.chronovan', 'project.psd1', 'builds.json', 'CHANGELOG.md', 'docs\BUILDING.md', 'docs\player-guide.md', 'patches\set.json',
          'overrides\PCSA00068\pack.toml', 'assets\fonts', 'assets\launcher\ui', 'assets\launcher\ui\prompts', 'tools\build.ps1', 'tools\setup.ps1', 'tools\nativ.lock',
          'tools\lib\common.ps1', 'tools\phase2_play_manual.ps1', 'tools\collect-diagnostics.ps1', 'tools\update.ps1')
foreach ($n in $keep) { if (-not (Test-Path -LiteralPath (Join-Path $stage $n))) { throw "the release zip would lack $n" } }
Copy-Item -LiteralPath $exe, (Join-Path $out 'SDL3.dll') -Destination $stage -Force
# manifest.json: the version and every file with its SHA-256; tools\update.ps1 writes only the paths listed here
$prefix = (Resolve-Path -LiteralPath $stage).Path.TrimEnd('\') + '\'
$list = @(Get-ChildItem -LiteralPath $stage -Recurse -File -Force | ForEach-Object {
  @{ path = $_.FullName.Substring($prefix.Length).Replace('\', '/'); sha256 = (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash }
})
[IO.File]::WriteAllText((Join-Path $stage 'manifest.json'), (@{ version = $Version; files = $list } | ConvertTo-Json -Depth 4),
                        (New-Object System.Text.UTF8Encoding($false)))
$zip = Join-Path $root "out\ChronoVan-$Version-windows.zip"
if (Test-Path -LiteralPath $zip) { Remove-Item -LiteralPath $zip -Force }
Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $zip
Remove-Item -LiteralPath $stage -Recurse -Force
Write-Host "release zip $zip"
$sum = (Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash
[IO.File]::WriteAllText("$zip.sha256", $sum)   # for update.ps1 -FromLocalZip
Write-Host "SHA-256 $sum"
