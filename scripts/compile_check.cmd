@echo off
setlocal enabledelayedexpansion
cd /d "%~dp0..\code"

REM ============================================================
REM  Compile-level verification with the ESP32 cross compiler.
REM  Builds real source + unit-test translation units.
REM  Artifacts are Xtensa (not runnable here) but real errors surface.
REM ============================================================

set GCC=%USERPROFILE%\.platformio\packages\toolchain-xtensa-esp-elf\bin\xtensa-esp32-elf-g++.exe
set OUT=..\temp\synbuild
if not exist "%OUT%" mkdir "%OUT%"

if not exist "%GCC%" (
    echo ERROR: cross compiler not found
    exit /b 2
)

set FAILED=0

echo.
echo [A] compile real source: display_utils.cpp
"%GCC%" -c -std=gnu++17 -I test\host_stub -I src src\application\display\utils\display_utils.cpp -o "%OUT%\display_utils.o"
if errorlevel 1 ( echo   FAIL & set FAILED=1 ) else ( echo   ok )

echo.
echo [B] compile unit test: test_display_utils.cpp
"%GCC%" -c -std=gnu++17 -I test\host_stub -I src test\test_display_utils.cpp -o "%OUT%\test_display_utils.o"
if errorlevel 1 ( echo   FAIL & set FAILED=1 ) else ( echo   ok )

echo.
echo [C] verify object files produced
if exist "%OUT%\display_utils.o" ( echo   ok: display_utils.o ) else ( echo   FAIL: missing display_utils.o & set FAILED=1 )
if exist "%OUT%\test_display_utils.o" ( echo   ok: test_display_utils.o ) else ( echo   FAIL: missing test_display_utils.o & set FAILED=1 )

echo.
if %FAILED%==0 (
    echo RESULT: COMPILE-LEVEL CHECK PASSED
) else (
    echo RESULT: FAILED
)
exit /b %FAILED%
