"""
InkClock PHP 后台冒烟测试：
  在同一个 Python 进程内启动 PHP 内置服务器，跑完测试再关闭。
避免长驻后台进程被宿主环境回收。
"""
import json
import os
import subprocess
import sys
import time
import urllib.error
import urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PHP = os.path.join(ROOT, 'tools', 'php', 'php.exe')
WEB = os.path.join(ROOT, 'webserver_php')
HOST, PORT = '127.0.0.1', 8099
BASE = f'http://{HOST}:{PORT}'


def start_server():
    env = dict(os.environ)
    env['PHP_CLI_SERVER_WORKERS'] = '1'
    proc = subprocess.Popen(
        [PHP, '-S', f'{HOST}:{PORT}', '-t', 'public', 'public\\index.php'],
        cwd=WEB,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        env=env,
    )
    # 等待端口就绪
    for _ in range(40):
        try:
            urllib.request.urlopen(f'{BASE}/login.html', timeout=1)
            return proc
        except Exception:
            time.sleep(0.25)
    return proc


def request(method, path, body=None, headers=None):
    url = BASE + path
    data = None
    hdrs = dict(headers or {})
    if body is not None:
        data = json.dumps(body).encode()
        hdrs.setdefault('Content-Type', 'application/json')
    req = urllib.request.Request(url, data=data, headers=hdrs, method=method)
    try:
        with urllib.request.urlopen(req, timeout=10) as r:
            raw = r.read()
            return r.status, raw[:400]
    except urllib.error.HTTPError as e:
        raw = e.read()
        return e.code, raw[:400]
    except Exception as e:
        return None, str(e).encode()


def main():
    proc = start_server()
    results = []

    # (method, path, body, headers, expected_status, description)
    checks = [
        ('GET', '/login.html', None, None, 200, '登录页可访问'),
        ('GET', '/js/security.js', None, None, 200, 'XSS 转义库已部署'),
        ('GET', '/api/system/health', None, None, 200, '健康检查(白名单)'),
        ('GET', '/api/system/version', None, None, 200, '版本接口(白名单)'),
        ('GET', '/api/health', None, None, 401, '未授权访问被拒'),
        ('GET', '/api/devices', None, None, 401, '设备列表默认拒绝'),
        ('GET', '/api/gateway/status', None, None, 401, '网关拒绝匿名'),
        ('GET', '/api/user/profile', None, None, 401, '用户资料拒绝匿名'),
        ('POST', '/api/user/login', {'username': 'admin', 'password': 'wrong'}, None, 401, '错误密码被拒'),
        ('POST', '/api/user/register', {'username': 'x', 'password': 'y'}, None, 400, '注册缺参返回404→400'),
    ]

    try:
        for method, path, body, hdrs, expected, desc in checks:
            status, snippet = request(method, path, body, hdrs)
            results.append((method, path, status, snippet, expected, desc))
    finally:
        proc.terminate()
        try:
            proc.wait(timeout=5)
        except Exception:
            proc.kill()

    total = len(results)
    failed = 0

    print(f'{"STATUS":<8} {"EXPECT":<8} {"METHOD":<7} PATH')
    print('-' * 78)
    for method, path, status, _, expected, desc in results:
        mark = 'ok  ' if status == expected else 'FAIL'
        if status != expected:
            failed += 1
        print(f'{str(status):<8} {str(expected):<8} {method:<7} {path}   [{mark}] {desc}')

    if failed:
        print('\n--- 失败详情 ---')
        for method, path, status, snippet, expected, desc in results:
            if status != expected:
                try:
                    text = snippet.decode('utf-8', errors='replace')
                except Exception:
                    text = str(snippet)
                text = text.replace('\n', ' ')[:200]
                print(f'  {path}: expected {expected}, got {status}\n    {text}')

    print('\n' + '-' * 78)
    print(f'total={total}  failed={failed}')
    return 0 if failed == 0 else 1


if __name__ == '__main__':
    main()
