@echo off
REM ============================================================
REM  InkClock verification suite
REM  Usage: scripts\verify.cmd [all|logic|compile|backend|frontend|sim]
REM ============================================================
setlocal enabledelayedexpansion
cd /d "%~dp0.."

set MODE=%1
if "%MODE%"=="" set MODE=all
set FAILED=0

echo.
echo ============================================================
echo   InkClock verification   mode=%MODE%
echo ============================================================

if /i "%MODE%"=="all" goto :all

if /i "%MODE%"=="logic"    goto :step_logic
if /i "%MODE%"=="compile"  goto :step_compile
if /i "%MODE%"=="backend"  goto :step_php
if /i "%MODE%"=="frontend" goto :step_front
if /i "%MODE%"=="sim"      goto :step_sim

echo Unknown mode: %MODE%
exit /b 2

REM ============================================================
REM  ALL
REM ============================================================
:all
call :run_logic
call :run_compile
call :run_php
call :run_smoke
call :run_front
call :run_sim
goto :summary

REM ============================================================
REM  Individual steps
REM ============================================================
:step_logic
call :run_logic
goto :summary

:step_compile
call :run_compile
goto :summary

:step_php
call :run_php
call :run_smoke
goto :summary

:step_front
call :run_front
goto :summary

:step_sim
call :run_sim
goto :summary

REM ============================================================
REM  Subroutines
REM ============================================================
:run_logic
echo.
echo [1/6] Firmware logic tests (Python reference + source consistency)
python scripts\test_logic.py
if errorlevel 1 ( echo   ^>^> LOGIC FAILED & set FAILED=1 ) else ( echo   ^>^> logic OK )
goto :eof

:run_compile
echo.
echo [2/6] Compile-level check (ESP32 cross compiler, real translation units)
call scripts\compile_check.cmd
if errorlevel 1 ( echo   ^>^> COMPILE FAILED & set FAILED=1 ) else ( echo   ^>^> compile OK )
goto :eof

:run_php
echo.
echo [3/6] PHP syntax check (all files)
powershell -NoProfile -Command "$e=0;$n=0; Get-ChildItem -Recurse -Filter *.php webserver_php | ForEach-Object { $n++; $r = & tools\php\php.exe -l $_.FullName 2>&1; if ($r -notmatch 'No syntax errors') { $e++; Write-Output ('FAIL: ' + $_.FullName) } }; Write-Output ('  php files=' + $n + ' errors=' + $e); if ($e -gt 0) { exit 1 }"
if errorlevel 1 ( echo   ^>^> PHP SYNTAX FAILED & set FAILED=1 ) else ( echo   ^>^> php OK )
goto :eof

:run_smoke
echo.
echo [4/6] PHP backend runtime smoke test
python scripts\smoke_backend.py
if errorlevel 1 ( echo   ^>^> BACKEND FAILED & set FAILED=1 ) else ( echo   ^>^> backend OK )
goto :eof

:run_front
echo.
echo [5/6] Frontend inline JS syntax check
tools\node\node-v22.12.0-win-x64\node.exe scripts\check_inline_js.mjs
if errorlevel 1 ( echo   ^>^> FRONTEND FAILED & set FAILED=1 ) else ( echo   ^>^> frontend OK )
goto :eof

:run_sim
echo.
echo [6/6] Wokwi firmware simulation (CDP visual runner)
python scripts\wokwi_cdp.py --wait 55 --out temp\sim.png
if errorlevel 1 ( echo   ^>^> SIM FAILED & set FAILED=1 ) else ( echo   ^>^> sim OK )
goto :eof

REM ============================================================
:summary
echo.
echo ============================================================
if %FAILED%==0 (
    echo   RESULT: ALL PASSED
) else (
    echo   RESULT: FAILURES DETECTED
)
echo ============================================================
endlocal & exit /b %FAILED%
