@echo off
rem Start the old 4:3 build of Fantavision (no widescreen patch), kept for comparison.
rem The game's messages go to work\logs\play-<date>-<time>.log for Claude to read.
setlocal
set "ROOT=%~dp0.."
set "TK=%ROOT%\tools\ps2-native-recomp"
if not exist "%TK%\build\native-fantavision\ps2run.exe" (
  echo The game is not built yet: run the port first.
  pause
  exit /b 1
)
for /f %%t in ('powershell -NoProfile -Command "Get-Date -Format yyyy-MM-dd_HHmm"') do set "STAMP=%%t"
if not exist "%ROOT%\work\logs" mkdir "%ROOT%\work\logs"
set "LOG=%ROOT%\work\logs\play-%STAMP%.log"
echo Starting Fantavision. Close the game window to stop.
echo Log: %LOG%
cd /d "%TK%"
"build\native-fantavision\ps2run.exe" --disc games\fantavision\disc.iso --window --game-dir games\fantavision --memcard games\fantavision\fantavision.ps2 > "%LOG%" 2>&1
echo Game closed (exit code %ERRORLEVEL%).
pause
