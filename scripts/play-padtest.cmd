@echo off
rem Like play-dev.cmd, but also logs every controller connect, disconnect and button change
rem per player (PS2_PAD_LOG=1), for the two-player tests of milestone 4.
set "PS2_PAD_LOG=1"
call "%~dp0play-dev.cmd"
