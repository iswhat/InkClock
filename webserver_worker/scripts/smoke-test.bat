@echo off
setlocal enabledelayedexpansion
set BASE=http://127.0.0.1:8790
set PASS=0
set FAIL=0

echo ============================================================
echo   InkClock Worker 端到端冒烟测试
echo ============================================================

echo.
echo [1] 健康检查
curl -s -m 10 %BASE%/health > _r.json
findstr /C:"\"success\":true" _r.json >nul && (echo   PASS && set /a PASS+=1) || (echo   FAIL && set /a FAIL+=1 && type _r.json)

echo.
echo [2] 服务信息
curl -s -m 10 %BASE%/ > _r.json
findstr /C:"InkClock API" _r.json >nul && (echo   PASS && set /a PASS+=1) || (echo   FAIL && set /a FAIL+=1 && type _r.json)

echo.
echo [3] 用户存在检查
curl -s -m 10 %BASE%/api/user/exist > _r.json
findstr /C:"exist" _r.json >nul && (echo   PASS && set /a PASS+=1) || (echo   FAIL && set /a FAIL+=1 && type _r.json)

echo.
echo [4] 创建首个管理员
curl -s -m 10 -X POST %BASE%/api/user/first-admin -H "Content-Type: application/json" -d "{\"username\":\"admin\",\"password\":\"Admin12345\"}" > _r.json
findstr /C:"管理员创建成功" _r.json >nul && (echo   PASS && set /a PASS+=1) || (echo   FAIL - 可能已存在 && set /a FAIL+=1 && type _r.json)

echo.
echo [5] 管理员登录
curl -s -m 10 -X POST %BASE%/api/user/login -H "Content-Type: application/json" -d "{\"username\":\"admin\",\"password\":\"Admin12345\"}" > _r.json
findstr /C:"登录成功" _r.json >nul && (echo   PASS && set /a PASS+=1) || (echo   FAIL && set /a FAIL+=1 && type _r.json)

REM 提取 token
for /f "usebackq delims=" %%A in (`powershell -NoProfile -Command "(Get-Content _r.json -Raw | ConvertFrom-Json).data.token"`) do set TOKEN=%%A
if defined TOKEN (echo   token 长度: 已获取) else (echo   token 获取失败)

echo.
echo [6] 未授权访问被拒绝
curl -s -m 10 -o _r.json -w "%%{http_code}" %BASE%/api/user/info > _code.txt
set /p CODE=<_code.txt
if "!CODE!"=="401" (echo   PASS ^(401^) && set /a PASS+=1) || (echo   FAIL 期望401 实际!CODE! && set /a FAIL+=1)

echo.
echo [7] 带 TOKEN 获取用户信息
curl -s -m 10 %BASE%/api/user/info -H "Authorization: Bearer %TOKEN%" > _r.json
findstr /C:"\"success\":true" _r.json >nul && (echo   PASS && set /a PASS+=1) || (echo   FAIL && set /a FAIL+=1 && type _r.json)

echo.
echo [8] 设备注册（带 API Key 前先验证 401）
curl -s -m 10 -o _r.json -w "%%{http_code}" -X POST %BASE%/api/device -H "Content-Type: application/json" -d "{\"mac_address\":\"AA:BB:CC:DD:EE:01\",\"model\":\"E1001\"}" > _code.txt
set /p CODE=<_code.txt
if "!CODE!"=="401" (echo   PASS ^(无Key拒绝^) && set /a PASS+=1) || (echo   FAIL 期望401 实际!CODE! && set /a FAIL+=1)

echo.
echo [9] 不存在的接口返回 404
curl -s -m 10 -o _r.json -w "%%{http_code}" %BASE%/api/nonexistent > _code.txt
set /p CODE=<_code.txt
if "!CODE!"=="404" (echo   PASS ^(404^) && set /a PASS+=1) || (echo   FAIL 期望404 实际!CODE! && set /a FAIL+=1)

echo.
echo [10] 分页接口
curl -s -m 10 %BASE%/api/device -H "Authorization: Bearer %TOKEN%" > _r.json
findstr /C:"total_pages" _r.json >nul && (echo   PASS && set /a PASS+=1) || (echo   FAIL && set /a FAIL+=1 && type _r.json)

echo.
echo ============================================================
echo   通过: !PASS!   失败: !FAIL!
echo ============================================================
del /q _r.json _code.txt 2>nul
endlocal
