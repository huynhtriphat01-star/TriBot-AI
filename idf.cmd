@echo off
rem Runs idf.py for TriBot with the toolchain on drive D, e.g.  idf.cmd build
set "MSYSTEM="
set "IDF_TOOLS_PATH=D:\Espressif\tools-home"
set "IDF_COMPONENT_CACHE_PATH=D:\Espressif\tmp\components"
set "TMP=D:\Espressif\tmp"
set "TEMP=D:\Espressif\tmp"
set "PYTHONUTF8=1"
call D:\Espressif\esp-idf-v6.1.1\export.bat >nul
cd /d "%~dp0"
idf.py -DIDF_TARGET=esp32s3 -DBOARD_NAME=tribot-ai "-DSDKCONFIG_DEFAULTS=sdkconfig.defaults;main/boards/tribot-ai/sdkconfig.tribot" %*
