# InkClock

**A networked e-paper desktop information terminal.** It shows time, date, lunar calendar / Gan-Zhi, weather, stocks, daily quotes, messages and notifications on a 4.2" three-color e-paper (or TFT) display, and connects over WiFi to a server you control (PHP **or** Cloudflare Worker) for provisioning, remote configuration, message push and signed OTA firmware updates.

The repository contains the whole production chain: **firmware → hardware configurator → two interchangeable backends → simulation & test scripts → tools and docs**.

---

## Repository layout

| Path | Contents |
| --- | --- |
| `code/` | Device firmware (PlatformIO, C++ / Arduino, ESP32 primary + ESP8266 compatible) |
| `webserver_php/` | PHP backend (SQLite, vanilla PHP, bundled admin web UI) |
| `webserver_worker/` | Cloudflare Worker backend (TypeScript + D1, independent implementation of the same contract) |
| `hardware/` | Hardware configurator (`hardware/hardware_selector.html` in any browser: pick parts → hardware config + price) |
| `scripts/` | Simulation, build and regression scripts (virtual display renderer, Worker e2e test, …) |
| `tools/` | Bundled helper tools (PHP runtime, cppcheck, …) |
| `docs/` | Documentation (requirements, tasks, audits, simulation guides, review reports) |
| `temp/` | Scratch scripts and logs (not tracked, safe to clean) |

---

## Components

### 1. Firmware (`code/`)

- PlatformIO + Arduino framework; **ESP32** (main target) and **ESP8266** (compatible, some features degraded).
- Displays: e-paper via `GxEPD2` (`GxEPD2_420c` 4.2" tri-color) and TFT via `TFT_eSPI` + `ILI9341`; both implement the same `IDisplayDriver` and share `display_manager` (selected at compile time).
- Modules (`code/src/`): `coresystem/` (config with AES-256 WiFi credentials, event bus, storage, plugin scheduler, memory manager, logging, security utils), `application/` (network, API client, on-board web config server, firmware version check, display manager split into widgets/layout/alarm), `drivers/` (display, touch, climate, light, RTC, power), `plugins/` (clock, weather, stocks, messages…).
- Firmware updates (TF card or OTA) require **SHA-256 + ECDSA signature**; the trusted public key is compiled in via `INKCLOCK_FIRMWARE_PUBLIC_KEY` (`code/src/coresystem/config.h`) and the device **refuses all updates when no key is configured (fail-closed)**.
- Modules can be trimmed per hardware configuration (no module → no code/driver in the image).

### 2. PHP backend (`webserver_php/`)

- Vanilla PHP + SQLite. Document root is `webserver_php/public/` (`public/index.php` front controller, `public/router.php` for the built-in server).
- Admin UI is a set of static pages (`public/*.html`): login/register, devices, device screens, messages, notifications, groups, tags, firmware, plugins, users, system settings and system logs (`logs.html`). Every admin page loads `js/security.js` (HTML escaping + automatically moves `api_key` from the URL query string into the `Authorization: Bearer` header) and `css/mobile-adaptation.css` (the mobile sidebar toggle is wired in `js/menu.js`).
- The gateway controller is split by responsibility: `ApiGatewayController` keeps the entry point and shared state, while cache, request guard, routing, JWT, resilience, session, observability and plugin/config live in `src/Controller/ApiGateway/*Trait.php`.
- Auth: JWT (HS256, constant-time verification, `exp` mandatory) + per-device API keys; public endpoints are whitelisted explicitly, everything else is authenticated.
- Local automated tests (no server or database required):

  ```bat
  tools\php\php.exe webserver_php\tests\run_unit_tests.php
  ```

  Covers route→controller method existence, gateway split & JWT/permission unit tests, frontend static reference integrity, and security/mobile regression constraints.
- Run locally:

  ```bat
  tools\php\php.exe -S 127.0.0.1:8080 -t webserver_php\public webserver_php\public\router.php
  ```

- Configuration lives in `webserver_php/.env` (see `.env.example`); the SQLite database is created on first start under `webserver_php/db/`.

### 3. Worker backend (`webserver_worker/`)

- Cloudflare Workers + D1 implemented in TypeScript; routes/auth/response format follow `docs/API_CONTRACT.md`. It is a **multi-runtime alternative** to PHP and runs independently.
- Key files: `src/index.ts` (entry & middleware chain), `src/router.ts`, `src/middleware.ts`, `src/controllers/*`, `schema.sql`, `wrangler.toml`.
- Commands (inside `webserver_worker/`):

  ```bat
  npx tsc --noEmit
  npx tsc
  npx wrangler d1 execute inkclock --local --file=./schema.sql
  npx wrangler dev --local
  npx wrangler deploy
  ```

- End-to-end regression from the repo root: `python scripts\test_worker_e2e.py` (spawns `wrangler dev --local` and exercises auth + business flows).

### 4. Hardware configurator (`hardware/`)

Open `hardware/hardware_selector.html` in a browser, tick mainboard / display / sensors and get the component list and reference price. The resulting combination determines which firmware modules and pin map are enabled (written to `/config/hardware.json` in the device's SPIFFS and read at first boot).

### 5. Simulation & verification (`scripts/`, `docs/`)

- Virtual display: a firmware-side driver exports a 2bpp frame buffer over serial; host scripts render it to PNG and overlay system-font text — UI verification without hardware.
- Wokwi / QEMU setup: see `docs/SIMULATION.md`, `docs/WOKWI_VSCODE_SETUP.md`, `docs/SIMULATOR_STRATEGY.md`.
- Without hardware, run boot/stability regression with `python scripts/perf_sim.py` (QEMU, `esp32-qemu` env); baseline results in `docs/SIMULATION_PERF.md`.
- Firmware verification is three-level: **L1 compiles / L2 boot assertions pass / L3 behavior (frame buffer / serial) matches expectation**.

---

## Quick start

### Build firmware

```bat
cd code
python -m platformio run -e esp32-wroom-32
python -m platformio run -e nodemcuv2
```

Simulation environments: `esp32-virt` (virtual display), `esp32-tft` (TFT), `esp32-wokwi` (Wokwi-compatible image).

### Flash & provision

1. Flash the matching PlatformIO environment;
2. On first boot the device enters provisioning (AP hotspot / serial): enter WiFi credentials and backend URL;
3. The on-board web config page (`http://<device-ip>/`) shows status, lets you configure modules and trigger firmware checks.

### Deploy a backend (pick one)

- PHP: point the site root at `webserver_php/public/`, fill `.env`, run PHP 8 + SQLite;
- Worker: configure `webserver_worker/wrangler.toml` and `.dev.vars` (JWT_SECRET / API_KEY …), import `schema.sql`, then `npx wrangler deploy`.

Both backends share the same API contract; switching is just a URL change on the device.

---

## Documentation index

| Document | Purpose |
| --- | --- |
| `docs/P0-P3_TASKS.md` | Productization task list and dependencies (P0 baseline → P1 quality → P2 features → P3 release) |
| `docs/REQUIREMENTS_ALIGNMENT_REPORT.md` | Requirements vs implementation alignment report |
| `doc/产品需求文档.md` | Product requirements document (Chinese) |
| `docs/API_CONTRACT.md` | Authoritative API contract for both backends |
| `docs/STATIC_AUDIT_REPORT.md`, `docs/CODE_REVIEW_2026-12.md` | Static audit and code review records |
| `docs/BACKEND_OPTIONS.md` | Choosing between PHP and Worker backends |
| `docs/reviews/` | Per-module review reports (Worker / firmware / PHP) |
| `docs/SIMULATION.md` etc. | Simulation and verification guides |
| `readme.md` / `README_EN.md` | Chinese / English README |

---

## Development conventions

- All sources are UTF-8. Every change must pass: firmware builds for `esp32-wroom-32` / `esp32-virt` / `nodemcuv2`; Worker `npx tsc --noEmit` + `scripts/test_worker_e2e.py`; PHP `php -l` + `tests/run_unit_tests.php`.
- Never commit secrets (credentials, tokens, API keys, passwords, connection strings). Local secrets go to `.dev.vars` / `.env`, both untracked.
- Documentation must match the actual code; rewrite stale statements instead of keeping them.
- Update the READMEs whenever a change affects behavior or usage.

## HTTPS/TLS certificate validation

- **Enabled by default**: `api.tls_verify` defaults to `true`. On ESP32, when `api.tls_ca_cert` is not set, a built-in bundle of common public root CAs is used (ISRG X1/X2, GTS R1/R3/R4, DigiCert Global Root G2, GlobalSign Root CA - R3, Amazon Root CA 1, USERTrust RSA, Sectigo Public Server Authentication Root R46).
- **Custom CA**: for private or specific services, set `api.tls_ca_cert` to a PEM root certificate (multiple certificates may be concatenated).
- **ESP8266**: PEM root-CA validation is supported (BearSSL `X509List` + `setTrustAnchors`). Due to tight DRAM only a compact built-in bundle is included (ISRG Root X1 + GTS Root R1, ~3.8KB flash); `api.tls_ca_cert` overrides it, and `-DINKCLOCK_ESP8266_BUILTIN_CA=0` disables the built-in bundle (validation then requires `api.tls_ca_cert`).
- **Time sync**: certificate validity checks require system time; after an NTP sync succeeds the firmware writes the time to the system clock (`settimeofday`).
- **Explicit opt-out** (debug only): set `api.tls_verify=false` (a log line states validation is skipped).
- **Firmware update signatures**: ECDSA P-256 via mbedtls on ESP32 and BearSSL on ESP8266 (DER and 64-byte raw signatures supported); a failed or unavailable verification always rejects installation (fail-closed).

## Known limitations

- Dynamic plugin loading is not feasible on ESP32; Web plugin create/delete endpoints return `/plugins?error=unsupported` (online data-source configuration is provided separately).
- The built-in root bundle is a subset of common public CAs (10 roots on ESP32, 2 compact roots on ESP8266); other CAs require configuring `api.tls_ca_cert`. If the ESP8266 built-in bundle is disabled and `api.tls_ca_cert` is empty, it runs without certificate validation (logged).
- The current hardware lineup covers the 4.2-inch tri-color e-paper and TFT displays; other panel types are extended through the hardware selector.
