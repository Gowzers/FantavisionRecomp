@echo off
rem Start the development build of Fantavision: widescreen you can switch while playing (Esc menu - Widescreen), full screen.
rem It has its own memory card and keys.ini in tools\ps2-native-recomp\games\fantavision-switch.
rem The game's messages go to work\logs\play-<date>-<time>.log.
setlocal
set "ROOT=%~dp0.."
set "TK=%ROOT%\tools\ps2-native-recomp"
set "G=games\fantavision-switch"
if not exist "%TK%\build\native-fantavision-switch\ps2run.exe" (
  echo The game is not built yet: run the port first.
  pause
  exit /b 1
)
for /f %%t in ('powershell -NoProfile -Command "Get-Date -Format yyyy-MM-dd_HHmm"') do set "STAMP=%%t"
if not exist "%ROOT%\work\logs" mkdir "%ROOT%\work\logs"
set "LOG=%ROOT%\work\logs\play-%STAMP%.log"
echo Starting Fantavision. Close the game window or use Esc - Exit game to stop.
echo Log: %LOG%
cd /d "%TK%"
"build\native-fantavision-switch\ps2run.exe" %G%\patched\SCUS_971.05 --disc %G%\disc.iso --fullscreen --widescreen --game-dir %G% --memcard %G%\fantavision-switch.ps2 --widescreen-patches "%ROOT%\patches\fantavision-widescreen-switch.txt" > "%LOG%" 2>&1
echo Game closed (exit code %ERRORLEVEL%).
pause
