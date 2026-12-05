@echo off
REM Cai may chu AI SmartLock tren Windows (can Python 3.9+ da them vao PATH)
cd /d "%~dp0"
if not exist .venv python -m venv .venv
.venv\Scripts\python -m pip install --upgrade pip
.venv\Scripts\python -m pip install -r requirements.txt
.venv\Scripts\python download_models.py
echo.
echo XONG. Chay may chu AI: run.bat
echo Tai khoan admin mac dinh: admin / SmartLock@08  (doi bang: run.bat set-admin)
pause
