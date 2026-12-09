# Frontend requirements

## Status and scope

**Status:** Architecture approved with adjustments; local browser prototype authorised. Embedded implementation and deployment remain separately gated.

**Implementation baseline:** Repository revision `206689e`.

The current increment implements the visual foundation, desktop navigation, My plant monitoring page, isolated expression preview, Python mock server and representative fixtures. Visual quality at 1366×768 and 1920×1080 is the first acceptance priority. No C++ changes, physical uploads, persistent settings, runtime profile switching or Telegram implementation are authorised in this increment.

Development must use `feature/frontend`, preserve existing work, and leave the archived `TErraBuddy/test/` directory untouched. Firmware and filesystem deployment require separate approval after the ongoing experiment is complete.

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
