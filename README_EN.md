# InkClock — E-Paper Clock & Perpetual Calendar

[中文](readme.md) · [Docs](docs/) · [API Contract](docs/API_CONTRACT.md)

A desk clock you can leave running for years. Open firmware, self-hosted backend,
composable hardware — from sensors to layout, everything is optional.

> **Status**: firmware builds on all three target platforms; both backend runtimes
> (PHP and Cloudflare Worker) are implemented. The module layer is under
> refactoring — see [Known Limitations](#known-limitations).

---

## Architecture

Four parts, all talking HTTP + JSON:

```
        ┌──────────────┐         ┌───────────────────┐
        │   Firmware   │◄───────►│     Backend       │
        │  ESP32/C3    │  HTTP   │  PHP or Worker    │
        │  E-paper/TFT │  +JSON  │  one API contract │
        └──────┬───────┘         └─────────┬─────────┘
               │                           │
          I2C / SPI                   REST / JSON
               │                           │
        ┌──────┴───────┐         ┌─────────┴─────────┐
        │  Sensors /   │         │   Web Frontend    │
        │  Buttons     │         │   34 admin pages  │
        └──────────────┘         └───────────────────┘
```

| Part | Directory | Stack | Size | Status |
|---|---|---|---|---|
| **Firmware** | `code/` | C++ / PlatformIO / Arduino | 181 files · 51k lines | builds on 3 targets (measured) |
| **Backend A** | `webserver_php/` | PHP 8.3 + SQLite | 71 files · 21k lines | running, 118 routes |
| **Backend B** | `webserver_worker/` | TypeScript + Workers + D1 | 27 files · 4.5k lines | complete, local only |
| **Frontend** | `webserver_php/public/` | plain HTML/JS/CSS | 34 pages + 21 JS | some pages unconnected |

**Why two backends**: the same 118-route contract runs either on any PHP 8.3 host
or on Cloudflare's free tier. Firmware and frontend only need to switch the API
base URL. See [docs/BACKEND_OPTIONS.md](docs/BACKEND_OPTIONS.md).

---

## 1. Firmware

E-paper clock firmware for ESP32 / ESP8266. Built around a driver-registry
architecture: display, sensors and buttons are assembled dynamically from the
detected hardware.

### Supported hardware

**MCUs** (configured and build-verified in `platformio.ini`)

| Environment | Chip | Purpose |
|---|---|---|
| `esp32-wroom-32` | ESP32-WROOM-32 | primary target |
| `esp32-c3-devkitc-02` | ESP32-C3 | compact builds |
| `nodemcuv2` | ESP8266 | low cost, tight RAM |

**Display**: two drivers behind one `IDisplayDriver`, selected by `DISPLAY_TYPE`
in `config.h`.

| Driver | Library | Panel | Use |
|---|---|---|---|
| `EinkDisplay` | GxEPD2 1.6.7 | GDEW042Z15 4.2" tri-color 400×300 / GDEW075Z08 7.5" | real hardware |
| `TftDisplay` | TFT_eSPI 2.5.43 | ILI9341 240×320 | simulation, fast layout checks |
| `VirtualDisplay` | none (memory bitmap) | 400×300 · 2bpp | render UI without hardware |

Only one at a time — Flash sits at 78–81% across the three targets, and
`GxEPD2` + `TFT_eSPI` together overflow the app partition.

```c
// code/src/coresystem/config.h
#define DISPLAY_TYPE EINK_42_INCH_HEMA      // e-paper (default)
#define DISPLAY_TYPE DISPLAY_TFT_ILI9341    // TFT
```

**Sensors** (29 drivers, auto-probed, skipped when absent)

| Category | Models |
|---|---|
| Temperature / humidity | DHT11/22, AM2302, SHT20/21/30/40, HTU21D, HDC1080, SI7021 |
| Pressure | BMP180/280/388, BME280, BME680, LPS25HB |
| Air quality | SGP30, MQ-2/5/7/135, TGS2600 |
| Light | BH1750, GY30, TSL2561, SI1145 |
| Presence | HC-SR501, HC-SR505, RE200B, LD2410 |
| Flame | IR flame sensor |

### Build and flash

```bash
cd code
python -m platformio run -e esp32-wroom-32               # build
python -m platformio run -e esp32-wroom-32 -t upload    # flash
```

> On Windows use `python -m platformio` rather than `platformio` — it avoids
> application-control policies intercepting the executable.

**Use the bundled partition table** (`code/partitions_inkclock.csv`, 1.375 MB SPIFFS).
The default table makes `SPIFFS.begin()` return `ESP_ERR_NOT_FOUND (-10025)` and
configs will not persist.

### See the UI without hardware

The virtual display driver keeps drawing in a memory bitmap and dumps it over
serial on `update()`; the host renders it to PNG:

```bash
cd code
python -m platformio run -e esp32-virt       # build virtual-display variant
cd ..
python scripts/run_qemu.py esp32-virt 200    # run in QEMU, raw bytes to temp/
python scripts/render_vdisp.py               # -> temp/frames/frame_*.png
```

No emulator display model required — free, fully local, unlimited runs. Text is
rendered host-side with system fonts, so CJK is readable and positions are exact,
which makes it a practical way to verify layout.

**Wokwi** (optional, visual, needs a personal token and is quota-limited):
`scripts/sim_live.cmd` for the visual runner, `scripts/run_sim.cmd` for serial.
See [docs/SIMULATION.md](docs/SIMULATION.md).

---

## 2. Backend

Both runtimes implement **the same 118-route contract**.
[docs/API_CONTRACT.md](docs/API_CONTRACT.md) is the single source of truth —
change it first, then the implementations.

### A. PHP + SQLite (`webserver_php/`)

Works on any PHP 8.3 host, no extra services.

```bash
cd webserver_php
php -S 0.0.0.0:8000 -t public
```

- 71 PHP files, zero syntax errors
- Auth handled centrally by `ApiAuthMiddleware`, mounted in `public/index.php`,
  with a whitelist for public endpoints
- SQLite database, no daemon

### B. Cloudflare Workers + D1 (`webserver_worker/`)

Zero-ops option, fits within Cloudflare's free tier.

```bash
cd webserver_worker
npm install
npm run typecheck        # tsc, zero errors
npm run dev              # local dev
npm run db:init:local    # create 17 tables locally
npm run deploy           # deploy
```

- 17 tables, isomorphic with the PHP schema
- All 118 routes implemented, 24.64 KB gzipped
- Known: remote D1 not yet provisioned

---

## 3. Web Frontend

34 pages, plain HTML/JS/CSS, no build step, served directly by the backend.

| Group | Pages | Purpose |
|---|---|---|
| Core | `dashboard` `devices` `groups` `tags` | overview, device list, groups, tags |
| Device config | `device-screen-*` × 14 | per-size e-paper layout (1.02"–7.5") |
| Operations | `firmware` `messages` `notifications` `plugins` `system` | OTA, messages, notifications, plugins, system |
| Account | `login` `register` `forgot-password` `profile` `users` | auth and user management |
| Misc | `index` `config` `settings` `api-docs` `offline` … | home, config, API docs, offline |

The 14 `device-screen-*` layout pages are mostly static mockups; API wiring is
in progress.

### Boundaries between the two management entry points

This project has two web entry points. **They are not duplicates — they are
deliberately scoped differently**:

| | Admin backend (`webserver_*/public`) | On-device panel (built into firmware) |
|---|---|---|
| Role | **primary management entry** | **offline recovery entry** |
| URL | the server domain | device hotspot `192.168.4.1` or LAN IP |
| Auth | `users` table + JWT, multi-account / multi-role | single account (`web_server.auth.*`), random factory password |
| Data | global: devices, groups, tags, messages, firmware | local only: WiFi, config, device status |
| Requires | reachable server | **no external service at all** |

**Why the on-device panel cannot be removed**: the device must be able to
configure WiFi on first boot (step 4 of [Quick Start](#quick-start)), and at
that moment the server is unreachable. The on-device panel is the only thing
serving that factory-provisioning path.

**So its feature set is intentionally narrow**: only what is needed to restore
connectivity without a server — WiFi provisioning, network status, device info,
restart, factory reset. Everything else (multi-user, device groups, firmware
push, message templates, …) lives only in the admin backend.

**The two do not share data on purpose**: the on-device account is a
single-account emergency credential and is not in the `users` table; users
created in the backend do not exist on the device. This is not something to
"unify".

---

## Quick Start

**Just want to see the UI**: follow [See the UI without hardware](#see-the-ui-without-hardware)
— three commands, no hardware.

**Want a working system**:

1. Start a backend (PHP or Worker, either one)
2. Build and flash the firmware
3. On first boot the device opens a hotspot `InkClock-XXXX`
4. Connect to it and open `192.168.4.1` to configure WiFi
5. Register the device in the admin panel — afterwards you can change settings
   and push firmware remotely

**Before flashing**, set `WEB_SERVER_URL` in `code/src/coresystem/config.h` to
your backend address. `WEATHER_API_URL` takes a weather provider if you want one.

---

## Verification

```bash
scripts\verify.cmd              # all six stages
scripts\verify.cmd compile      # firmware build only
scripts\verify.cmd backend      # backend only
```

| Stage | What | Status |
|---|---|---|
| 1 Logic | Python reference impl + source consistency | ✅ |
| 2 Compile | real translation units, cross compiler | ✅ |
| 3 PHP lint | full `php -l`, 71 files | ✅ 0 errors |
| 4 Backend smoke | real boot + endpoint probes | ✅ |
| 5 Frontend | inline JS syntax | ✅ |
| 6 Simulation | Wokwi boot assertions | ⚠️ needs token |

### Toolchain

Local binaries are **not** committed (they once were, which meant cloning a
50k-line source tree pulled 238 MB). Fetch what you need after checkout:

```cmd
python scripts\setup_toolchain.py          # QEMU emulator (~72 MB)
python scripts\setup_toolchain.py --check  # check only, no download
```

| Tool | Location | How to get it |
|---|---|---|
| QEMU | `tools/qemu/` | `scripts\setup_toolchain.py` |
| PHP | `tools/php/` | download PHP 8.3 NTS, unpack here |
| Node | `D:\Program Files\nodejs` | `winget install OpenJS.NodeJS.LTS --location "D:\Program Files\nodejs"` |
| Wokwi CLI | `tools/wokwi/` | `npm i -g @wokwi/cli`, needs a personal token |

Simulation itself needs no download — if `tools/qemu/` already exists the
script exits immediately.

### Maintenance scripts

One-off and maintenance scripts are not in the `webserver_php/` root
(only `index.php` lives there). They sit in `webserver_php/tools/maintenance/`
and refuse to run over HTTP:

```cmd
php webserver_php/tools/maintenance/reset_password.php <user> <new-password>
php webserver_php/tools/maintenance/check_password.php <user> [password-to-check]
```

Requesting them through a browser returns 403.
`webserver_php/.htaccess` and `webserver_php/nginx-security.conf` additionally
block `tools/`, database files and dotfiles at the web layer — two independent
layers, so a stray script dropped back into the root still can't be reached.

---

## Repository Layout

```
InkClock/
├── code/                    # firmware
│   ├── src/
│   │   ├── application/     # display, time, weather, messages, power…
│   │   ├── coresystem/      # registries, DI, config, storage
│   │   ├── drivers/         # display, sensors, audio
│   │   ├── extensions/      # plugins
│   │   └── main.cpp
│   └── platformio.ini
├── webserver_php/           # backend · PHP 8.3 + SQLite
│   ├── public/              # entry point + frontend assets
│   └── src/                 # Controller / Model / Service
├── webserver_worker/        # backend · Cloudflare Workers + D1
│   ├── schema.sql           # 17 tables
│   └── src/                 # 118 routes
├── scripts/                 # build, simulation, verification
├── tools/                   # dev tools (binaries not committed)
├── doc/                     # user & hardware docs (zh + en)
└── docs/                    # engineering docs
```

**Naming**: backends live under `webserver_<runtime>/`. New language
implementations follow the same prefix and the contract checker picks them up
automatically.

---

## Documentation

**User & hardware** (`doc/`, bilingual)

[Project overview](doc/Project%20Description%20Document.md) ·
[PRD](doc/Product%20Requirements%20Document.md) ·
[DIY build](doc/DIY%20Manufacturing%20Guide.md) ·
[Material selection](doc/Hardware%20Material%20Selection%20Guide.md) ·
[Circuit design](doc/Circuit%20Design%20Guide.md) ·
[Dev hardware](doc/Development%20Hardware%20Description.md) ·
[Drivers](doc/Driver%20Documentation.md) ·
[Secondary development](doc/System%20Secondary%20Development%20Guide.md) ·
[Simulation setup](doc/Simulator%20and%20Test%20Environment%20Setup%20Guide.md)

**Engineering** (`docs/`)

[API contract](docs/API_CONTRACT.md) · [Backend options](docs/BACKEND_OPTIONS.md) ·
[Task list](docs/P0-P3_TASKS.md) · [Optimization checklist](docs/OPTIMIZATION_CHECKLIST.md) ·
[Simulation strategy](docs/SIMULATOR_STRATEGY.md) · [Static audit](docs/STATIC_AUDIT_REPORT.md)

---

## Known Limitations

Stated plainly:

| Limitation | Impact | Note |
|---|---|---|
| **Module layer not active** | Device boots and draws, but display/button/scene modules are not wired in | The module registry is never called project-wide; enabling it surfaces unimplemented symbols (`PowerManager::updatePowerState`, two conflicting `PluginManager` APIs, undefined globals). Being fixed |
| `display_manager.cpp` at 165 KB | 130+ drawing functions duplicated per screen size | needs decomposition |
| 14 static frontend pages | `device-screen-*` have no API wiring | pending |
| Remote D1 not provisioned | Worker backend is local-only for now | pending |
| Flash at 78–81% | display drivers mutually exclusive; C3 already at 81.1% | space/feature trade-off |

---

## Contributing

Issues, pull requests, documentation fixes and hardware compatibility reports are
all welcome.

**Style**: PascalCase classes, camelCase methods and variables, UPPER_SNAKE
constants; Doxygen comments on classes and methods; no function over 100 lines.

**Run `scripts\verify.cmd` before changing code** and make sure the baseline is green.

---

## License

[MIT](LICENSE).
