@echo off
setlocal
rem Experimental base for local co-op: one instance and one shared world.
rem For now it only sets up the controllers on separate ports.
rem For automatic P2 input and split screen, use the Co-op option in the launcher.
set "ROOT=%~dp0"
set "BIN=%ROOT%port\out\build\win-amd64-release"
set "EXE=%BIN%\superman_returns.exe"
if not exist "%EXE%" (
  echo Game executable not found. Run build.cmd first.
  exit /b 1
)
if not exist "%ROOT%logs" mkdir "%ROOT%logs"
echo Experimental co-op: starting a single instance.
echo This shortcut only sets up the controllers. For automatic P2 and split screen, use the launcher.
start "" /D "%BIN%" "%EXE%" --game_data_root="%ROOT%game" --log_file="%ROOT%logs\coop.log" --sr_coop_input=true %*
