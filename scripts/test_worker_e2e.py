#!/usr/bin/env python3
"""Worker 端到端安全回归测试。

启动本地 wrangler dev，验证几项关键安全属性后关闭。

覆盖项：
  1. reset-password 的令牌不可猜测（曾经 token="1" 就能接管 admin）
  2. 设备 API Key 不能访问 user 级接口（曾经是万能钥匙）
  3. 无凭证不能访问需登录接口
  4. 普通用户 JWT 不能访问 admin 接口
  5. 正常注册 / 登录路径未被破坏

前置：
  - 已安装 Node.js（脚本会到 D:\\Program Files\\nodejs 找，也可用 --node 指定）
  - webserver_worker 下已 npm install
  - 本地 D1 已初始化：
      npx wrangler d1 execute inkclock --local --file=./schema.sql

用法：
  python scripts/test_worker_e2e.py
  python scripts/test_worker_e2e.py --port 8901

退出码：全部通过 0，有失败 1。
"""

import argparse
import json
import os
import subprocess
import sys
import threading
import time
import urllib.error
import urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WD = os.path.join(ROOT, 'webserver_worker')

DEFAULT_NODE_DIRS = [r'D:\Program Files\nodejs', r'C:\Program Files\nodejs']

# 与 wrangler.toml 的本地开发变量保持一致
DEV_API_KEY = 'local-dev-api-key-for-device'


def find_node(explicit=None):
    if explicit:
        exe = os.path.join(explicit, 'node.exe') if os.path.isdir(explicit) else explicit
        if os.path.isfile(exe):
            return os.path.dirname(exe), exe
        raise SystemExit('指定的 node 路径不存在: %s' % explicit)

    for d in DEFAULT_NODE_DIRS:
        exe = os.path.join(d, 'node.exe')
        if os.path.isfile(exe):
            return d, exe

    # 退化到 PATH
    for p in os.environ.get('PATH', '').split(os.pathsep):
        exe = os.path.join(p, 'node.exe')
        if os.path.isfile(exe):
            return p, exe

    raise SystemExit('找不到 node.exe，请先安装 Node.js 或用 --node 指定目录')


class Worker:
    def __init__(self, node_dir, node_exe, port, inspector_port):
        self.base = 'http://127.0.0.1:%d' % port
        self.lines = []
        self.opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))

        env = dict(os.environ)
        env['PATH'] = node_dir + os.pathsep + env.get('PATH', '')

        wrangler_js = os.path.join(WD, 'node_modules', 'wrangler', 'bin', 'wrangler.js')
        if not os.path.isfile(wrangler_js):
            raise SystemExit('找不到 wrangler，请先在 webserver_worker 下执行 npm install')

        popen_extra = {}
        if os.name == 'nt':
            popen_extra['creationflags'] = subprocess.CREATE_NEW_PROCESS_GROUP
        self.proc = subprocess.Popen(
            [node_exe, wrangler_js, 'dev', '--local',
             '--ip', '127.0.0.1', '--port', str(port),
             '--inspector-port', str(inspector_port)],
            cwd=WD, env=env,
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            stdin=subprocess.DEVNULL,
            text=True, encoding='utf-8', errors='replace', bufsize=1,
            **popen_extra)

        threading.Thread(target=self._pump, daemon=True).start()

    def _pump(self):
        for line in self.proc.stdout:
            self.lines.append(line.rstrip())
            if len(self.lines) > 300:
                del self.lines[:100]

    def wait_ready(self, timeout=120):
        deadline = time.time() + timeout
        while time.time() < deadline:
            if self.proc.poll() is not None:
                raise SystemExit('wrangler 提前退出，输出：\n' + '\n'.join(self.lines[-20:]))
            code, _ = self.call('GET', '/')
            if code == 200:
                return True
            time.sleep(2)
        raise SystemExit('等待 Worker 就绪超时，输出：\n' + '\n'.join(self.lines[-20:]))

    def call(self, method, path, body=None, headers=None):
        data = json.dumps(body).encode() if body is not None else None
        req = urllib.request.Request(self.base + path, data=data, method=method)
        req.add_header('Content-Type', 'application/json')
        for k, v in (headers or {}).items():
            req.add_header(k, v)
        try:
            with self.opener.open(req, timeout=15) as r:
                return r.status, r.read().decode('utf-8', 'replace')
        except urllib.error.HTTPError as e:
            return e.code, e.read().decode('utf-8', 'replace')
        except Exception as e:
            return None, repr(e)

    def stop(self):
        try:
            self.proc.kill()
        except Exception:
            pass


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--port', type=int, default=8899)
    ap.add_argument('--inspector-port', type=int, default=9231)
    ap.add_argument('--node', default=None, help='Node 安装目录')
    args = ap.parse_args()

    node_dir, node_exe = find_node(args.node)
    w = Worker(node_dir, node_exe, args.port, args.inspector_port)
    failures = []

    try:
        w.wait_ready()
        print('Worker 就绪: %s\n' % w.base)

        def check(name, cond, detail):
            mark = 'PASS' if cond else 'FAIL'
            print('  [%s] %s' % (mark, name))
            if not cond:
                print('         %s' % detail)
                failures.append(name)

        print('P0-1 重置密码令牌不可猜测')
        for tok in ['1', '2', 'admin', '999999', 'a' * 64]:
            code, bodyjson = w.call('POST', '/api/user/reset-password',
                                    {'token': tok, 'new_password': 'NewPass123!'})
            check('token=%-10r 被拒' % tok, code != 200, '%s %s' % (code, bodyjson[:100]))

        print('\nP0-5 鉴权分级')
        # 设备凭证必须通过 X-API-Key 头传递（查询参数通道已移除）
        hdr = {'X-API-Key': DEV_API_KEY}
        code, bodyjson = w.call('GET', '/api/user/settings', None, hdr)
        check('设备 API Key 不能访问 user 接口', code == 403,
              '%s %s' % (code, bodyjson[:100]))

        code, bodyjson = w.call('GET', '/api/system/info', None, hdr)
        check('设备 API Key 不能访问 admin 接口', code == 403,
              '%s %s' % (code, bodyjson[:100]))

        code, bodyjson = w.call('GET', '/api/user/settings?api_key=' + DEV_API_KEY)
        check('查询参数 api_key 不被接受', code in (401, 403),
              '%s %s' % (code, bodyjson[:100]))

        code, bodyjson = w.call('GET', '/api/user/settings')
        check('无凭证不能访问需登录接口', code in (401, 403),
              '%s %s' % (code, bodyjson[:100]))

        print('\n正常路径未被破坏')
        # 先确保库中已有首个管理员（已存在时返回 409），
        # 否则接下来注册的 e2e 用户会成为首用户并自动获得 admin 权限
        w.call('POST', '/api/user/first-admin',
               {'username': 'seed_admin', 'password': 'SeedPass1234!'})
        uname = 'e2e_%d' % int(time.time())
        code, bodyjson = w.call('POST', '/api/user/register',
                                {'username': uname, 'password': 'Test1234!',
                                 'email': 'e2e@example.com'})
        check('注册返回 201', code == 201, '%s %s' % (code, bodyjson[:120]))

        code, bodyjson = w.call('POST', '/api/user/login',
                                {'username': uname, 'password': 'Test1234!'})
        check('登录返回 200', code == 200, '%s %s' % (code, bodyjson[:120]))

        token = None
        if code == 200:
            try:
                token = json.loads(bodyjson)['data']['token']
            except Exception:
                pass

        if token:
            code, bodyjson = w.call('GET', '/api/user/settings', None,
                                    {'Authorization': 'Bearer ' + token})
            check('有效 JWT 可访问 user 接口', code == 200,
                  '%s %s' % (code, bodyjson[:100]))

            code, bodyjson = w.call('GET', '/api/system/info', None,
                                    {'Authorization': 'Bearer ' + token})
            check('普通用户 JWT 不能访问 admin 接口', code == 403,
                  '%s %s' % (code, bodyjson[:100]))
        else:
            check('取得 JWT', False, '登录未返回 token')

    finally:
        w.stop()

    print('\n' + '=' * 60)
    if failures:
        print('失败 %d 项：%s' % (len(failures), ', '.join(failures)))
        return 1
    print('全部通过')
    return 0


if __name__ == '__main__':
    sys.exit(main())
