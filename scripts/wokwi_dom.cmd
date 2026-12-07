@echo off
REM Dump browser console + network failures while loading the host page.
setlocal
cd /d "%~dp0.."

set CHROME=C:\Users\iswhat\.qwenpaw\browser\playwright\chromium-1255\chrome-win64\chrome.exe
set PROFILE=%~dp0..\temp\chrome-prof

start "wokwi-host" /MIN cmd /c "python scripts\wokwi_host.py"
timeout /t 6 /nobreak >nul

"%CHROME%" --headless=new --disable-gpu --no-sandbox --enable-logging=stderr --v=1 --virtual-time-budget=30000 --dump-dom "http://127.0.0.1:8899/" > "%~dp0..\temp\dom.html" 2> "%~dp0..\temp\chrome.log"

echo dumped
for %%F in ("%~dp0..\temp\dom.html") do echo dom_size=%%~zF

taskkill /FI "WINDOWTITLE eq wokwi-host*" /F >nul 2>&1
endlocal
