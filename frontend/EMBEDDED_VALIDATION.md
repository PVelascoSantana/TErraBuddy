# Read-only embedded integration — executed verification

**Date:** 2026-12-10. **Baseline:** `5fc1a8f`, on `feature/frontend`.

The visual prototype was approved and the developer reported completion/export of the autonomous experiment. This increment implements/compiles read-only integration only. No serial port was opened, no firmware/filesystem was uploaded and no on-device flash/NVS was accessed. The supplied experimental files were read only for a temporary filesystem image round-trip; their source bytes remained unchanged.

## Implemented modules

- `MonitoringPublisher.{h,cpp}`: fixed snapshot with short publication/copy critical sections, sequence assignment and acquisition-seen tracking.
- `MonitoringJson.{h,cpp}`: bounded, allocation-free JSON projection with unknown/non-finite values as null. It copies GPSAM results; it never scores or ranks conditions.
- `WebApi.{h,cpp}`: `esp_http_server`, three read-only GET routes and an explicit static asset allowlist. No locks span network sends.
- `FilesystemAccess.{h,cpp}`: mutex arbitration between owner logging and short web reads.
- `WebConfig.h`, `LocalSecrets.example.h`, `.gitignore`: private optional local WiFi credentials, with empty defaults.
- Sketch integration: preserves the evaluation pipeline, adds a fixed-profile context event, publishes complete cycles and starts/retries the optional HTTP server after WiFi connection.
- Frontend: source and OLED availability text reflect the API; approved styling, logo, illustrations and local previews remain intact.

Unchanged implementation modules include SensorManager, RiskEvaluator, HistoryManager, TemporalEvaluator, CombinedRiskEvaluator, PriorityManager, StateManager, AlertManager, StorageManager, UtcLightTracker, DataLogger and DiagnosticDisplay. The archived test directory and botanical JSON files are unchanged.

## Toolchain verification and compilation

| Item | Observed value |
|---|---|
| Bundled Arduino CLI | 1.6.0 |
| Installed Espressif Arduino core | 4.0.0 |
| Installed ESP-IDF version macros | 6.1.1 |
| Compiled board | ESP32 Dev Module |
| Flash / partition | 4 MB / `default.csv` |
| Flash mode / clock / CPU | DIO / 40 MHz / 240 MHz |
| PSRAM | Disabled |
| Application-slot capacity | 1,310,720 bytes |
| LittleFS raw partition | 1,441,792 bytes at `0x290000` |

Exact command/settings and installed library versions are in [DEPLOYMENT.md](DEPLOYMENT.md). The physical board configuration is not verified by compilation; the owner must confirm it before upload.

| Build | Program bytes | Static RAM bytes |
|---|---:|---:|
| Baseline backend, compiled before modifications | 1,084,947 | 56,692 |
| Final read-only integration | **1,146,575** | **69,284** |
| Increment | **61,628** | **12,592** |

Final application headroom is **164,145 bytes**. Arduino reports **258,396 bytes** remaining after globals in its 327,680-byte static accounting region. This is **not** measured available runtime heap: task stacks, WiFi, file objects, sockets and other allocations consume additional memory.

### Concrete static and configured runtime allocations

Target ELF symbol sizes, inspected with the installed Xtensa `nm`:

| Object/allocation | Bytes |
|---|---:|
| Owner `MonitoringSnapshot` | 1,112 |
| Publisher object including its stored snapshot/lock | 1,128 |
| HTTP object including reader snapshot, JSON buffer and stream buffer | 10,336 |
| HTTP task stack (configured runtime allocation) | 6,144 |
| JSON buffer, included above | 8,192 |
| File streaming buffer, included above | 1,024 |

Static increment plus configured HTTP stack is **18,736 bytes**, before mutex/task-control, native HTTP, filesystem and socket allocations. No PSRAM is assumed. The HTTP service limits itself to four sockets and one server task. `/api/v1/device` exposes free/minimum heap, largest free block and the HTTP task's minimum remaining stack; actual values and long-run stability require hardware testing.

## Executed tests

| Check | Result |
|---|---|
| Firmware compile/link for the target above | **Passed** |
| Python mock/fixture tests | **8 passed** |
| Host production-adapter tests | **5 passed** |
| Offline LittleFS image round-trip | **1 passed** |
| Browser mock/UI suite | **141 assertions passed** |
| Browser consuming production C++ JSON | **48 checks passed**, covering **24 generated cases** |
| Automated axe accessibility scans | **0 detected violations** in 10 scans |
| Browser uncaught errors | **0** |
| External resources in mock/UI suite | **0** |
| Development API requests / mutation requests in production-contract browser test | **0 / 0** |

The host C++ executable uses the real publisher and serializer together with unchanged risk/history/temporal/combined/priority/state/alert implementations. It checks:

- complete, bounded JSON and output-buffer overflow rejection;
- Unicode, quotes, backslashes and control-character escaping;
- coherent concurrent copies during 20,000 publications;
- initial, invalid, stale and disabled measurements; timestamp rollover and response-time ages;
- valid zero versus unknown values, and humidity scoring exclusion;
- all state names, pending transitions, seven retained alerts and unquantified daily alerts;
- instantaneous low-light semantics;
- numerical risk/combined-risk regressions, history/trend/persistence checks and entry/recovery hysteresis;
- alert preservation when current data becomes unknown.

An existing `-Wmisleading-indentation` warning in `AlertManager::restore` remains visible in host compilation and is not promoted to an error. The validated backend was not reformatted or changed to suppress it. No full archived hardware-sketch suite was executed.

The production-contract browser test injects **host-generated C++ responses into the browser test harness**. It verifies the real serializer against `api.js` and the approved views, but it does not execute ESP-IDF networking on hardware. Host mutex concurrency is not an ESP32 scheduling/timing measurement.

### Offline LittleFS verification

Using the installed `mklittlefs/4.0.2-db0513a` tool, a temporary staging copy contained all eight web files, ten profiles and both supplied experimental logs:

- **20 files**, **703,019 file-payload bytes**;
- successfully built a **1,441,792-byte** image using 4,096-byte blocks / 256-byte pages;
- extracted it and matched SHA-256 digests for every file;
- rechecked that both original backup logs were unchanged;
- discarded the temporary staging/image after the test.

This verifies the supplied files fit and survive an offline round-trip. It does not prove that the copied backup is the complete current device filesystem, that a physical upload is safe without approval, or that device-side runtime free space equals raw payload subtraction.

## Web asset accounting

The current payload includes the developer-provided project logo:

| File | Bytes |
|---|---:|
| `assets/fern.svg` | 3,921 |
| `assets/icons.svg` | 2,401 |
| `assets/logoTEbuddy.svg` | 13,014 |
| `css/style.css` | 23,481 |
| `index.html` | 9,875 |
| `js/api.js` | 5,052 |
| `js/app.js` | 18,032 |
| `js/expressions.js` | 4,972 |
| **Web total** | **80,748 (78.86 KiB)** |
| **Remaining 128 KiB web budget** | **50,324** |
| Existing botanical profiles | 45,888 |
| **Web + profiles** | **126,636** |

Using maximum existing CSV/event allowances and the 64 KiB logger reserve leaves **102,740 nominal bytes** after current web/profile payloads, before filesystem overhead. No log allowance was reduced and no partition was changed.

## Reproduce the local checks

Python 3.10+ and `g++` with C++11/thread support are required for all host contract tests:

```bash
EMBEDDED_CASES_OUT=/tmp/terrabuddy-embedded-cases.json python3 -B -m unittest discover -s frontend/tests -p 'test_*.py' -v
python3 -B frontend/tools/measure_assets.py
```

The offline image test is skipped unless both `MKLITTLEFS_TOOL` and `EXPERIMENT_BACKUP_DIR` are supplied. To run it explicitly, point them at the installed executable and the directory containing the approved local `monitoring.csv`/`events.txt` backup, then run `test_filesystem_image.py` through unittest discovery. It never uses a serial port.

Start the mock as described in [README.md](README.md), then run the ordinary browser/accessibility suites and:

```bash
PLAYWRIGHT_MODULE=/path/to/playwright/index.mjs \
EMBEDDED_CASES_OUT=/tmp/terrabuddy-embedded-cases.json \
node frontend/tests/production_browser.mjs
```

Set `BASE_URL` for another local port and `SCREENSHOT_DIR` to keep regenerated review images outside tracked screenshots. During this increment the test server used loopback port 8001 and screenshots were generated under `/tmp/opencode/browser-integration`; the approved repository screenshots were not overwritten.

## Remaining limitations and hardware-only acceptance

- No physical firmware/filesystem upload or real HTTP request to an ESP32 has been performed.
- Server startup/failure recovery, slow-client behaviour, physical concurrent logging/asset reads, WiFi reconnection and heap/stack/I2C timing require the [hardware checklist](DEPLOYMENT.md#10-hardware-acceptance-checklist-not-yet-executed).
- OLED `available` reflects existing initialisation, not a new physical-presence or per-frame acknowledgement test. NVS readiness likewise reflects initialisation, not every save result.
- The legacy serial log-dump command blocks the owner loop; web API reads correctly become unavailable when publication ages out.
- A LittleFS mount/profile/sensor startup failure can still stop the existing sketch's startup path. The web service is optional and is started only after the backend is running and WiFi connects.
- Direct IPv4 HTTP only: no mDNS, WiFi provisioning, TLS, public exposure, authentication or write endpoints. Authentication must be reviewed before any future mutation implementation.
- Fixed Boston fern profile; non-persistent display defaults; diagnostic-only physical OLED. No runtime switching, preferences, watering writes, Telegram, calibration or factory reset.
- Read-only checkpoints and CSV format remain compatible; actual restoration and device-record preservation still require controlled deployment verification.
- The completed experiment validates the previous backend scope, not this new network integration or the scientific validity of GPSAM.

**Stop point:** implementation/host verification complete. Await explicit physical deployment approval and hardware acceptance before further functionality.
