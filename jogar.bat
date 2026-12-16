@echo off
rem jogar.bat - starts Sly Cooper: Thieves in Time (PCSA00068) from Project Nativ, windowed, with keyboard and mouse.
rem Keys: arrows = D-pad, Space/C/F/E = Cross/Circle/Square/Triangle, Enter = Start, Tab = Select, WASD = sticks, F10 = menu.
rem If the build in out\PCSA00068_libsmart is newer than the one in the library, it is copied first (robocopy /XO never overwrites a newer file).
rem Close tools\runner.ps1 before playing: the runner and the game would compete for the GPU.
setlocal
set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
set "LIB=%LOCALAPPDATA%\ProjectNativ\Nativ\library"
set "DST=%LIB%\decrypted\PCSA00068\recomp"
set "SRC=%ROOT%\out\PCSA00068_libsmart"
set "PY=%ROOT%\tools\nativ\.venv\Scripts\python.exe"

if not exist "%PY%" (
  echo python venv not found: %PY%
  pause
  exit /b 2
)
if not exist "%DST%" (
  echo game folder not found: %DST%
  pause
  exit /b 2
)
if exist "%SRC%" (
  robocopy "%SRC%" "%DST%" /XO /NFL /NDL /NJH /NJS /NP >nul
  if errorlevel 8 echo warning: copying the newest build failed, playing the one already in the library
)

set TARGET=
set "ATIV_DUMP=%LIB%"
cd /d "%ROOT%\tools\nativ"
"%PY%" pipeline\vitarecomp.py run PCSA00068
set "RC=%errorlevel%"

echo.
echo exit code %RC%
echo log: %DST%\session.log
echo If the game closed by itself, send that log (or the last lines of this window) to Claude.
pause
exit /b %RC%
