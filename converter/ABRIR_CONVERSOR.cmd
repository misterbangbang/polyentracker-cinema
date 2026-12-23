@echo off
cd /d "%~dp0"
py -3 -c "import tkinter" >nul 2>&1
if not errorlevel 1 (
  py -3 "%~dp0converter.py"
  if errorlevel 1 pause
  exit /b
)
python -c "import tkinter" >nul 2>&1
if not errorlevel 1 (
  python "%~dp0converter.py"
  if errorlevel 1 pause
  exit /b
)
echo No se ha encontrado Python 3 con Tkinter.
echo Instala Python para Windows desde https://www.python.org/downloads/windows/
echo Activa el componente Tcl/Tk y la opcion Add Python to PATH.
pause
