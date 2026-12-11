@echo off
rem Drag video files onto this file. Each is converted to a 1280x720, 30 fps .wmv for WMVSlop,
rem saved next to the original as "<name> (360).wmv".
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0WMVSlop-Convert.ps1" %*
echo.
pause
