<#
 launcher\build.ps1 - builds the ChronoVan launcher (Phase 1, Windows) with Project Nativ's own toolchain.
 Compatible with Windows PowerShell 5.1.
   powershell -ExecutionPolicy Bypass -File launcher\build.ps1 [-DebugBuild] [-Clean]
 Needs tools\nativ set up (docs/BUILDING.md section 3): llvm-mingw and SDL 3 from tools\nativ\toolchain, Dear ImGui from
 tools\nativ\third_party\imgui. Nothing new to install.
 Output: out\launcher\ChronoVan.exe with SDL3.dll beside it (out\ is ignored by git; the release attaches the exe).
 Dear ImGui objects are cached in out\launcher\obj and rebuilt when their source is newer; the launcher's own sources are
 compiled every time (a header change must reach them).
#>
param([switch]$DebugBuild, [switch]$Clean)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if (-not (Test-Path -LiteralPath (Join-Path $root '.chronovan'))) { throw "not the ChronoVan root: $root" }

$nativ = Join-Path $root 'tools\nativ'
$bin = Join-Path $nativ 'toolchain\llvm-mingw\bin'
$cxx = Join-Path $bin 'x86_64-w64-mingw32-clang++.exe'
$windres = Join-Path $bin 'x86_64-w64-mingw32-windres.exe'
$sdl = Join-Path $nativ 'toolchain\SDL3\x86_64-w64-mingw32'
$imgui = Join-Path $nativ 'third_party\imgui'
$need = @($cxx, $windres, (Join-Path $sdl 'include\SDL3\SDL_process.h'), (Join-Path $sdl 'lib\libSDL3.dll.a'),
          (Join-Path $sdl 'bin\SDL3.dll'), (Join-Path $imgui 'imgui.cpp'), (Join-Path $imgui 'backends\imgui_impl_sdlgpu3.cpp'))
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

$flags = @('-std=c++17', '-Wall', "-I$imgui", "-I$(Join-Path $imgui 'backends')", "-I$(Join-Path $sdl 'include')",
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

# resources: the manifest (UTF-8 code page, per-monitor DPI). windres wants forward slashes inside the .rc text.
$rc = Join-Path $obj 'chronovan.rc'
$res = Join-Path $obj 'chronovan_res.o'
$manifest = (Join-Path $PSScriptRoot 'chronovan.manifest') -replace '\\', '/'
[IO.File]::WriteAllText($rc, "1 24 `"$manifest`"`r`n", (New-Object Text.UTF8Encoding($false)))
Invoke-Tool $windres @($rc, '-O', 'coff', '-o', $res) 'windres'

$exe = Join-Path $out 'ChronoVan.exe'
Write-Host "  link ChronoVan.exe"
Invoke-Tool $cxx ($objs + @($res, (Join-Path $sdl 'lib\libSDL3.dll.a'), '-mwindows', '-static', '-lpthread', '-o', $exe)) 'linking'
Copy-Item -LiteralPath (Join-Path $sdl 'bin\SDL3.dll') -Destination $out -Force
Write-Host "launcher in $exe"
Write-Host "SHA-256 $((Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash)"
