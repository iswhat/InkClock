> E:\QwenPaw Documents\InkClock\worker\.devserver.log 2>&1
@echo off
cd /d "E:\QwenPaw Documents\InkClock\worker"
set PATH=E:\QwenPaw Documents\InkClock\tools\node\node-v22.12.0-win-x64;%PATH%
npx.cmd wrangler dev --port 8787 --local >> .devserver.log 2>&1
