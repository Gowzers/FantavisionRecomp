@echo off
rem Like play-padtest.cmd, with the keyboard and mouse as player 2 for this run only
rem (PS2_KEYBOARD_PLAYER=2). To keep it, put "keyboard_player = 2" in keys.ini instead.
set "PS2_KEYBOARD_PLAYER=2"
call "%~dp0play-padtest.cmd"
