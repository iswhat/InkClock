import subprocess, pathlib, time, os

BASE = pathlib.Path(__file__).resolve().parent.parent
PHP = BASE / "tools" / "php" / "php.exe"
WS = BASE / "webserver_php"

CREATE_BREAKAWAY_FROM_JOB = 0x01000000
DETACHED_PROCESS = 0x00000008
CREATE_NEW_PROCESS_GROUP = 0x00000200
CREATE_NO_WINDOW = 0x08000000

flags = DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP | CREATE_NO_WINDOW | CREATE_BREAKAWAY_FROM_JOB

out = open(BASE / "tools" / "php_server.out.log", "ab", buffering=0)
err = open(BASE / "tools" / "php_server.err.log", "ab", buffering=0)

try:
    p = subprocess.Popen(
        [str(PHP), "-S", "127.0.0.1:8899", "-t", "public", "public/router.php"],
        cwd=str(WS), stdout=out, stderr=err, stdin=subprocess.DEVNULL,
        creationflags=flags,
    )
    mode = "breakaway"
except OSError as e:
    print("breakaway failed:", e, "-> fallback shell")
    p = subprocess.Popen(
        f'start "" /b "{PHP}" -S 127.0.0.1:8899 -t public public/router.php',
        cwd=str(WS), shell=True, stdout=out, stderr=err, stdin=subprocess.DEVNULL,
        creationflags=DETACHED_PROCESS | CREATE_NO_WINDOW,
    )
    mode = "shell"

(BASE / "tools" / "php_server.pid").write_text(str(p.pid))
time.sleep(3)
print(f"mode={mode} pid={p.pid} poll={p.poll()}")
