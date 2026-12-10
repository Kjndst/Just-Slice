@echo off
cd /d "%~dp0"
set "PYW="
pyw -3 -c "import PySide6" >nul 2>nul && set "PYW=pyw -3"
if not defined PYW pyw -c "import PySide6" >nul 2>nul && set "PYW=pyw"
if not defined PYW pythonw -c "import PySide6" >nul 2>nul && set "PYW=pythonw"
if not defined PYW py -3 -c "import PySide6" >nul 2>nul && set "PYW=py -3"
if not defined PYW python -c "import PySide6" >nul 2>nul && set "PYW=python"
if not defined PYW (
    echo Chưa tìm thấy Python có PySide6. Chạy:
    echo     python -m pip install PySide6
    pause
    exit /b 1
)
start "" %PYW% "%~dp0kiem_hoa.py"