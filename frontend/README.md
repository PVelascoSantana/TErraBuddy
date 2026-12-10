# TErraBuddy frontend — local development and read-only ESP32 integration

Spanish desktop-first UI with the approved visual design, local SVG artwork and the project logo. The browser presents API assessments; it does not calculate GPSAM. A read-only ESP32 implementation is now compiled and host-tested. Physical deployment still requires explicit approval; see [DEPLOYMENT.md](DEPLOYMENT.md) and [EMBEDDED_VALIDATION.md](EMBEDDED_VALIDATION.md).

## Run locally

From the repository root, using Python 3.10 or later:

```bash
python3 -B frontend/tools/mock_server.py
```

Open **http://127.0.0.1:8000**. No pip installation, npm install or build step is needed to run the application. Stop the server with `Ctrl+C`.

If the port is occupied:

```bash
python3 -B frontend/tools/mock_server.py --port 8001
```

The server binds only to `127.0.0.1`. Open the UI through this server, not `file://` or a generic static server: the monitoring page requires the mock API.

## Explore the prototype

- **Mi planta:** illustrated Boston fern and expressive pot, four measurements, backend-derived severity labels, daily light, connection/freshness and active alerts.
- **Datos simulados:** select one of 17 request-local fixture scenarios. Selection changes simulated responses only.
- **Personalizar:** an explicitly isolated preview of all nine states in Classic and Kawaii. It never saves preferences or changes the monitored state.
- **Especies:** an explicit next-increment placeholder, not a working catalogue.
- **Ajustes:** read-only environment/capability information, not device configuration.
- **He regado mi planta:** explains that recording is not available yet. It does not create an event or suppress alerts.

Useful direct links:

```text
http://127.0.0.1:8000/?scenario=thirsty
http://127.0.0.1:8000/?scenario=unknown
http://127.0.0.1:8000/?scenario=stale
http://127.0.0.1:8000/?scenario=disconnected
http://127.0.0.1:8000/#personalise
```

The default `happy` scenario contains explicit simulated completed-day evidence. A real device without that evidence may legitimately remain `UNKNOWN`. The `sleeping` fixture is simulated only; automatic nighttime detection is not implemented.

## Production behaviour

After an approved deployment, open the IPv4 URL printed as `WEB_READY` by the ESP32. The same assets call the device's same-origin `/api/v1` routes. Production identifies itself with `mode/source: DEVICE`, shows **Conectado**, hides the mock scenario picker and reports **ESP32 · datos reales** in Settings. Query-string mock scenarios have no effect on the ESP32.

The physical OLED remains in its existing diagnostic mode, reported by the API. Browser animation previews remain independent. The fixed profile is Boston fern; its common name and Kawaii are non-persistent presentation defaults. No runtime species selection, persistent preferences, watering writes, Telegram or emotional OLED rendering is implemented.

## Files and responsibilities

| Location | Role |
|---|---|
| `TErraBuddy/data/www/index.html` | Semantic page shell, navigation, dialogs and secondary views |
| `TErraBuddy/data/www/css/style.css` | Visual system, desktop/mobile layouts, severity treatments, reduced motion |
| `TErraBuddy/data/www/js/api.js` | Contract validation, timeouts, serial polling and bounded backoff |
| `TErraBuddy/data/www/js/app.js` | Reusable measurement cards, view rendering, connection states and fixture controls |
| `TErraBuddy/data/www/js/expressions.js` | Provisional 128×128 web expressions and Spanish state copy |
| `TErraBuddy/data/www/assets/fern.svg` | Original local fern/pot illustration |
| `TErraBuddy/data/www/assets/icons.svg` | Local reusable outline icon symbols |
| `TErraBuddy/data/www/assets/logoTEbuddy.svg` | Developer-provided project logo |
| `TErraBuddy/src/MonitoringPublisher.cpp` | Coherent, fixed-size snapshot publication |
| `TErraBuddy/src/MonitoringJson.cpp` | Bounded JSON projection of existing backend results |
| `TErraBuddy/src/WebApi.cpp` | Read-only ESP-IDF HTTP service and static allowlist |
| `TErraBuddy/src/FilesystemAccess.cpp` | Short filesystem-operation arbitration with logging |
| `frontend/fixtures/monitoring.json` | Production-shaped base monitoring snapshot |
| `frontend/fixtures/scenarios.json` | Explicit scenario patches; no risk evaluator |
| `frontend/tools/mock_server.py` | Read-only loopback HTTP server; never accesses hardware |
| `frontend/tools/measure_assets.py` | Actual asset-size reporting and 128 KiB budget gate |
| `frontend/tests/` | New local tests, separate from the archived firmware tests |
| `frontend/screenshots/` | Review images; never part of the deployed web payload |
| `specs/frontend/` | Updated approved scope, architecture, API, UI and schedule |

The browser expression geometry is provisional. The shared animation exporter and C++ renderer remain future work; web previews do not establish physical OLED parity.

## Mock contract

Implemented read-only endpoints:

- `GET /api/v1/device`
- `GET /api/v1/monitoring`
- `GET /api/v1/display`
- `GET /dev/scenarios` (development only)

The development-only `X-Mock-Scenario` header selects a fixture per monitoring request. It does not mutate server state. Every monitoring snapshot independently identifies its source as `MOCK`, so data remains labelled even if environment discovery fails.

All POST/PUT/PATCH/DELETE requests return `405`. Device preferences, profile switching, watering writes, authentication flows, Telegram and embedded operations are not simulated as successful features.

The mock advances timestamps and sample ages within the existing acquisition periods, but the environmental measurements and assessments remain authored fixture values. Each server process gets a new mock boot identifier, allowing clients to accept reset sequence numbers after a restart. Changing a JSON fixture requires restarting the server. HTML/CSS/JS changes require only a browser refresh.

The disconnected scenario returns `503`. Browser tests additionally abort actual network requests to verify transport failure and recovery. No fallback fabricates healthy readings.

## Tests and resource checks

Mock-server tests and asset accounting require Python only:

```bash
python3 -B -m unittest discover -s frontend/tests -p 'test_mock_server.py' -v
python3 -B frontend/tools/measure_assets.py
```

Optional browser checks use development-only Playwright and axe. These tools are not runtime dependencies and must not go into LittleFS. One installation approach outside the repository is:

```bash
npm install --prefix /tmp/terrabuddy-browser-tools playwright @axe-core/playwright
npx --prefix /tmp/terrabuddy-browser-tools playwright install chromium
```

With the mock server running, execute from the repository root:

```bash
PLAYWRIGHT_MODULE=/tmp/terrabuddy-browser-tools/node_modules/playwright/index.mjs node frontend/tests/browser.mjs
PLAYWRIGHT_MODULE=/tmp/terrabuddy-browser-tools/node_modules/playwright/index.mjs AXE_MODULE=/tmp/terrabuddy-browser-tools/node_modules/@axe-core/playwright/dist/index.mjs node frontend/tests/accessibility.mjs
```

Set `BASE_URL=http://127.0.0.1:8001` for another server port. The browser check regenerates review screenshots under `frontend/screenshots/`, or under `SCREENSHOT_DIR` when provided. The accessibility check is an automated scan, not a substitute for human accessibility testing.

The full host suite additionally requires `g++` with C++11/thread support. `test_embedded.py` compiles the actual publisher/serializer plus existing evaluation modules; `production_browser.mjs` verifies the generated C++ responses against the frontend. The optional `test_filesystem_image.py` builds/extracts a temporary image with backup-log copies when explicitly configured. See [EMBEDDED_VALIDATION.md](EMBEDDED_VALIDATION.md) for commands, actual results, sizes and limitations. [VALIDATION.md](VALIDATION.md) preserves the earlier visual-increment report.

## Deployment boundary

The files live under `data/www` for LittleFS hosting. The experiment is complete and its records exported, but a generic filesystem upload still overwrites the entire partition. **Do not upload the repository's web/profile-only `data/` as if it preserved device logs.** Use the approved, complete staging procedure in [DEPLOYMENT.md](DEPLOYMENT.md).

The diagnostic-mode contract and fixed-profile record identity are specified in [API_CONTRACT.md](../specs/frontend/API_CONTRACT.md) and [ARCHITECTURE.md](../specs/frontend/ARCHITECTURE.md). No dedicated asset updater is implemented. Stop for physical read-only acceptance before further functionality.
