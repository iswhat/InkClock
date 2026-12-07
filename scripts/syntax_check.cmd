@echo off
setlocal enabledelayedexpansion
chcp 65001 >nul
cd /d "%~dp0..\code"

set GCC=%USERPROFILE%\.platformio\packages\toolchain-xtensa-esp-elf\bin\xtensa-esp32-elf-g++.exe

if not exist "%GCC%" (
    echo ERROR: compiler not found: %GCC%
    exit /b 2
)

echo === syntax check: test_display_utils.cpp ===
"%GCC%" -fsyntax-only -std=gnu++17 -I test\host_stub -I src test\test_display_utils.cpp
echo EXITCODE=%ERRORLEVEL%
