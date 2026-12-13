# Web interface and integration testing

[Frontend README](README.md) · [Deployment](../docs/DEPLOYMENT.md) · [GPSAM and hardware validation](../docs/VALIDATION.md)

The TErraBuddy web interface was evaluated using simulated scenarios, browser automation, host-based firmware tests and physical ESP32 integration. The browser presents backend assessments without recalculating GPSAM. All tests were generated entirely by AI and subsequently reviewed.

## Automated verification

| Area | Verified behaviour |
|---|---|
| Mock server | Fixture isolation, simulated failures, API responses and restricted file access |
| Browser | Plant states, sensor availability, alerts, disconnection and recovery, responsive layouts |
| Accessibility | Automated contrast and accessibility checks, keyboard dialogs and reduced motion |
| Embedded API | Bounded JSON, coherent snapshots, valid zero versus unknown values and browser compatibility |
| Device management | Catalogue, context changes, preferences and request validation |
| WiFi provisioning | Form validation and simulated network lifecycle |
| LittleFS | Offline image creation, extraction and file integrity (previous development increment; skipped in the latest run) |

Results recorded on 13 December 2026:

| Test suite | Result |
|---|---|
| Backend host tests | 8 passed, 1 skipped |
| Frontend host tests | 8 passed |
| WiFi host tests | 2 passed |
| Browser | 127 assertions passed |
| Catalogue and personalisation | 141 checks passed |
| C++ responses in browser | 49 checks passed across 24 generated cases |
| Accessibility | 10 scans, no detected violations |

No uncaught browser errors or external resource requests were reported by the main browser suite. The production-contract browser test reported no errors, development requests or mutations. Automated scans do not establish full accessibility conformance.

## Embedded integration and resources

The production interface has been deployed and exercised on ESP32 hardware. It serves local assets from LittleFS and consumes the device's HTTP API without external web dependencies.

| Resource | Latest measured value |
|---|---:|
| Web assets | 185,383 bytes (181.04 KiB) |
| Web budget | 196,608 bytes (192 KiB) |
| Remaining web budget | 11,225 bytes |
| Compiled firmware | 1,212,659 / 1,310,720 bytes (92.52%) |
| Static RAM | 87,964 / 327,680 bytes (26.85%) |
| Free heap | 163,540 bytes |
| Minimum recorded free heap | 160,800 bytes |
| Largest free heap block | 110,580 bytes |
| HTTP minimum remaining stack | 4,180 / 6,144 bytes |
| LittleFS occupancy | 335,872 / 1,441,792 bytes |

Asset sizes exclude filesystem overhead. Maximum logging allowances exceed the nominal filesystem capacity by 1,895 bytes after accounting for assets, profiles and the logger reserve; logging is optional and disabled by default, and writes are subject to free-space guards.

Runtime measurements were obtained from `/api/v1/device` approximately 12 seconds after boot, with logging disabled. The installed firmware occupied 1,212,816 bytes, 157 bytes more than the latest compiled build. These measurements are not a prolonged load test.

After OLED animation integration, the compiled firmware occupied 1,230,155 bytes (93.85%) and static RAM usage reached 88,444 bytes (26.99%). The runtime counters above refer to the earlier build.

## Reproduction

From the repository root:

```bash
cd frontend
npm ci
npm run build
npm test
npm run mock
```

With the mock server running, execute from `frontend/` in another terminal:

```bash
npm run test:browser
npm run test:production-browser
```

The latest host run passed 18 tests with no failures and one skipped optional filesystem-image test, which requires `MKLITTLEFS_TOOL` and `EXPERIMENT_BACKUP_DIR`. The production-browser suite also reruns five embedded API host tests already counted above.

The host suites passed again after updating the expected OLED mode to `COMPANION`. Browser suites have not been rerun as part of this increment.

See the [test directory](../test/) for browser and optional filesystem-image checks. Physical installation and network checks are described in the [deployment guide](../docs/DEPLOYMENT.md).