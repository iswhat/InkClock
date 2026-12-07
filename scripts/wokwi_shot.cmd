@echo off
REM Single-shot: start local host, screenshot with headless Chrome, then exit.
REM Each shell call here is an isolated sandbox process, so a background
REM service cannot survive across calls. Hence everything in one run.

setlocal
cd /d "%~dp0.."

set OUT=%~dp0..\temp\wokwi_live.png
set CHROME=C:\Users\iswhat\.qwenpaw\browser\playwright\chromium-1255\chrome-win64\chrome.exe

start "wokwi-host" /MIN cmd /c "python scripts\wokwi_host.py"
timeout /t 6 /nobreak >nul

"%CHROME%" --headless --disable-gpu --no-sandbox --hide-scrollbars --window-size=1280,800 --virtual-time-budget=35000 --screenshot="%OUT%" "http://127.0.0.1:8899/"
echo chrome_exit=%ERRORLEVEL%

if exist "%OUT%" (
  echo FILE_OK
  for %%F in ("%OUT%") do echo size=%%~zF
) else (
  echo FILE_MISSING
)

taskkill /FI "WINDOWTITLE eq wokwi-host*" /F >nul 2>&1
endlocal
