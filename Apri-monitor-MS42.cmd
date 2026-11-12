@echo off
cd /d "%~dp0"
".tools\venv\Scripts\python.exe" "scripts\ms42_dashboard.py" --port COM5
pause
