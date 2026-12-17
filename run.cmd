@echo off
setlocal
set "ROOT=%~dp0"
set "EXE=%ROOT%port\out\build\win-amd64-release\superman_returns.exe"
if not exist "%EXE%" (
  echo Game executable not found. Run build.cmd first.
  exit /b 1
)
if not exist "%ROOT%logs" mkdir "%ROOT%logs"
rem The GPU defaults (rtv, sky fix, Intel stencil) live in the app:
rem port/src/superman_returns_app.h. Any --option passed here wins.
rem Native FPS is unlimited by default; choose --sr_native_fps_limit=30, 60, 120 or 0.
rem The option controls the native vblank; guest FPS and pacing above 30 are not validated yet.
start "" /D "%ROOT%port\out\build\win-amd64-release" "%EXE%" --game_data_root="%ROOT%game" --log_file="%ROOT%logs\game.log" %*
