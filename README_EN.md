# InkClock — E-paper Clock & Calendar

[中文](readme.md) · [Docs](docs/) · [API Contract](docs/API_CONTRACT.md)

A desk e-paper clock you can leave on forever: open firmware, self-hosted backend,
composable hardware. ESP32 / ESP8266, with a 4.2" tri-color e-paper panel, an
ILI9341 TFT, or an in-memory virtual display for hardware-free verification.
Two backends implement the same API contract: PHP and Cloudflare Workers.

> **Status**: firmware builds on three platforms (esp32-wroom-32 95.1% / esp32-virt 94.3% /
> nodemcuv2 89.6% flash), PHP backend has 120 routes, Worker backend verified locally.
> See [Known limitations](#known-limitations).

---

## What it does

- **Display**: time / date / Chinese lunar calendar (sexagenary cycle, zodiac, almanac) /
  weather / sensors / calendar / todos, laid out per screen size.
- **Sensing**: auto-detect temperature, humidity, pressure, air quality, light and motion
  sensors; missing hardware is skipped.
- **Configuration**: Wi-Fi setup through the device's own portal (`192.168.4.1`) plus a
  web admin backend (device groups, firmware push, messages, plugins).
- **OTA**: ESP-IDF OTA + ECDSA signature check (ESP8266 fail-closed) + task watchdog +
  SPIFFS config backup.
- **No hardware needed to develop**: the virtual display driver streams the framebuffer
  over serial and the host renders PNGs to check the real layout.

## What it is made of

| Part | Directory | Stack | Size (measured) |
|---|---|---|---|
| Firmware | `code/` | C++ / PlatformIO / Arduino | 200 files · 53k lines |
| Backend A | `webserver_php/` | PHP 8.3 + SQLite | 71 PHP files · 17.8k lines · 120 routes · 17 controllers |
| Backend B | `webserver_worker/` | TypeScript + Cloudflare Workers + D1 | 17 TS files · 3.3k lines · 18 tables |
| Web frontend | `webserver_php/public/` | plain HTML/JS/CSS | 34 pages + 2 JS (incl. 13 static screen previews) |
| Hardware configurator | `hardware/hardware_selector.html` + `tools/generate_firmware.py` | HTML / Python | browser picker + CLI wizard |
| Simulation & checks | `scripts/` | Python / cmd | build, QEMU sim, PNG render, backend smoke, Worker E2E |
| Docs | `doc/` (users/hardware), `docs/` (engineering) | Markdown | 18 + 11 files |

**Why two backends**: one contract of 120 routes can run on any PHP 8.3 host, or inside
Cloudflare's free tier with Workers. The frontend and firmware only switch the API base URL.
See [docs/BACKEND_OPTIONS.md](docs/BACKEND_OPTIONS.md).

---

## How to use it

### 1. Pick hardware → generate the matching firmware

- Open `hardware/hardware_selector.html` in a browser and tick your MCU, display and
  sensors;
- Or run `python tools/generate_firmware.py` for a CLI wizard that emits the minimal config
  and build flags.

Modules your device does not have are not compiled in.

### 2. Build and flash firmware

```bash
cd code
python -m platformio run -e esp32-wroom-32              # build
python -m platformio run -e esp32-wroom-32 -t upload    # flash
```

| Environment | Chip | Purpose |
|---|---|---|
| `esp32-wroom-32` | ESP32-WROOM-32 | primary target |
| `esp32-c3-devkitc-02` | ESP32-C3 | compact option |
| `nodemcuv2` | ESP8266 | low cost |
| `esp32-wokwi` | ESP32 | Wokwi simulation (`-DINKCLOCK_BOOT_LOG`) |
| `esp32-tft` | ESP32 | TFT_eSPI + ILI9341 |
| `esp32-virt` | ESP32 | virtual display (QEMU, hardware-free PNGs) |

- Set `WEB_SERVER_URL` in `code/src/coresystem/config.h` before flashing.
- Display driver is chosen via `DISPLAY_TYPE`: `EINK_42_INCH_HEMA` (GxEPD2 / GDEW042Z15)
  or `DISPLAY_TFT_ILI9341` (TFT_eSPI); `esp32-virt` uses the in-memory virtual display.
- Flash with the bundled partition table `code/partitions_inkclock.csv` (1.375 MB SPIFFS),
  otherwise `SPIFFS.begin()` returns `ESP_ERR_NOT_FOUND`.

### 3. See the UI without hardware

```bash
cd code && python -m platformio run -e esp32-virt && cd ..
python scripts/run_qemu.py esp32-virt 200   # QEMU run, framebuffer over serial
python scripts/render_vdisp.py              # renders temp/frames/frame_*.png
```

Text is drawn with host system fonts (readable Chinese, accurate positions), so the PNGs
can be used to verify the layout. Wokwi visual simulation: `scripts/sim_live.cmd` and
[docs/SIMULATION.md](docs/SIMULATION.md) (needs a personal token).

### 4. Deploy a backend

**A. PHP + SQLite** (any PHP 8.3 host)

```bash
cd webserver_php
php -S 0.0.0.0:8000 -t public
```

Auth is enforced centrally by `ApiAuthMiddleware` mounted in `public/index.php`, with a
whitelist for public endpoints. Maintenance scripts live in
`webserver_php/tools/maintenance/` and refuse web access (403).

**B. Cloudflare Workers + D1** (zero-ops)

```bash
cd webserver_worker
npm install
npm run typecheck
npm run dev          # local
npm run deploy       # deploy (wrangler.toml ships the InkClock D1 ID; swap in your own database_id for your account)
```

### 5. First boot

1. The device starts an AP named `InkClock-XXXX`;
2. Join it and open `192.168.4.1` (the on-device panel works without any backend);
3. Configure Wi-Fi; once the device reaches the backend, register it in the admin site to
   manage configs and push firmware remotely.

---

## Verification

```cmd
scripts\verify.cmd              :: all six stages
scripts\verify.cmd compile      :: build only
scripts\verify.cmd backend      :: backend only
```

Stages: logic self-test → cross-compile → PHP syntax → backend smoke → inline JS syntax →
simulation boot assertions.

Worker has two extra checks (Node required):

```cmd
cd webserver_worker && npm run typecheck
python scripts\test_worker_e2e.py
```

Local tool binaries are not committed (cold checkout used to be 238 MB). Fetch on demand:

```cmd
python scripts\setup_toolchain.py          :: downloads QEMU (~72 MB)
python scripts\setup_toolchain.py --check
```

---

## Documentation

**Users & hardware** (`doc/`, bilingual): project description, product requirements, DIY
build guide, hardware selection, circuit design, dev hardware, drivers, secondary
development, simulator setup.

**Engineering** (`docs/`): [API contract](docs/API_CONTRACT.md) ·
[backend options](docs/BACKEND_OPTIONS.md) · [task list](docs/P0-P3_TASKS.md) ·
[optimization checklist](docs/OPTIMIZATION_CHECKLIST.md) ·
[requirements alignment](docs/REQUIREMENTS_ALIGNMENT_REPORT.md) ·
[static audit](docs/STATIC_AUDIT_REPORT.md) · [simulation strategy](docs/SIMULATOR_STRATEGY.md)

---

## Known limitations

Honest list (measured 2026-12-23):

| Limitation | Notes |
|---|---|
| Module layer (ModuleWrapper) disabled | `INKCLOCK_ENABLE_MODULE_REGISTRY` is undefined; core managers are wired through the DI container + global instances. Enabling it links, but the image is 1,835,436 B vs the 1,769,472 B app partition (103.7%), so it stays off |
| Very small flash headroom | Measured: esp32-wroom-32 95.1% (1,683,200 B), esp32-virt 94.3% (1,667,752 B), nodemcuv2 89.6% (935,971 B); the two display drivers cannot coexist |
| Worker deployed, `ic.eoeoo.com` still 301-hijacked | Deployed `inkclock-api` (version `fa420f9f-312a-4047-880d-9aa84b144d9f`, 132.86 KiB / gzip 25.32 KiB) bound to D1 `inkclock` (ID `5ca055b9-e6e4-45f3-b31f-0bcd3fcc0e35`, 18 tables). `JWT_SECRET` / `API_KEY` are set as production random values via `wrangler secret put`; `wrangler.toml` no longer carries secrets (local dev uses gitignored `webserver_worker/.dev.vars`). `ic.eoeoo.com` is now a Worker Custom Domain (`custom_domain = true`, Cloudflare creates DNS and certificate automatically), but an edge-level redirect rule in the `eoeoo.com` zone returns 301 → `jl.uoouo.com` for every subdomain first: measured `inkclock-api` invocations = 0, `originResponseStatus = 0`, any random subdomain also gets 301 (only the two older Worker custom domains `stu/hb.eoeoo.com` return 200). The wrangler OAuth token has no ruleset permission (`/rulesets` and `/pagerules` both 403), so the rule must be deleted or disabled in the dashboard before the Worker can respond. `inkclock-api.iswhat.workers.dev` is enabled, but workers.dev is unreachable from this network, so end-to-end HTTP is unverified |
| 13 `device-screen-*.html` are static design previews | 12 per-size mockups + `device-screen-ui.html` switcher; hardcoded data, no API calls — kept as layout references by design |
| No physical hardware verification | Only compile-level checks and QEMU virtual-display PNGs; real e-paper refresh, battery life and boot time are not covered |
| Wokwi sim needs a personal token | Optional; the virtual display path needs no token |

---

## License

[MIT](LICENSE)
