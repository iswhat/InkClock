@echo off
REM Run the Wokwi CLI simulator with the user-scope WOKWI_CLI_TOKEN injected.
REM
REM The token lives in the User environment scope. VS Code's integrated
REM terminal and the extension host do NOT always inherit it, so we read it
REM explicitly here instead of relying on the ambient environment.
REM
REM This script never prints or writes the token.
REM
REM Usage:
REM   scripts\run_sim.cmd              -> serial-log run
REM   scripts\run_sim.cmd shot         -> screenshot run

setlocal enabledelayedexpansion
cd /d "%~dp0.."
set ROOT=%CD%

for /f "usebackq delims=" %%T in (`powershell -NoProfile -Command "[Environment]::GetEnvironmentVariable('WOKWI_CLI_TOKEN','User')"`) do set "WOKWI_CLI_TOKEN=%%T"

if "%WOKWI_CLI_TOKEN%"=="" (
  echo [ERROR] WOKWI_CLI_TOKEN not found in User environment scope.
  echo         Set it with: setx WOKWI_CLI_TOKEN ^<your-token^>
  exit /b 2
)

set MODE=%1
if "%MODE%"=="" set MODE=serial

cd /d "%ROOT%\code"

if /i "%MODE%"=="shot" (
  "%ROOT%\tools\wokwi\wokwi-cli.exe" . --timeout 120000 --screenshot-part led1 --screenshot-time 20000 --screenshot-file "%ROOT%\temp\sim_shot.png"
) else (
  "%ROOT%\tools\wokwi\wokwi-cli.exe" . --timeout 90000 --serial-log-file "%ROOT%\temp\sim_serial.log"
)

endlocal
