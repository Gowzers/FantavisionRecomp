@echo off
rem Start the development build of Fantavision: widescreen (PCSX2's 16:9 patch built in), full screen.
rem It has its own memory card and keys.ini in tools\ps2-native-recomp\games\fantavision-wide.
rem The game's messages go to work\logs\play-<date>-<time>.log.
setlocal
set "ROOT=%~dp0.."
set "TK=%ROOT%\tools\ps2-native-recomp"
set "G=games\fantavision-wide"
if not exist "%TK%\build\native-fantavision-wide\ps2run.exe" (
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
"build\native-fantavision-wide\ps2run.exe" %G%\patched\SCUS_971.05 --disc %G%\disc.iso --fullscreen --widescreen --game-dir %G% --memcard %G%\fantavision-wide.ps2 --patches %G%\patches.txt > "%LOG%" 2>&1
echo Game closed (exit code %ERRORLEVEL%).
pause
