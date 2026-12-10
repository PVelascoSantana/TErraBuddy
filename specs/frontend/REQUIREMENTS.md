# Frontend requirements

## Status and scope

**Status:** Visual design approved. Read-only embedded implementation and compilation authorised and completed; physical deployment and hardware acceptance remain gated.

**Implementation baseline:** Repository revision `5fc1a8f` (validated backend and approved frontend, including the project logo).

The current increment adds a coherent `MonitoringPublisher`, bounded `MonitoringJson` projection and read-only `esp_http_server` service. Production serves the approved web assets from LittleFS and exposes monitoring, device and display GET routes. GPSAM, acquisition, alerts, checkpoints and OLED diagnostics retain their existing behaviour. The fixed profile remains `boston_fern`.

No physical uploads, runtime species selection, persistent preferences, physical emotional animations, watering registration or Telegram implementation are authorised in this increment. A dedicated web-asset updater is explicitly deferred.

Development must use `feature/frontend`, preserve existing work and experimental backups, and leave the archived `TErraBuddy/test/` directory untouched. The experiment is complete and records have been exported, as confirmed by the developer. Firmware and filesystem deployment still require separate explicit approval.

Related specifications: [Architecture](ARCHITECTURE.md), [API contract](API_CONTRACT.md), [UI design](UI_DESIGN.md), [Implementation plan](IMPLEMENTATION_PLAN.md).

## Priority 1: demonstration requirements

| ID | Requirement | Acceptance criterion |
|---|---|---|
| FE-01 | Serve an offline-capable web application from ESP32 LittleFS. | Core pages load without CDNs, external fonts or internet access. |
| FE-02 | Provide four primary sections: My plant, Species, Personalise and Settings. | Navigation is keyboard-accessible and clearly identifies the current section. |
| FE-03 | Make the plant the visual centre of the monitoring page. | At 1366×768 and 1920×1080, the plant, four measurements, state, connection status and primary action remain visible without horizontal scrolling. |
| FE-04 | Display backend measurements and assessments faithfully. | Unknown values are not rendered as zero; air humidity is neutral; instantaneous low light is not labelled confirmed deficiency. |
| FE-05 | Represent all nine backend plant states. | Both animation packs cover `HAPPY`, `THIRSTY`, `OVERWATERED`, `HOT`, `COLD`, `LOW_LIGHT`, `EXCESS_LIGHT`, `SLEEPING` and `UNKNOWN`. |
| FE-06 | Synchronise web and OLED emotional state. | Both use the consolidated backend state and saved pack. A pending candidate never replaces the current expression prematurely. |
| FE-07 | Provide the ten existing botanical profiles with search and local illustrations. | Names and environmental requirements originate from the repository profiles. Search matches common and scientific names. |
| FE-08 | Select and persist the monitoring profile safely. | Switching clears incompatible runtime evidence and checkpoints; reboot restores the selected profile. |
| FE-09 | Persist the plant name and selected animation pack. | Confirmed changes survive reboot; failed persistence is reported as failure. |
| FE-10 | Preserve diagnostic access. | Sensor, clock, filesystem, NVS and logger diagnostics remain available through an explicit diagnostic mode. |
| FE-17 | Provide an isolated animation preview. | A clearly labelled preview covers all nine states without changing the monitoring snapshot, saved pack or physical display. |

## Priority 2

- **FE-11 — Educational content:** Show separately sourced species information. Unknown descriptions, toxicity or care claims remain explicitly unavailable until verified.
- **FE-12 — Watering:** Record an event and show the last watering. Use device UTC when valid; otherwise retain an undated event with its boot-relative reference. Do not modify GPSAM or alert lifecycles.
- **FE-13 — Custom profiles:** Derive a provisional user profile from an existing profile; preserve unedited thresholds, temporal tolerances and provenance.
- **FE-14 — Settings:** Show device and connection information, capabilities and restart controls.
- **FE-15 — Telegram:** Configure supported notification preferences and deliver existing `AlertManager` events asynchronously.
- **FE-16 — About:** Explain sensing, species differences and GPSAM as an engineering heuristic, with the public repository link.

## Priority 3

Guided soil calibration, factory reset, full watering history and additional animation packs require separate increments.

Automatic night detection and watering-aware changes to GPSAM are outside this scope.

## Data integrity and accessibility

- Distinguish:
  - initial acquisition;
  - unavailable or invalid measurements;
  - stale measurements;
  - missing daily history;
  - unavailable UTC;
  - browser-to-device communication failure.
- Preserve active alerts when the backend reports missing data.
- Display the last successful browser update separately from individual sensor ages.
- Use text and icons alongside severity colours.
- Support keyboard navigation, visible focus, reduced motion and adequate contrast.
- Spanish is the approved initial interface language; source code and technical specifications remain English.
- Simulated data must carry a persistent **Demo data** label. Production must never silently fall back to simulated readings.

## Global acceptance

A feature is complete only when its behaviour, failure handling and persistence requirements have been verified. Hardware-dependent acceptance must be reported separately from browser/mock testing.

## Approved scope adjustments

- Bring read-only ESP32 integration forward immediately after the local visual prototype, conditional on experiment completion and explicit deployment approval.
- Use a trusted, isolated local presentation network; never expose the prototype publicly. Protect state-changing operations without adding cloud accounts or enterprise authentication infrastructure.
- Preserve the 128 KiB web-asset budget and measure actual bytes throughout development.
- Profile-switching semantics are approved in principle, subject to implementation review and failure/recovery tests.
- Telegram, custom profiles, guided recalibration and factory reset may be deferred to preserve the core demonstration.
- Before firmware integration, review the diagnostic-mode API, record/profile identification and non-destructive web-asset update procedure specified in the companion documents.

## Read-only acceptance boundary

- `GET /api/v1/monitoring`, `/api/v1/device` and `/api/v1/display` are implemented. Unsupported mutations return `405`; absent routes return `404`.
- Monitoring uses `source: "DEVICE"`; development fixtures use `MOCK`. No production fallback to simulated data is permitted.
- Unknown/unavailable values remain null; an actual valid soil value of zero remains zero. Probe disconnection detection is not implemented and must not be inferred from ADC validity.
- Physical OLED remains diagnostic-only, with `selection_supported: false`. Browser previews remain local.
- Checkpoint schema/version and the existing 47-column CSV remain unchanged. Boot context identifies the fixed profile and hash.
- Source compilation, host contract/regression tests and offline filesystem image round-trip are executed checks. Physical HTTP, task timing, heap stability and checkpoint restoration still require hardware approval/testing.
- Stop after this increment; do not begin further functionality before physical read-only integration acceptance.

## Validation context supplied by the developer

The completed trial reports 50.09 h of continuous operation, 2,958 records, no unexpected reboots, four valid measurements in every record, complete agreement of instantaneous scores with independent calculations, approximately 0.053% reconstructed daily-light error, and correct persistence, trends, state hysteresis and critical alerts. Post-experiment zero-soil readings are attributed to deliberate probe disconnection. These results are accepted as developer-provided context, not re-analysed or claimed as new experimental results by this increment. They do not scientifically validate GPSAM or botanical thresholds.
