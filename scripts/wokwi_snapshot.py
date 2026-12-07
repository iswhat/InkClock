"""
在单次进程生命周期内完成：启动宿主 -> 用 Playwright 打开页面 -> 截图 -> 退出。

为什么需要这样：
本环境每个 shell 调用都是独立的沙箱进程，后台常驻服务无法跨调用存活。
因此把「起服务」和「看页面」放进同一次调用里完成。

用法：
    python scripts/wokwi_snapshot.py [--wait 25] [--out shot.png]
"""

import argparse
import asyncio
import os
import sys
import threading
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'scripts'))

import http.server
import socketserver
import wokwi_host


def start_server():
    socketserver.TCPServer.allow_reuse_address = True
    httpd = socketserver.TCPServer(('127.0.0.1', wokwi_host.PORT), wokwi_host.Handler)
    t = threading.Thread(target=httpd.serve_forever, daemon=True)
    t.start()
    return httpd


async def snap(wait_s, out, url):
    from playwright.async_api import async_playwright

    async with async_playwright() as p:
        browser = await p.chromium.launch(headless=True)
        page = await browser.new_page(viewport={'width': 1280, 'height': 800})
        msgs = []
        page.on('console', lambda m: msgs.append(f'[{m.type}] {m.text}'))
        page.on('pageerror', lambda e: msgs.append(f'[pageerror] {e}'))

        await page.goto(url, wait_until='domcontentloaded', timeout=30000)
        await page.wait_for_timeout(wait_s * 1000)

        status = await page.text_content('#status')
        print('STATUS TEXT:', status)

        await page.screenshot(path=out)
        print('screenshot ->', out)

        if msgs:
            print('\n--- console ---')
            for m in msgs[-40:]:
                print(' ', m[:220])

        await browser.close()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--wait', type=int, default=25)
    ap.add_argument('--out', default=os.path.join(ROOT, 'temp', 'wokwi_live.png'))
    ap.add_argument('--url', default=f'http://127.0.0.1:{wokwi_host.PORT}/')
    a = ap.parse_args()

    httpd = start_server()
    time.sleep(1.5)
    try:
        asyncio.run(snap(a.wait, a.out, a.url))
    finally:
        httpd.shutdown()
    return 0


if __name__ == '__main__':
    sys.exit(main())
