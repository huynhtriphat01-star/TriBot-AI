@echo off
rem Runs idf.py with TriBot's settings, e.g.  idf.cmd build
rem Set IDF_PATH first, or put "set IDF_PATH=..." in idf.local.cmd, which git ignores.
set "MSYSTEM="
set "PYTHONUTF8=1"
if exist "%~dp0idf.local.cmd" call "%~dp0idf.local.cmd"
if not defined IDF_PATH (
    echo IDF_PATH is not set. Point it at an ESP-IDF 6.0.1 or later folder.
    exit /b 1
)
call "%IDF_PATH%\export.bat" >nul
cd /d "%~dp0"
idf.py -DIDF_TARGET=esp32s3 -DBOARD_NAME=tribot-ai "-DSDKCONFIG_DEFAULTS=sdkconfig.defaults;main/boards/tribot-ai/sdkconfig.tribot" %*
