# Frontend HTTP API contract

## Status

**Status:** Read-only embedded implementation complete and compiled; physical validation pending. Only static assets and the three GET routes below are implemented on ESP32. Mutation contracts remain future specifications.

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
| `POST /session` | Exchange a temporary pairing code for a session | Core |
| `DELETE /session` | End the session | Core |
| `GET /monitoring` | Measurements, risks, daily light, state and active alerts | Core |
| `GET /device` | Firmware, capabilities, network and resource status | Core |
| `GET /display` | OLED availability and current runtime display mode | Core integration |
| `PUT /display` | Select companion or diagnostic mode | Core integration |
| `GET /profiles` | Bounded botanical catalogue summary | Core |
| `GET /profiles/{slug}` | Existing schema-v1 profile and separate metadata | Core |
| `PUT /active-profile` | Request a validated profile switch | Core |
| `GET /preferences` | Read saved name and animation pack | Core |
| `PATCH /preferences` | Update name and/or animation pack | Core |
| `GET /operations/{id}` | Read queued-operation status | Core |
| `POST /watering-events` | Register a watering event | Secondary |
| `GET /watering-events/latest` | Read the last event | Secondary |
| `POST /custom-profiles` | Create a provisional profile from a base profile | Secondary |
| `POST /device/restart` | Confirmed restart | Secondary |
| `GET /telegram` | Redacted configuration and delivery status | Secondary |
| `PUT /telegram` | Update allowed configuration; token write requires protected transport | Secondary |
| `POST /telegram/test` | Queue a test notification | Secondary |

Calibration and factory-reset endpoints are reserved for later approved contracts. Capability flags report them as unsupported until then.

### Implemented ESP32 subset

- `GET /monitoring`, `GET /device`, `GET /display`: production implementations.
- All non-GET methods: `405 READ_ONLY_DEVICE`. Session creation, selection, preferences and other mutation handlers do not exist yet.
- Other routes, including `/dev/scenarios`, profile APIs and filesystem/log browsing: `404`.
- The nine static URI entries (root/index aliases and eight unique deployed files) are explicitly allowlisted in `WebApi.cpp`; no directory traversal or arbitrary file access.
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

Embedded state-changing requests are authenticated, validated and queued. A `202 Accepted` response means queued, not applied. Persistent operations report success only after durable storage; runtime-only display selection reports success after application. The current mock exposes read-only production routes and rejects mutations with `405 Method Not Allowed`.

```json
{
  "operation_id": "boot-scoped-id",
  "status": "QUEUED"
}
```

Operation statuses: `QUEUED`, `RUNNING`, `SUCCEEDED`, `FAILED`.

Successful configuration operations return the committed revision and profile generation. Failed operations return the standard error object. Operation history is bounded; after reboot or expiry, clients reconcile through authoritative GET endpoints.

Use request identifiers for retry-sensitive operations. Do not automatically retry restart or watering after an ambiguous response without reconciliation.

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

Require the owner session and same-origin/CSRF protection. Return `409` for boot/revision conflicts, `422` for unknown modes, `503 DISPLAY_UNAVAILABLE` for an unavailable OLED and `409 CAPABILITY_UNAVAILABLE` when selection is unsupported. Queue the operation and change mode in the sole display owner between transfers; success returns the updated display object. No profile, history, alerts, animation pack or plant state changes. Selection is runtime-only, defaults to `COMPANION` after reboot, and never writes NVS. A device in diagnostic mode may show diagnostics while the web continues showing the authoritative emotional state, with an explicit diagnostic-mode label.

The current mock reports `available: false`, `selection_supported: false`. The embedded GET reports `mode: "DIAGNOSTIC"`, `revision: 0`, `selection_supported: false`, `persisted: false`, with availability taken from existing diagnostic initialisation. Neither implementation supports this PUT route. Runtime selection and the future `COMPANION` boot default above are deferred.

### Implemented device information

`GET /device` returns `mode: "DEVICE"`, firmware identifier, `boot_id`, published `uptime_ms`, board build identifier, Arduino-ESP32 and ESP-IDF versions. `connection` contains connected/IP/RSSI status. `resources` contains free/minimum heap, largest free block, flash size, application bytes/capacity and LittleFS total/used bytes. Filesystem usage is sampled by the backend every 30 seconds; heap metrics are refreshed by the HTTP task for this route.

`http` reports the configured 6,144-byte stack, four-socket limit and the task's minimum remaining stack in ESP-IDF bytes. `status` reports filesystem/NVS initialisation, logger readiness/enabled/blocked state and nullable last write success. Initialised NVS does not guarantee every checkpoint write succeeded. The `display` object matches the diagnostic GET semantics above.

Only `capabilities.monitoring` is true. Display selection, physical emotions, preference writes, profile switching, watering, Telegram, calibration and factory reset are false. Low-level heap and stack metrics still require physical validation under load; host tests do not measure them.

### Local mock extension

Production-shaped monitoring uses the four keys `temperature`, `air_humidity`, `soil_moisture`, `light`; assessments use the same names except air humidity. Profile metadata includes `slug`, `name`, `scientific_name`, `hash`, `generation`, `config_revision` and `provisional`. `clock` has `available` and nullable `utc_s`. `daily_light.current` is `null` without a valid clock.

`GET /device` includes `mode: "MOCK"` and capability flags. `GET /dev/scenarios` lists local fixture identifiers and Spanish labels. A development-only `X-Mock-Scenario` header selects a fixture for `GET /api/v1/monitoring`; it does not modify server or device configuration. These `/dev/` routes and headers are not production features. Unknown fixture identifiers return `404`.

The `disconnected` fixture returns `503` to exercise failed polling; browser tests additionally simulate a genuine dropped connection. It is not a fabricated monitoring snapshot. The `sleeping` fixture is explicitly preview-only; automatic nighttime detection stays unsupported.

Mock responses contain explicit pre-authored assessments, never JavaScript risk calculations. Response timing and sample ages may be advanced within fixture sampling periods solely to simulate acquisition freshness.

### Preferences

```json
{
  "request_id": "client-generated-id",
  "expected_revision": 7,
  "plant_name": "Pepita",
  "animation_pack": "kawaii"
}
```

- `plant_name`: trimmed non-empty UTF-8, at most 48 bytes; no control characters.
- `animation_pack`: `classic` or `kawaii`.
- Omitted fields remain unchanged.
- Unknown fields are rejected.
- The response reports success only after persistence succeeds.

### Profile selection

```json
{
  "request_id": "client-generated-id",
  "expected_revision": 8,
  "slug": "pothos",
  "confirm_new_monitoring_context": true
}
```

The confirmation corresponds to the UI explanation that profile-specific history will restart. A stale revision returns `409 Conflict`.

### Watering

```json
{
  "request_id": "client-generated-id"
}
```

The server timestamps acceptance. The client cannot supply an authoritative watering date.

Stored result:

```json
{
  "event_id": "server-generated-id",
  "profile_generation": 3,
  "utc_s": null,
  "boot_id": "example-boot",
  "uptime_ms": 950000,
  "clock_valid": false
}
```

Retain the latest request identifier with the event for retry deduplication. No automatic replay is allowed after that deduplication context is superseded.

Watering does not acknowledge, suppress or resolve environmental alerts.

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

Initial targets: ordinary request bodies ≤1 KiB, custom-profile requests ≤16 KiB, monitoring responses ≤8 KiB. Measure serialisation overhead before fixing firmware allocations.
