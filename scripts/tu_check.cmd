@echo off
setlocal enabledelayedexpansion
cd /d "%~dp0..\code"

REM ============================================================
REM  Standalone-TU compile check for pure-logic modules.
REM  Each file is compiled on its own so implicit includes surface.
REM ============================================================

set GCC=%USERPROFILE%\.platformio\packages\toolchain-xtensa-esp-elf\bin\xtensa-esp32-elf-g++.exe
set CORE=%USERPROFILE%\.platformio\packages\framework-arduinoespressif32
set ESPIDF=%USERPROFILE%\.platformio\packages\framework-arduinoespressif32\tools\sdk\esp32\include
set OUT=..\temp\tu_errors.log
if exist "%OUT%" del "%OUT%"

set INC=-Isrc -I"%CORE%\cores\esp32" -I"%CORE%\variants\esp32" -Itest\host_stub

REM FreeRTOS headers (may live under the sdk include tree)
set RTOS=%USERPROFILE%\.platformio\packages\framework-arduinoespressif32\tools\sdk\esp32\include\freertos\include
if not exist "%RTOS%" set RTOS=%ESPIDF%\freertos\include
if exist "%RTOS%" set INC=!INC! -I"%RTOS%"

set FAILED=0
set OK=0

for %%f in (
    src\application\display\utils\display_utils.cpp
    src\coresystem\memory_pool.cpp
) do (
    if exist "%%f" (
        "%GCC%" -fsyntax-only -std=gnu++17 !INC! -D ARDUINO=10812 -D ESP32 "%%f" 2>>"%OUT%"
        if errorlevel 1 (
            echo FAIL: %%f
            set /a FAILED+=1
        ) else (
            echo ok  : %%f
            set /a OK+=1
        )
    ) else (
        echo skip: %%f
    )
)

echo.
echo OK=!OK! FAILED=!FAILED!
if !FAILED! GTR 0 exit /b 1
exit /b 0
