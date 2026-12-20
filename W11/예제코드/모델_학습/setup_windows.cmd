@echo off
setlocal
cd /d "%~dp0"
py -3.12 -c "import struct,sys; sys.exit(0 if struct.calcsize('P') == 8 else 1)"
if errorlevel 1 (
  echo Install 64-bit Python 3.12 from python.org, then run this file again.
  exit /b 1
)
py -3.12 -m venv .venv
if errorlevel 1 exit /b 1
".venv\Scripts\python.exe" -m pip install -r requirements.txt
if errorlevel 1 exit /b 1
".venv\Scripts\python.exe" check_env.py
if errorlevel 1 exit /b 1
echo Setup complete. Edit train_model.py, then run:
echo .venv\Scripts\python.exe train_model.py
