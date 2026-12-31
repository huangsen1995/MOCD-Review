@echo off
setlocal
set "studio=%~dp0bin\x64\Release\MOCD_Studio.exe"
if not exist "%studio%" (
  echo Build MOCD_Studio in Visual Studio 2026 with Release x64.
  pause
  exit /b 1
)
start "" "%studio%"
