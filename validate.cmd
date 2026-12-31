@echo off
setlocal
cd /d "%~dp0" || exit /b 1
set "PYTHONUTF8=1"
set "PYTHONDONTWRITEBYTECODE=1"
if defined MOCD_PYTHON (
  "%MOCD_PYTHON%" -B Experiments\run.py validate %*
) else (
  where py.exe >nul 2>nul
  if errorlevel 1 (
    python.exe -B Experiments\run.py validate %*
  ) else (
    py.exe -3.12 -B Experiments\run.py validate %*
  )
)
exit /b %errorlevel%
