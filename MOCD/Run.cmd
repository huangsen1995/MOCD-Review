@echo off
setlocal
pushd "%~dp0" || exit /b 1
set "program=bin\x64\Release\MOCD_Algorithm1.exe"
if not exist "%program%" set "program=bin\x64\Debug\MOCD_Algorithm1.exe"
if not exist "%program%" (
    echo Build MOCD_Source_V2.sln in Visual Studio using x64 first.
    popd
    pause
    exit /b 1
)
"%program%" %*
set "result=%errorlevel%"
popd
if "%~1"=="" pause
exit /b %result%
