# Frontend architecture

**Status:** Volatile profile backend initially accepted on hardware; current catalogue and local-access UI corrections await physical acceptance. Physical OLED rendering belongs to a separate human increment.

**Implementation baseline:** Repository revision `206689e`.

Related specifications: [Requirements](REQUIREMENTS.md), [API contract](API_CONTRACT.md), [UI design](UI_DESIGN.md), [Implementation plan](IMPLEMENTATION_PLAN.md).

## 1. Validated baseline and implemented read-only addition

The integrated sketch owns history, daily integration, state management, alerts, logging and checkpoint writes. Sensor tasks publish a copied `SensorSnapshot`.

The baseline had no HTTP interface. This increment implements `MonitoringPublisher`, `MonitoringJson`, `WebApi` and shared filesystem arbitration. Runtime profile switching, persistent frontend preferences, emotional OLED rendering and Telegram remain unimplemented.

`PlantStatus` alone is not sufficient for the web contract: it does not contain all temporal, daily-light, alert and availability information required by the interface.

| Area | Verified capability or limitation |
|---|---|
| Acquisition | Three FreeRTOS tasks; snapshot mutex; temperature, humidity and light every 30 s; soil every 300 s. |
| Evaluation | The sketch coordinates GPSAM, priorities, state and alerts. Per-cycle assessment results are local variables. |
| OLED | Hardware diagnostics only, sharing the I2C bus with sensors. |
| Profiles | Ten schema-v1 JSON files, all provisional; the loader validates structure, values and threshold ordering. |
| Selection | NVS stores a slug, but `PROFILE_OVERRIDE = "boston_fern"` takes precedence on boot. |
| Checkpoints | One 624-byte version-1 checkpoint bound to the profile file hash, plus a separate profile-selection key. |
| Coverage | `HAPPY` requires a valid assessment of the immediately previous complete UTC day. Working sensors alone do not guarantee adequate coverage. |
| Nighttime | The state manager supports `SLEEPING`, but the sketch supplies `false` for nighttime. |
| Calibration | Compile-time constants; no persistent runtime recalibration. ADC validity does not prove probe presence. |
| Documentation/build | `docs/HARDWARE.md` and `docs/STORAGE.md` are linked but absent in this checkout. No versioned partition table or reproducible board build configuration was found. |

Implementation references:

- [`TErraBuddy.ino`](../../TErraBuddy/TErraBuddy.ino): startup selection, evaluation ownership, coverage and logging.
- [`StorageManager.cpp`](../../TErraBuddy/src/StorageManager.cpp): checkpoint layout, integrity and profile selection.
- [`ProfileStore.cpp`](../../TErraBuddy/src/ProfileStore.cpp): botanical schema validation.
- [`UtcLightTracker.cpp`](../../TErraBuddy/src/UtcLightTracker.cpp): complete-day requirements.
- [`DiagnosticDisplay.cpp`](../../TErraBuddy/src/DiagnosticDisplay.cpp): existing display and I2C synchronisation.

## 2. Target architecture and current read-only slice

```text
Sensor tasks
    │ copied SensorSnapshot
    ▼
Backend owner: existing evaluation pipeline
    ├── History / instantaneous / temporal / combined risks
    ├── UTC daily light
    ├── Priorities → consolidated state
    ├── AlertManager → alert events
    ├── Existing logger and checkpoints
    │
    ├── Published immutable MonitoringSnapshot
    │       ├── HTTP API → browser
    │       └── Display controller → OLED
    │
    └── Bounded notification queue → Telegram worker

Browser commands
    → HTTP same-origin and revision validation
    → bounded command queue
    → backend owner applies changes between evaluation cycles
    → persistence + new published snapshot
```

### Ownership rules

- HTTP handlers must not access mutable GPSAM managers directly.
- A short mutex protects publication and copying of the monitoring snapshot.
- JSON serialisation and network transmission occur after releasing that mutex.
- Runtime configuration changes are serialised by the backend owner.
- Queue capacity and request sizes are bounded; overload returns an explicit error.
- The logger remains owned by the backend loop.
- Filesystem access from additional tasks requires reviewed coordination. No filesystem mutex may be held while waiting for a network client.

### Implemented ownership

The sketch copies the raw and evaluated readings, combined assessment, priorities, daily result, consolidated state and seven alert statuses into a fixed `MonitoringSnapshot` after each complete cycle. `MonitoringPublisher` assigns its sequence and atomically copies the frame under a short ESP32 `portMUX` critical section. Its reader only copies; all JSON and HTTP work occurs after unlocking. No handler calls evaluators or mutable state/alert managers.

`MonitoringJson` projects these values into an 8 KiB fixed buffer without constructing a dynamic JSON document. Non-finite/unknown numbers become null. `WebApi` starts after WiFi connects, retries startup at 30-second intervals after failure, and runs its own priority-1 HTTP task. The existing one-second backend loop and sensor tasks continue independently. Snapshots older than five seconds return `503`, not stale live-looking data.

`FilesystemAccess` serialises the owner's logger calls/resource reads with short web-file operations. Web reads use 1 KiB chunks and release the filesystem mutex before every socket write. Filesystem-lock allocation failure disables the web server while leaving the sole owner's existing logging path usable. Manual serial log dumping retains its existing blocking semantics and can temporarily make HTTP publication unavailable.

The OLED still receives raw readings through the unchanged `DiagnosticDisplay`. There is no display controller or physical emotional renderer in this increment. Command and notification queues in the target diagram are future work.

## 3. Web application

Use HTML5, CSS, ES modules, local SVG plant illustrations and a small shared expression renderer.

Use hash navigation to avoid server-side route rewriting. Separate:

- API client and polling;
- application state;
- view components;
- formatting and accessibility;
- animation rendering;
- static educational content.

Monitoring polling starts at 2 seconds, permits one outstanding request and uses a timeout with bounded backoff. Hidden tabs reduce polling. Recovery performs a fresh read before enabling state-changing actions.

The browser may format values, translate enum labels and calculate display ages. It must not calculate environmental risk, thresholds, persistence or emotional states.

## 4. ESP32 HTTP service

Implemented using the installed Arduino-ESP32 4.0.0 / ESP-IDF 6.1.1 headers and `esp_http_server`: 6,144-byte task stack, four client sockets, two-second receive/send timeouts and an eight-second static-stream deadline checked between chunks. Native networking/filesystem allocations remain bounded by configuration but require hardware heap measurement.

- Serve only explicitly allowed web assets and API routes.
- Stream assets through small buffers.
- Use `no-store` for this first integration so existing asset URLs cannot retain stale releases; versioned caching is deferred.
- Return `Cache-Control: no-store` for monitoring, settings and authentication responses.
- Keep static-file and API work independent of sensor tasks.
- Expose capability flags so unsupported controls are not presented as functional.
- Confirm Arduino-ESP32 version and server configuration before implementation.

A failed frontend service must not prevent autonomous monitoring.

## 5. Proposed directory structure

```text
specs/frontend/
    REQUIREMENTS.md
    ARCHITECTURE.md
    API_CONTRACT.md
    UI_DESIGN.md
    IMPLEMENTATION_PLAN.md

frontend/
    animations/packs.json             # Authoritative animation definitions
    tools/mock_server.py
    tools/export_animations.py
    fixtures/
    tests/                            # New tests, outside the existing archive

TErraBuddy/
    data/
        plants/                       # Existing botanical profiles
        www/
            index.html
            css/
            js/
            assets/plants/
            assets/expressions.json   # Generated web animation data
            # Educational content stays outside the deployed data/www tree until its separate integration.
        user_profiles/                # Optional, later increment
    src/
        WebApi.cpp
        MonitoringPublisher.cpp
        FrontendSettings.cpp
        ProfileController.cpp
        DisplayController.cpp
        TelegramNotifier.cpp          # Optional
        include/
            corresponding headers
            generated/ExpressionData.h
```

Names are proposed module boundaries, not existing interfaces. Frontend development sources, fixtures and tests must not be included in the deployed filesystem image.

Current implemented files additionally include `MonitoringJson.{h,cpp}`, `FilesystemAccess.{h,cpp}`, `WebConfig.h` and an ignored local WiFi-secret header. `FrontendSettings`, `ProfileController`, `DisplayController`, `TelegramNotifier` and the shared animation exporter are not implemented.

## 6. Animation packs

`packs.json` defines:

- schema version and pack identifier;
- 128×128 logical coordinates;
- every `PlantState`;
- keyframes, durations and a reduced-motion frame;
- a small allowlist of monochrome drawing primitives.

A future development-time exporter will produce JavaScript-compatible data and constant C++ tables stored in firmware flash. The ESP32 will not parse the animation source JSON at runtime. The current prototype uses a small browser-side expression-definition module; its geometry is provisional until the shared exporter and physical OLED increment are reviewed. Browser previews are not evidence of physical-display parity.

The same current state and selected pack drive both renderers. Frame-perfect network synchronisation is unnecessary; state and expression consistency are required.

### OLED constraints

The current full framebuffer is 2,048 bytes. At the configured 100 kHz I2C rate, a full transfer requires approximately **184 ms of data/acknowledgement time**, before protocol overhead.

Start with restrained animations and at most one full-frame transfer per second. Partial updates may increase animation smoothness only after controller support and sensor scheduling have been verified. Do not increase bus frequency without hardware approval.

A future single display controller will own mode switching. For now `DiagnosticDisplay` remains the only OLED owner; the API reports `DIAGNOSTIC` and disables selection.

## 7. Persistence

**Future increment only.** The current integration leaves `StorageManager`, its version-1 624-byte checkpoint, namespace and profile hash unchanged. The fixed profile remains active; `generation: 1` is an API context placeholder, not a new persistent generation. Presentation defaults use the profile's common name and Kawaii, with `persisted: false`.

Introduce a separate versioned frontend-settings record containing:

- revision;
- plant name;
- animation pack;
- active profile slug and content hash;
- profile generation;
- last accepted mutation identifier where needed.

Use bounded strings and explicit validation. Prefer two validated settings slots with monotonically increasing revisions and readback verification. Select the newest valid slot on boot.

Checkpoint compatibility must include the profile generation as well as its hash. This requires a reviewed checkpoint version change; the current version-1 checkpoint must not silently be interpreted as the new layout.

Preferences are written only after explicit changes. Monitoring and animation frames never trigger NVS writes.

Telegram credentials belong in a separate private configuration record.

## 8. Safe profile switching

1. Validate the requested identifier and load the candidate into a temporary profile.
2. Verify its content hash and the expected configuration revision.
3. Treat selecting the same unchanged profile as a no-op.
4. Stage a new profile generation and persist the new settings before reporting success.
5. At an evaluation boundary:
   - activate the staged profile;
   - reset `HistoryManager`;
   - reset `UtcLightTracker` and completed-day evidence;
   - reset `StateManager`, including pending transitions;
   - reset `AlertManager`;
   - initialise a checkpoint for the new generation, including an empty hourly ring.
6. Start temporal integration with samples acquired after activation. Do not integrate an interval crossing the switch boundary.
7. Publish the new context and log a profile-change event.
8. Ignore incompatible checkpoints on reboot.

Profile changes retire previous alert context; they must not fabricate `RESOLVED` events. Unsent notifications from an older generation are discarded or explicitly identified as historical.

A failed settings commit leaves the old context active. A crash after commit must recover the new profile with empty evidence if no compatible checkpoint exists.

Experimental log files remain intact.

## 9. Educational and custom-profile data

Educational content is keyed by profile slug and kept outside the GPSAM schema:

```json
{
  "schema_version": 1,
  "slug": "boston_fern",
  "description": null,
  "placement": null,
  "watering": null,
  "pet_toxicity": {
    "cats": "UNKNOWN",
    "dogs": "UNKNOWN"
  },
  "similar_species": [],
  "sources": [],
  "reviewed_at": null
}
```

Published claims require source references and human review.

Custom profiles use the existing botanical schema plus separate origin metadata. They are marked `user_defined` and `provisional`. Edited thresholds must not retain an unsupported documented-confidence claim.

## 10. Resource budget

The documented partition size is approximately 1.375 MiB. This has not been verified against the device.

| Allocation | Budget |
|---|---:|
| Documented LittleFS partition | 1,408 KiB |
| Monitoring CSV limit | 1,024 KiB |
| Event log limit | 96 KiB |
| Existing logger free-space reserve | 64 KiB |
| Ten current profile files | 44.8125 KiB |
| Proposed complete web payload | ≤128 KiB |
| Remaining for filesystem overhead and optional additions | Approximately 51.19 KiB |

The ten profile files total **45,888 bytes**. The remaining margin is not a measured free-space value. Custom profiles, temporary writes and filesystem allocation overhead consume it.

The filesystem budget gate must use actual packaged sizes and, later, actual filesystem usage. Run `python3 frontend/tools/measure_assets.py` after asset changes; it reports individual uncompressed file sizes, totals, botanical-profile bytes and the remaining budget, and fails above 128 KiB. Screenshots, tests and fixtures stay outside `data/www`. Do not reduce logging limits or change partitions without approval.

### RAM and firmware flash

Known baseline allocations include three 4 KiB sensor-task stacks, the 2 KiB OLED framebuffer and the 624-byte checkpoint, plus histories, driver allocations and WiFi.

Provisional additional core budget:

- snapshot copies: 4–8 KiB;
- HTTP stack, serialisation and streaming buffers: 12–20 KiB;
- queues, settings and bookkeeping: 4–8 KiB;
- network-dependent overhead: measured separately.

Target an incremental core allocation below approximately 48 KiB, subject to measurement. Profile JSON parsing and TLS introduce additional transient peaks; TLS may require tens of KiB.

The compiled target remains ESP32 Dev Module, 4 MB, default partition, DIO 40 MHz, CPU 240 MHz, PSRAM disabled. The current frontend correction compiles at **1,194,539 application bytes** and **87,892 static RAM bytes**, with **116,181 bytes** left in the application slot. Previously accepted on-device measurements (before this correction) were free heap 163,760 B, minimum heap 147,728 B, largest block 110,580 B and HTTP stack margin 2,232 B; remeasure these after approved deployment. The existing HTTP stack remains configured at 6,144 bytes. The deployed `/www` payload is **119,691 bytes** including the reused plant art; deferred care JSON is preserved under `frontend/care/`, outside LittleFS.

## 11. Security

- Local network membership is not authentication.
- The developer explicitly permits unauthenticated configuration on this isolated private-network prototype. No owner code, bearer token or `/session` endpoint remains.
- Protect mutations with exact same-origin checks, bounded request bodies, known methods and optimistic boot/generation/revision matching. The backend owner applies queued commands between evaluations.
- Do not enable wildcard CORS. Validate `Host` to reduce DNS-rebinding exposure.
- Restrict paths, methods, body sizes, nesting and string lengths.
- Render user text through text APIs, never HTML interpolation.
- Do not expose filesystem roots, logs, WiFi passwords, bot tokens or raw configuration blobs.
- Use a restrictive same-origin Content Security Policy.

**Approved prototype scope:** use a trusted, isolated local network, without public exposure, port forwarding or cloud dependencies. Local network participants can configure the device; `Origin`/`Host` and revision checks do not authenticate them. The loopback mock follows the same contract.

Plain HTTP does not protect against traffic capture or an active attacker on the network. Network isolation is not an encryption guarantee.

Telegram token entry through the web requires a protected transport. If local HTTPS cannot be delivered and validated, provision the token through serial and defer web token entry.

Telegram HTTPS must validate the server hostname and CA chain using maintained trust anchors. Reject operation without a valid clock or valid certificate. Never use `setInsecure()`.

## 12. Experimental record/profile identification

**Current fixed-profile implementation:** retain the existing CSV/header and add a `PROFILE_CONTEXT slug=... hash=... generation=1 fixed=1` boot event through the existing logger. Existing boot/time references associate every sample with that fixed context. No log records are rewritten. The following v2 plan remains conditional on future runtime profile switching.

Before enabling runtime profile changes, introduce a **new versioned log stream**, `/logs/monitoring_v2.csv`, with `schema_version`, `profile_slug`, `profile_hash` and `profile_generation` in every record, alongside boot/time references and the existing measurement fields. Never append a different schema to the existing `monitoring.csv` or rewrite old records.

At boot and each context change, record a `PROFILE_CONTEXT` event with the same identifiers. `profile_hash` identifies exact profile-file contents (existing FNV-1a, not a security checksum); `profile_generation` distinguishes monitoring sessions including A → B → A. Complete the context event before writing samples for that context. If context logging fails, expose the logger failure; each v2 row still carries its own identification.

Old records keep their original interpretation and remain associated through existing boot/profile events; do not infer missing metadata retrospectively. V1 and V2 CSV files share the existing **1,024 KiB combined CSV allowance**, not separate allowances. A full legacy stream may prevent new logging until the owner explicitly archives/removes it. Update extraction and analysis tooling in a separately reviewed increment. Read-only integration may retain the legacy log format because profile mutation remains disabled and the existing boot PROFILE event identifies the fixed profile.

## 13. Controlled deployment with existing tools

The developer completed the experiment and exported its records. Firmware compilation is authorised; physical deployment is not. A dedicated asset updater is explicitly out of scope, superseding the earlier proposed file-level updater prerequisite.

Use the Arduino IDE and installed LittleFS extension only after explicit approval and a final backup/inventory. A filesystem upload replaces the entire partition: build from a separate staging sketch containing unchanged `/plants`, current `/www`, byte-identical exported `/logs/monitoring.csv` and `/logs/events.txt`, and any other existing filesystem files that the owner intends to preserve. Keep the raw archive independent of that staging directory. Never upload the repository's web/profile-only `data/` as though it preserved device logs.

The extension provides **Build LittleFS image in sketch directory** for offline preparation. Validate capacity and extracted file hashes before using its separately destructive **Upload LittleFS to Pico/ESP8266/ESP32** command. The source now mounts with the existing no-format policy and keeps checkpoint compatibility. Full step-by-step instructions, interruption/rollback limitations and hardware acceptance are in [DEPLOYMENT.md](../../frontend/DEPLOYMENT.md).
