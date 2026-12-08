@echo off
setlocal
rem Copies the mod folder Emissions (config.cpp, scripts, data) to P:\Emissions for Addon Builder.
rem Run it from the repository folder (double click), not from drive P:.
cd /d "%~dp0.."
if not exist P:\ goto nop
if not exist "Emissions\config.cpp" goto norepo
xcopy "Emissions" "P:\Emissions\" /E /I /Y /Q
echo.
echo DONE: P:\Emissions. Next: Addon Builder (source P:\Emissions, prefix Emissions).
if not "%~1"=="nopause" pause
exit /b 0

:nop
echo ERROR: drive P: is not mounted. Run DayZ Tools - Workdrive - Mount.
if not "%~1"=="nopause" pause
exit /b 1

:norepo
echo ERROR: Emissions\config.cpp not found in %CD%. Run this file from the repository folder.
if not "%~1"=="nopause" pause
exit /b 1
