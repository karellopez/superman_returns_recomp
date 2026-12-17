@echo off
rem Plays with keyboard and mouse: the runtime emulates an Xbox 360 controller.
rem The mouse drives the right stick (camera). The key list is in the upstream README.
call "%~dp0run.cmd" --mnk_mode --mnk_mouse %*
