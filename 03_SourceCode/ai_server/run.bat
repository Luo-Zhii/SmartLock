@echo off
REM Chay may chu AI SmartLock (mac dinh: serve). Vi du: run.bat set-admin
cd /d "%~dp0"
if not exist .venv\Scripts\python.exe (echo Chua cai. Chay setup.bat truoc. & pause & exit /b 1)
if "%~1"=="" (.venv\Scripts\python face_ai.py serve) else (.venv\Scripts\python face_ai.py %*)
