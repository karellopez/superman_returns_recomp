# Dot-source: . .\tools\dev_env.ps1
# Loads the Visual Studio x64 environment and the project's clang/cmake/ninja into this PowerShell session,
# to build and run the tests in tests/native and tests/vulkan. It only changes environment variables
# (the local variables carry the prefix srEnv so they do not clash with the session's).
$srEnvRoot = Split-Path $PSScriptRoot -Parent
$srEnvVs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath
if (-not $srEnvVs) { throw 'Visual Studio Build Tools not found' }
foreach ($srEnvLine in (cmd /c "`"$srEnvVs\Common7\Tools\VsDevCmd.bat`" -arch=x64 -host_arch=x64 >nul 2>&1 && set")) {
  if ($srEnvLine -match '^([^=]+)=(.*)$' -and $Matches[1] -notmatch '[()]') { Set-Item -Path "env:$($Matches[1])" -Value $Matches[2] }
}
$env:PATH = "$srEnvRoot\.tools\clang+llvm-23.1.2-x86_64-pc-windows-msvc\bin;$srEnvVs\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;$srEnvVs\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;$env:PATH"
