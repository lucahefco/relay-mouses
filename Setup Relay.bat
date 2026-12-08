@echo off
setlocal
cd /d "%~dp0"
if not exist ".venv\Scripts\python.exe" (
  python -m venv .venv
  if errorlevel 1 goto failed
)
".venv\Scripts\python.exe" -m pip install -r requirements-relay.txt
if errorlevel 1 goto failed
".venv\Scripts\python.exe" -c "import PySide6, serial; print('Relay dependencies ready')"
if errorlevel 1 goto failed
echo Ready. Run Launch Relay.bat after the Relay firmware is installed.
pause
exit /b 0
:failed
echo Setup failed. Keep this window open and send the error to Codex.
pause
exit /b 1
