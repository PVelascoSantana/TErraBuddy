# Software architecture

## Scope
Local plant monitoring, OLED character, web dashboard, species selection and optional Telegram notifications. ESP32 is the production backend; no external application server is required. The mock runs only on a development computer.

## Data flow
```mermaid
flowchart TD
  S[Sensors] --> M[SensorManager]
  M --> E[PlantEngine]
  R[SpeciesRepository] --> E
  C[ConfigManager] --> E
  E --> A[AnimationManager / OLED]
  E --> W[HTTP API]
  E --> T[TelegramBot]
  W --> F[Browser frontend]
  F -->|Configuration requests| W
  W --> C
```

## Modules
| Module | Responsibility |
|---|---|
| SensorManager | Sample, validate, calibrate and filter sensor readings |
| PlantEngine | Evaluate readings against effective thresholds; produce state and all alerts |
| AnimationManager | Render OLED animation for current primary state |
| SpeciesRepository | Load local species profiles and metadata |
| ConfigManager | Validate and persist user settings; provide defaults |
| WiFiManager | AP setup, STA connection and recovery |
| WebServer | Serve static files and REST endpoints |
| TelegramBot | Authorized commands and rate-limited notifications |

## Runtime model
Use cooperative scheduling with `millis()` initially; no requirement for multiple FreeRTOS tasks. Each subsystem has a bounded update operation. Network requests must not block sensing or animation indefinitely. Cache the latest sensor snapshot and evaluated state; API requests read that snapshot rather than triggering acquisition. Suggested initial intervals: sensors 2–5 s, browser polling 5 s; OLED frame rate independent. Measure and adjust on hardware.

Primary states: `happy`, `thirsty`, `hot`, `cold`, `sleeping`, `unknown`. Alerts are independent and may coexist. Proposed initial priority: unknown if no usable evaluation is possible, then cold/hot, thirst, sleeping, happy; low-light and other alerts remain visible independently. Darkness alone does not establish night: sleeping is an illustrative state based on sustained darkness or a configured schedule, not a biological diagnosis. Use hysteresis/debounce to avoid oscillation. Exact thresholds and priorities must be tested and documented.

## Hardware baseline
ESP32 Wrover Module; SH1107 128x128 OLED via U8g2; SHT3x; YL-69 soil probe used in initial tests; BH1750 planned, detection unresolved. Verify actual pins, board and flash partition before deployment. Soil percentage is a calibrated relative index, not volumetric water content. Species requirements must be sourced and translated to sensor-specific thresholds; do not equate lux with plant-specific daily light exposure.

## Persistence and network
LittleFS holds read-only web assets and species catalog; use Preferences/NVS for small mutable settings. Validate configuration before applying it. AP for initial setup, STA for ordinary LAN access and Internet, recovery AP on failure. Protect setup AP with a password; restrict configuration access to authorized users before deployment beyond a trusted lab. Do not expose HTTP to the Internet. Telegram requires STA Internet access, TLS certificate validation, time synchronization and authorized chat IDs. Local functions must survive network loss. Secrets never appear in status/config responses or logs.

## Proposed tree
```text
AGENTS.md
README.md
docs/{ARCHITECTURE,API,DESIGN,ROADMAP}.md
firmware/{platformio.ini,include/,src/,test/,data/}
frontend/{index.html,css/,js/,assets/}
shared/{species.json,schemas/}
mock-server/{app.py,requirements.txt,tests/}
scripts/build_web.py
```
`frontend/` and `shared/species.json` are canonical sources. Build script copies deployable assets to `firmware/data/`; avoid manually editing generated copies. Verify LittleFS partition size and asset budget before upload. Keep build and filesystem upload separate from normal development.
