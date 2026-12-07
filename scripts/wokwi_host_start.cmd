@echo off
REM 常驻运行 InkClock Wokwi 仿真宿主。
REM
REM 为什么需要这个包装：直接 `start /B python ...` 起的进程会随父 shell
REM 退出被回收。用 cmd 的循环 + 独立窗口方式可以让它持续存活。
REM
REM 用法： 双击本文件，或从任意终端执行 scripts\wokwi_host_start.cmd

setlocal
cd /d "%~dp0.."

:loop
echo [%date% %time%] starting wokwi host...
python scripts\wokwi_host.py
timeout /t 3 /nobreak >nul
goto loop
