@echo off
setlocal
if exist "%~dp0OrbitView.exe" (
    start "" "%~dp0OrbitView.exe" --starlink %*
) else if exist "%~dp0dist\OrbitView.exe" (
    start "" "%~dp0dist\OrbitView.exe" --starlink %*
) else (
    call "%~dp0windows.cmd" --starlink %*
)
