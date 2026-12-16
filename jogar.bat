@echo off
rem jogar.bat - shortcut to tools\phase2_play_manual.ps1 (the single launcher, B-09). Extra arguments are passed through, e.g. jogar.bat -Build PCSA00068_hotkey
powershell -ExecutionPolicy Bypass -File "%~dp0tools\phase2_play_manual.ps1" -NoRecord -ShotEvery 0 %*
exit /b %errorlevel%
