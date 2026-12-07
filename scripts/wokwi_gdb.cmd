@echo off
REM 用 Wokwi CLI 启动仿真并开启 GDB 服务，然后由 xtensa gdb 附加，
REM 抓出主固件停在哪（应用启动后无串口输出的问题）。
REM
REM 用法： scripts\wokwi_gdb.cmd
REM 前置： 已设置 WOKWI_CLI_TOKEN

setlocal

set PROJ=%~dp0..\code
set CLI=%~dp0..\tools\wokwi\wokwi-cli.exe
set GDB=%USERPROFILE%\.platformio\packages\tool-xtensa-esp-elf-gdb\bin\xtensa-esp32-elf-gdb.exe
set ELF=%PROJ%\.pio\build\esp32-wroom-32\firmware.elf
set PORT=3333

if "%WOKWI_CLI_TOKEN%"=="" (
    echo ERROR: WOKWI_CLI_TOKEN is not set.
    exit /b 1
)

echo Starting Wokwi with GDB server on port %PORT% ...

REM 后台启动仿真（暂停在启动处），日志落盘
start "wokwi-sim" /B cmd /c ""%CLI%" "%PROJ%" --timeout 120000 --gdb-server-port %PORT% --serial-log-file "%~dp0..\temp\gdb_serial.log" > "%~dp0..\temp\gdb_sim.out" 2>&1"

timeout /t 12 /nobreak >nul

echo.
echo === Attaching gdb ===
"%GDB%" -q -batch ^
  -ex "set pagination off" ^
  -ex "set confirm off" ^
  -ex "target remote localhost:%PORT%" ^
  -ex "monitor reset halt" ^
  -ex "continue" ^
  -ex "echo \n=== INTERRUPT ===\n" ^
  -ex "bt" ^
  -ex "info registers pc" ^
  -ex "detach" ^
  "%ELF%"

echo.
echo === Serial log ===
type "%~dp0..\temp\gdb_serial.log" 2>nul

endlocal
