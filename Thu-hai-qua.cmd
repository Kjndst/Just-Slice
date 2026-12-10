@echo off
if exist "%~dp0Just Slice.exe" (
    start "" "%~dp0Just Slice.exe" --thu-qua
) else (
    call "%~dp0run.bat" --thu-qua
)
