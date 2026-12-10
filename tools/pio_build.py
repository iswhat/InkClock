import subprocess, pathlib, sys, time

BASE = pathlib.Path(__file__).resolve().parent.parent
CODE = BASE / "code"
LOG = BASE / "tools" / "pio_build_esp32.log"

env = sys.argv[1] if len(sys.argv) > 1 else "esp32-wroom-32"
with open(LOG, "wb") as f:
    p = subprocess.Popen(
        [sys.executable, "-m", "platformio", "run", "-e", env],
        cwd=str(CODE), stdout=f, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL,
    )
    (BASE / "tools" / "pio_build.pid").write_text(str(p.pid))
    print("started", env, "pid", p.pid)
