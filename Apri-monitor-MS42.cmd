
@echo off
cd /d "%~dp0"
title BMW E46 - riepilogo e pagina selezionata
mode con: cols=110 lines=45 >nul 2>&1
".tools\venv\Scripts\python.exe" "scripts\ms42_dashboard.py" --port COM5 --log-dir "logs\realtime"
pause
