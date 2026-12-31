@echo off
setlocal
set "studio=%~dp0MOCD\bin\x64\Release\MOCD_Studio.exe"
if not exist "%studio%" (
  echo Extract MOCD-Windows-x64.zip or run build.cmd first.
  pause
  exit /b 1
)
if /i "%~1"=="--classic" (
  start "" "%studio%" --classic
) else (
  start "" "%studio%"
)
