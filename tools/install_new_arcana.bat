@echo off
setlocal
title ARCANA USB Setup
pushd "%~dp0.." || exit /b 1
set "ARCANA_PYTHON=.tools\esp-python\Scripts\python.exe"
if not exist "%ARCANA_PYTHON%" (
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File ".\tools\build_firmware.ps1"
    if errorlevel 1 goto done
)
"%ARCANA_PYTHON%" "tools\knob_device.py" install-new
:done
set "ARCANA_EXIT=%ERRORLEVEL%"
popd
pause
exit /b %ARCANA_EXIT%
