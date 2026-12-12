# Frontend requirements

## Status and scope

**Status:** Read-only integration and volatile-profile backend physically accepted for this frontend increment; browser catalogue, personalisation and local watering implemented pending physical UI acceptance.

**Implementation baseline:** Repository revision `5fc1a8f` (validated backend and approved frontend, including the project logo).

The current frontend increment uses the existing runtime catalogue, same-origin volatile profile changes and RAM-only personalisation on a private trusted network. The backend remains authoritative for GPSAM; reboot restores `boston_fern`. Browser-only watering history is not a GPSAM input.

Physical OLED rendering, Telegram, backend watering, runtime calibration, persistent custom-profile libraries and a dedicated web-asset updater remain outside this increment. Uploads require separate approval.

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
| FE-06 | Keep web expressions tied to the consolidated backend state. | A pending candidate never replaces the current expression prematurely. Physical OLED rendering belongs to the separate human implementation. |
| FE-07 | Show all ten existing botanical profiles as visual cards. | Names and environmental requirements originate from the repository profiles; there is no search bar. Detail cards show known optimal and critical bounds; full thresholds/confidence/tolerances remain collapsible. |
| FE-08 | Select a built-in or custom botanical profile in RAM. | Switching clears incompatible runtime evidence and checkpoints; reboot restores Boston fern. |
| FE-09 | Set the plant name and selected animation pack for this session. | Confirmed changes appear in the authoritative snapshot, do not reset GPSAM and revert on reboot. |
| FE-10 | Preserve diagnostic access. | Sensor, clock, filesystem, NVS and logger diagnostics remain available through an explicit diagnostic mode. |
| FE-17 | Provide an isolated animation preview. | A clearly labelled preview covers all nine states without changing the monitoring snapshot, saved pack or physical display. |

## Priority 2

- **FE-11 — Educational content:** Show separately sourced species information. Unknown descriptions, toxicity or care claims remain explicitly unavailable until verified.
- **FE-12 — Watering:** After explicit confirmation, store only the last watering timestamp in this browser's `localStorage`, scoped to the current boot and context generation. Show elapsed local calendar days; clear it when a new monitoring context is confirmed, but not on personalisation. No backend event, GPSAM modification or alert suppression.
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

**Historical integration milestone:** read-only monitoring was subsequently accepted on physical hardware (14/14 initial checks). The catalogue/personalisation backend was then accepted for this frontend increment; its mutation contract remains bounded, same-origin and revision-checked. The private-network prototype now explicitly permits local changes without an owner code.

- `GET /api/v1/monitoring`, `/api/v1/device` and `/api/v1/display` are implemented. Unsupported mutations return `405`; absent routes return `404`.
- Monitoring uses `source: "DEVICE"`; development fixtures use `MOCK`. No production fallback to simulated data is permitted.
- Unknown/unavailable values remain null; an actual valid soil value of zero remains zero. Probe disconnection detection is not implemented and must not be inferred from ADC validity.
- Physical OLED remains diagnostic-only, with `selection_supported: false`. Browser previews remain local.
- Checkpoint schema/version and the existing 47-column CSV remain unchanged. Boot context identifies the fixed profile and hash.
- Source compilation, host contract/regression tests and offline filesystem image round-trip are executed checks. Physical HTTP, task timing, heap stability and checkpoint restoration still require hardware approval/testing.
- Stop after this increment; do not begin further functionality before physical read-only integration acceptance.

## Validation context supplied by the developer

The completed trial reports 50.09 h of continuous operation, 2,958 records, no unexpected reboots, four valid measurements in every record, complete agreement of instantaneous scores with independent calculations, approximately 0.053% reconstructed daily-light error, and correct persistence, trends, state hysteresis and critical alerts. Post-experiment zero-soil readings are attributed to deliberate probe disconnection. These results are accepted as developer-provided context, not re-analysed or claimed as new experimental results by this increment. They do not scientifically validate GPSAM or botanical thresholds.
