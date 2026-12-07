' 以完全脱离的方式启动 InkClock Worker 本地服务
' 关键：保持 stdin 打开（0< CON），否则 wrangler 会因 stdin 关闭而退出

Set shell = CreateObject("WScript.Shell")
shell.CurrentDirectory = "E:\QwenPaw Documents\InkClock\worker"
cmd = """E:\QwenPaw Documents\InkClock\tools\node\node-v22.12.0-win-x64\node.exe"" " & _
      "node_modules\wrangler\bin\wrangler.js dev --port 8790 --local --ip 127.0.0.1 " & _
      "1>> dev.out.log 2>> dev.err.log < NUL"
' 使用 cmd /c 并 detach；wrangler dev 需要 stdin，这里用 start /B 保持
shell.Run "cmd /c start /B """" " & cmd, 0, False
WScript.Echo "started"
WScript.Sleep 3000
