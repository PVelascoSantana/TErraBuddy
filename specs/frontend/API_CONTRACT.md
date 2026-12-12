# Frontend HTTP API contract

## Status

**Status:** Monitoring and volatile catalogue/profile/personalisation endpoints implemented and initially accepted on hardware; current browser integration pending physical UI acceptance. Watering remains local to the browser.

Base path: `/api/v1`.

Related specifications: [Requirements](REQUIREMENTS.md), [Architecture](ARCHITECTURE.md), [UI design](UI_DESIGN.md), [Implementation plan](IMPLEMENTATION_PLAN.md).

## Common conventions

- JSON uses UTF-8, string enums and explicit units.
- Unknown numerical values use `null`, never `NaN`, `Infinity`, zero or `-1`.
- UTC values use epoch seconds and may be `null`.
- Boot-relative timestamps include `boot_id`; they are not wall-clock dates.
- Snapshot sequence numbers are scoped to a boot.
- Every monitoring response is internally consistent and identifies its profile generation and configuration revision.
- Readings are not necessarily acquired simultaneously.
- Backend assessment fields are authoritative.

## Endpoint inventory

| Method and path | Purpose | Stage |
|---|---|---|
| `GET /monitoring` | Measurements, risks, daily light, state and active alerts | Core |
| `GET /device` | Firmware, capabilities, network and resource status | Core |
| `GET /display` | OLED availability and current runtime display mode | Core integration |
| `PUT /display` | Select companion or diagnostic mode | Future |
| `GET /profiles` | Bounded botanical catalogue summary | Core |
| `GET /profiles/{slug}` | Existing schema-v1 profile and separate metadata | Core |
| `PUT /active-profile` | Request a validated profile switch | Core |
| `GET /preferences` | Read session-only name and animation pack | Core |
| `PATCH /preferences` | Update name and/or animation pack | Core |
| `GET /operations/{id}` | Read queued-operation status | Core |
| `POST /custom-profiles` | Create a provisional RAM profile from a base or manually | Core |
| `POST /device/restart` | Confirmed restart | Secondary |
| `GET /telegram` | Redacted configuration and delivery status | Secondary |
| `PUT /telegram` | Update allowed configuration; token write requires protected transport | Secondary |
| `POST /telegram/test` | Queue a test notification | Secondary |

Calibration and factory-reset endpoints are reserved for later approved contracts. Capability flags report them as unsupported until then.

### Implemented ESP32 routes

- Monitoring/device/display GET plus `GET /profiles`, `/profiles/{slug}`, `/preferences`, `/operations/{id}`; `PUT /active-profile`, `POST /custom-profiles` and `PATCH /preferences` are implemented. The backend owner applies queued commands between evaluation cycles; success is reported only after application.
- Mutations require the exact local Origin and Host, bounded input and expected boot/generation/revision; there is no pairing code or bearer session. Selection and custom profiles are RAM-only. The ten built-in JSON files are unchanged; `/profiles/custom` is available only while custom is active.
- Other routes, including `/dev/scenarios`, watering endpoints and filesystem/log browsing: `404`. Unsupported methods: `405`.
- Static URI entries are explicitly allowlisted in `WebApi.cpp`, including `/assets/custom.svg`; no arbitrary file access.
- Production accepts the current IPv4 address as `Host`, with an optional `:80`, and serves HTTP on port 80. Access by custom hostname/mDNS is not implemented.
- All responses use `Cache-Control: no-store`; there is no CORS allowance.
- No WiFi SSID/password or other credentials appear in responses.

## Monitoring contract

Top-level fields:

| Field | Contents |
|---|---|
| `api_version` | `1` |
| `source` | `MOCK` or `DEVICE`; every snapshot independently identifies simulated data, even if device discovery fails |
| `boot_id`, `sequence`, `uptime_ms` | Snapshot identity and device time |
| `clock` | UTC availability and current epoch |
| `profile` | Slug, hash, generation and configuration revision |
| `preferences` | Current plant name and animation pack |
| `measurements` | Temperature, air humidity, soil moisture and light |
| `assessments` | Temperature, soil moisture and instantaneous-light risks |
| `daily_light` | Partial accumulation and previous-day assessment |
| `plant` | Current state, pending state, coverage and explanation codes |
| `alerts` | Up to seven active environmental alerts |
| `display` | OLED availability and companion/diagnostic mode |
| `snapshot_age_ms` | Age of the published evaluation at response preparation |
| `interactions` | Three backend interaction results: type, active, bonus and confidence |
| `priorities` | Up to four backend-ranked conditions: parameter, source, deviation, nullable score/remaining seconds and worsening flag |
| `device_status` | Filesystem, NVS initialisation and logger health from the same publication |

One snapshot contains one evaluation cycle. `uptime_ms` is its assessment timestamp, and `sequence` is assigned by the publisher. Measurement acquisition timestamps remain independent. Sample ages/status may advance at response preparation without re-evaluating risk, state or alerts; all assessments remain explicitly as of the published cycle. A publication older than 5,000 ms is rejected with `503 SNAPSHOT_STALE` rather than returned as live.

The fixed profile reports `generation: 1`, `config_revision: 0` and its existing FNV-1a file hash as eight hexadecimal characters. These are not new persistent preferences/checkpoints. `preferences.plant_name` defaults to the profile common name, `animation_pack` to `kawaii`, and `persisted` to `false`.

### Measurement object

```json
{
  "value": 23.4,
  "unit": "C",
  "status": "OK",
  "sample_age_ms": 1200,
  "max_age_ms": 45000
}
```

`status`: `OK`, `WAIT`, `ERROR`, `STALE`, `DISABLED`.

For any non-`OK` status, `value` is `null`. Ages remain available when a sample timestamp exists.

The adapter determines status from raw acquisition state and freshness. A soil reading marked `OK` must not be described as proof that the physical probe is connected.

Production also returns nullable `sample_timestamp_ms`. Freshness limits are 45,000 ms for temperature/humidity/light and 450,000 ms for soil. `air_humidity.risk_reason` is `NOT_SCORED`. A valid zero-soil reading is returned as `0` with its actual GPSAM assessment; it is not automatically classified as a sensor-disconnection error.

### Risk object

```json
{
  "score": null,
  "level": "UNKNOWN",
  "adjusted_score": null,
  "adjusted_level": "UNKNOWN",
  "deviation": "BELOW",
  "confidence": "UNKNOWN",
  "reason": "DAILY_ASSESSMENT_REQUIRED",
  "exposure_s": null,
  "tolerance_s": null,
  "persistence_ratio": null,
  "attention_due": false,
  "trend_per_hour": null
}
```

This example represents unquantified instantaneous low light, not a sensor failure.

- Numerical scores require the corresponding backend validity flag.
- Levels use existing `RiskLevel` names.
- Temporal fields require their corresponding known/valid evidence.
- Air humidity has no risk object and is explicitly `NOT_SCORED`.
- UI severity colours use `adjusted_level`; detailed views may show original and adjusted assessments.
- `UNKNOWN` severity can coexist with a known deviation or a temporally activated alert.

Production additionally returns `interaction_bonus` and `tolerance_confidence`. Exposure may be known even when its tolerance is unknown; persistence/tolerance stay null when unavailable. No instantaneous low-light exposure/tolerance is fabricated.

### Daily-light object

```json
{
  "clock_available": true,
  "current": {
    "utc_day": 20796,
    "lux_hours": 2400.0,
    "covered_s": 7200,
    "partial": true
  },
  "previous": {
    "available": false,
    "reason": "NO_VALID_PREVIOUS_DAY",
    "utc_day": null,
    "lux_hours": null,
    "deviation": "UNKNOWN",
    "below_days": null,
    "above_days": null,
    "tolerance_s": null,
    "persistence_ratio": null,
    "attention_due": false
  }
}
```

Values are illustrative, not botanical thresholds.

Current accumulation is informational. Only the backend's valid previous-day result supports the daily assessment.

Reason codes must describe evidence actually available to the adapter. Where the existing checkpoint cannot distinguish the cause of an invalid day, use a general unavailable reason rather than inventing a diagnosis.

In production, `current` is also null when a valid UTC clock exists but the daily tracker has no open day. `previous` derives directly from the valid previous-day result passed to GPSAM, and includes the backend's exposure/tolerance/persistence fields. An incomplete day is never labelled a confirmed deficiency.

### Plant-state object

```json
{
  "state": "UNKNOWN",
  "pending_state": null,
  "transition_pending": false,
  "since_uptime_ms": 0,
  "coverage_adequate": false,
  "coverage_reasons": ["DAILY_HISTORY_UNAVAILABLE"],
  "night_detection_supported": false
}
```

The current state is copied from `StateAssessment`. A communication failure does not create a new backend `UNKNOWN` state: the browser labels its last snapshot as disconnected/stale.

Implemented coverage reasons: `INITIAL_ACQUISITION`, `MEASUREMENT_UNAVAILABLE`, `MEASUREMENT_STALE`, `THRESHOLD_UNKNOWN`, `CLOCK_UNAVAILABLE`, `DAILY_HISTORY_UNAVAILABLE`. Multiple reasons may coexist. Coverage excludes air humidity, matching the existing sketch; the adapter explains the result without changing it.

### Active-alert object

```json
{
  "condition": "DRY_SOIL",
  "source": "INSTANTANEOUS",
  "active": true,
  "recovering": false,
  "data_known": true,
  "score": 85,
  "since_uptime_ms": 120000
}
```

Condition identifiers follow `AlertCondition`. Unknown scores use `null`. Restored alerts must not imply that their original UTC activation time is known.

## Mutations and operation status

Embedded state-changing requests are same-origin validated, revision-checked and queued; no owner code is required on the isolated private network. A `202 Accepted` response means queued, not applied. A successful operation result follows actual backend application. The local mock reproduces these profile/personalisation routes without real GPSAM evaluation.

```json
{
  "operation_id": "boot-scoped-id",
  "status": "QUEUED"
}
```

Operation statuses: `QUEUED`, `RUNNING`, `SUCCEEDED`, `FAILED`.

Successful configuration operations return the applied revision and profile generation. Failed operations return the standard error object. Operation history is bounded; after reboot or expiry, clients reconcile through authoritative GET endpoints.

Use request identifiers for retry-sensitive device operations. Do not automatically retry a mutation after an ambiguous response without reconciling its operation ID.

### OLED diagnostic-mode selection

`GET /display` returns the same object as `monitoring.display`:

```json
{
  "available": true,
  "mode": "COMPANION",
  "revision": 0,
  "selection_supported": true,
  "persisted": false
}
```

`mode` is `COMPANION` or `DIAGNOSTIC`. `revision` is scoped to the current `boot_id`. `PUT /display` accepts only:

```json
{
  "request_id": "client-generated-id",
  "expected_boot_id": "current-boot-id",
  "expected_revision": 0,
  "mode": "DIAGNOSTIC"
}
```

Future mode selection would require origin protection, validation and a separate display-owner implementation. It is not part of this increment. The UI does not expose diagnostic-mode text; the physical display implementation and WiFi provisioning screens remain unchanged.

The current mock reports `available: false`, `selection_supported: false`. The embedded GET reports `mode: "DIAGNOSTIC"`, `revision: 0`, `selection_supported: false`, `persisted: false`, with availability taken from existing diagnostic initialisation. Neither implementation supports this PUT route. Runtime selection and the future `COMPANION` boot default above are deferred.

### Implemented device information

`GET /device` returns `mode: "DEVICE"`, firmware identifier, `boot_id`, published `uptime_ms`, board build identifier, Arduino-ESP32 and ESP-IDF versions. `connection` contains connected/IP/RSSI status. `resources` contains free/minimum heap, largest free block, flash size, application bytes/capacity and LittleFS total/used bytes. Filesystem usage is sampled by the backend every 30 seconds; heap metrics are refreshed by the HTTP task for this route.

`http` reports the configured 6,144-byte stack, four-socket limit and the task's minimum remaining stack in ESP-IDF bytes. `status` reports filesystem/NVS initialisation, logger readiness/enabled/blocked state and nullable last write success. Initialised NVS does not guarantee every checkpoint write succeeded. The `display` object matches the diagnostic GET semantics above.

The current embedded backend also supports `catalogue`, `custom_profiles`, `preferences_write` and `profile_switch`; `owner_auth` is false. `watering`, display selection, Telegram, calibration and factory reset remain false. Reported heap/stack metrics require verification on the physical board.

### Local mock extension

Production-shaped monitoring uses the four keys `temperature`, `air_humidity`, `soil_moisture`, `light`; assessments use the same names except air humidity. Profile metadata includes `slug`, `name`, `scientific_name`, `hash`, `generation`, `config_revision` and `provisional`. `clock` has `available` and nullable `utc_s`. `daily_light.current` is `null` without a valid clock.

`GET /device` includes `mode: "MOCK"` and capability flags. `GET /dev/scenarios` lists local fixture identifiers and Spanish labels. A development-only `X-Mock-Scenario` header selects a fixture for `GET /api/v1/monitoring`; it does not modify server or device configuration. These `/dev/` routes and headers are not production features. Unknown fixture identifiers return `404`.

The `disconnected` fixture returns `503` to exercise failed polling; browser tests additionally simulate a genuine dropped connection. It is not a fabricated monitoring snapshot. The `sleeping` fixture is explicitly preview-only; automatic nighttime detection stays unsupported.

Mock responses contain explicit pre-authored assessments, never JavaScript risk calculations. Response timing and sample ages may be advanced within fixture sampling periods solely to simulate acquisition freshness.

### Preferences

```json
{
  "request_id": "client-generated-id",
  "expected_boot_id": "current-boot-id",
  "expected_generation": 1,
  "expected_revision": 7,
  "plant_name": "Pepita",
  "animation_pack": "kawaii"
}
```

- `plant_name`: trimmed non-empty UTF-8, at most 47 bytes; no control characters.
- `animation_pack`: `classic` or `kawaii`.
- Omitted fields remain unchanged.
- Unknown fields are rejected.
- The operation reports success only after its RAM-only update has been applied; it does not persist across reboot.

### Profile selection

```json
{
  "request_id": "client-generated-id",
  "expected_boot_id": "current-boot-id",
  "expected_generation": 1,
  "expected_revision": 8,
  "slug": "pothos",
  "new_context": false,
  "confirm_new_monitoring_context": true
}
```

The confirmation corresponds to the UI explanation that profile-specific history will restart. A stale revision returns `409 Conflict`.

### Watering

No watering HTTP endpoint exists in this increment. The browser asks for confirmation with the approved educational text, then stores `{context: "<boot_id>:<generation>", timestamp: <browser epoch milliseconds>}` under `terrabuddy.last-watering.v1` in `localStorage`. The timestamp is local/browser-provided and not authoritative device time. Display `Sin registro de riego`, `Regada hoy`, `Regada hace 1 día` or `Regada hace X días` using local calendar dates. On the first valid snapshot for a different boot/context, discard the old record. Saving a plant name or animation pack does not change the generation and must not clear the record. Browser storage can be disabled or cleared; report write failures and do not claim cross-device synchronisation. Neither alerts nor GPSAM are modified.

## Catalogue and custom validation

Catalogue responses preserve provisional status, threshold confidence and unknown values. Profile detail retains the existing JSON schema rather than reconstructing it from the lossy C++ representation.

Custom-profile requests contain a base slug and an allowlisted set of threshold overrides. The backend constructs and validates the complete profile.

Required validation:

- finite numbers;
- soil moisture within 0–100;
- light and daily exposure nonnegative;
- temperature finite, without inventing botanical bounds;
- known thresholds ordered;
- known critical limits strictly outside corresponding optimal limits when required for numerical risk;
- positive integer temporal tolerances with overflow-safe conversion;
- `null` paired with `ND`;
- unique nonzero identifier and valid slug;
- maximum complete profile size of 16 KiB.

Unedited tolerances and unknown thresholds are preserved. User-edited values are provisional, not documented botanical facts.

## Telegram contract

`GET /telegram` may expose:

```json
{
  "enabled": false,
  "token_configured": false,
  "chat_configured": false,
  "status": "NOT_CONFIGURED",
  "events": ["OPENED", "ESCALATED", "REMINDER", "RESOLVED"],
  "last_delivery_utc_s": null,
  "last_error_code": null
}
```

Token values are write-only. They never appear in GET responses, operation results or logs. Errors must not include request URLs containing credentials.

Tests and deliveries are queued. Delivery state is independent of `AlertManager` event-generation state.

## Errors and bounds

```json
{
  "error": {
    "code": "INVALID_FIELD",
    "message": "The supplied value is invalid.",
    "field": "plant_name",
    "retryable": false
  }
}
```

Use:

- `400`: malformed request;
- `401`: authentication required;
- `403`: forbidden origin, CSRF failure or insufficient permission;
- `404`: unknown resource;
- `405`: unsupported method;
- `409`: revision/context conflict;
- `413`: body too large;
- `422`: invalid field or profile;
- `429`: rate limit;
- `503`: busy or temporarily unavailable;
- `507`: insufficient storage.

Implemented integration failures include `503 SNAPSHOT_UNAVAILABLE`, `503 SNAPSHOT_STALE`, `503 FILESYSTEM_BUSY`, `404 ASSET_NOT_INSTALLED` and `500 JSON_CAPACITY_EXCEEDED`. A capacity failure never sends partial JSON. A failed/interrupted static stream closes its connection. HTTP socket receive/send timeouts are two seconds; asset streaming checks an eight-second deadline between chunks.

Catalogue and selection distinguish `503 FILESYSTEM_BUSY` (mutex contention; the frontend retries **read-only GET once**), `503 PROFILE_UNAVAILABLE` (file cannot be read) and `503 PROFILE_INVALID` (loaded candidate fails validation/canonicalisation). The earlier shared `PROFILE_UNAVAILABLE` response for contention was misleading. Failed mutations are not silently retried; a successful subsequent read clears the relevant view's error. No login or owner token is involved.

Initial targets: ordinary request bodies ≤1 KiB, custom-profile requests ≤16 KiB, monitoring responses ≤8 KiB. Measure serialisation overhead before fixing firmware allocations.
