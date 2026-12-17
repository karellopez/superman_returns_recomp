@echo off
setlocal
set "ROOT=%~dp0"
if not exist "%ROOT%superman_returns.exe" (
  echo superman_returns.exe not found in this folder.
  exit /b 1
)
if not exist "%ROOT%game\default.xex" (
  echo The game files are not in game\. Use the installer to copy them: see LEIAME.txt.
  pause
  exit /b 1
)
if not exist "%ROOT%logs" mkdir "%ROOT%logs"
rem Any --option passed here wins over the game's defaults.
rem Native FPS is unlimited by default; choose --sr_native_fps_limit=30, 60, 120 or 0.
rem The option controls the native vblank; guest FPS and pacing above 30 are not validated yet.
start "" /D "%ROOT%" "%ROOT%superman_returns.exe" --game_data_root="%ROOT%game" --log_file="%ROOT%logs\game.log" %*
