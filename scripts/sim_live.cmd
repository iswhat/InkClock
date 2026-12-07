@echo off
REM ============================================================
REM  InkClock 可视化仿真（一条命令跑完）
REM
REM  做什么：
REM    1. 编译 esp32-wokwi 环境
REM    2. 用 CDP 驱动 wokwi.com 的仿真面板
REM    3. 自动点播放、抓串口、截图
REM    4. 对启动日志做断言
REM
REM  用法：
REM    scripts\sim_live.cmd            只跑，不重新编译
REM    scripts\sim_live.cmd build      先编译再跑
REM    scripts\sim_live.cmd build 90   编译 + 跑 90 秒
REM ============================================================
setlocal enabledelayedexpansion
cd /d "%~dp0.."

set DO_BUILD=%~1
set WAIT=%~2
if "%WAIT%"=="" set WAIT=55

if /i "%DO_BUILD%"=="build" (
  echo [1/3] 编译 esp32-wokwi ...
  python -m platformio run -e esp32-wokwi
  if errorlevel 1 (
    echo BUILD FAILED
    exit /b 1
  )
  echo [1/3] 生成 wokwi 镜像 ...
  python scripts\wokwi_prepare.py esp32-wokwi
) else (
  echo [1/3] 跳过编译
)

echo [2/3] 启动仿真并截图 ...
python scripts\wokwi_cdp.py --wait %WAIT% --out temp\sim.png
if errorlevel 1 (
  echo SIM FAILED
  exit /b 1
)

echo [3/3] 完成。截图: temp\sim.png
endlocal
