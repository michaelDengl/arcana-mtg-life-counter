@echo off
setlocal
title ARCANA USB Setup
pushd "%~dp0" || exit /b 1
if not exist "tools\knob_device.py" cd ..
if not exist "tools\knob_device.py" (
    echo Extract the complete ARCANA ZIP before starting setup.
    cmd /c exit 1
    goto done
)
set "ARCANA_PYTHON=.tools\esp-python\Scripts\python.exe"
if exist "%ARCANA_PYTHON%" (
    call :check_tools
    if not errorlevel 1 goto install
)
set "ARCANA_PYTHON=.tools\usb-python\Scripts\python.exe"
if not exist "%ARCANA_PYTHON%" (
    py -3.11 -m venv ".tools\usb-python"
    if errorlevel 1 (
        echo Install Python 3.11 with the Windows Python launcher, then run setup again.
        goto done
    )
)
call :check_tools
if errorlevel 1 (
    echo Preparing the USB flashing tool. This is reused on future runs.
    "%ARCANA_PYTHON%" -m pip install esptool==4.9.0
    if errorlevel 1 goto done
)
:install
"%ARCANA_PYTHON%" "tools\knob_device.py" install-new
:done
set "ARCANA_EXIT=%ERRORLEVEL%"
popd
pause
exit /b %ARCANA_EXIT%

:check_tools
"%ARCANA_PYTHON%" -c "import esptool, serial; raise SystemExit(esptool.__version__ != '4.9.0')" >NUL 2>&1
exit /b %ERRORLEVEL%
