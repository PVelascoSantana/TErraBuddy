# Frontend implementation plan

**Status:** Visual design approved; read-only embedded implementation and host verification complete. Stop for explicit deployment approval and physical validation before further functionality.

Related specifications: [Requirements](REQUIREMENTS.md), [Architecture](ARCHITECTURE.md), [API contract](API_CONTRACT.md), [UI design](UI_DESIGN.md).

## Approval gates

1. Architecture and prototype scope approved; review implementation details before embedded mutations.
2. Installed core/toolchain and compiled target verified; confirm that the selected ESP32 Dev Module/4 MB/default-partition configuration matches the physical board before upload.
3. Approve each implementation increment.
4. Obtain separate hardware-deployment approval after the experiment and preservation of its records.

This increment authorises read-only firmware implementation and compilation. Physical uploads remain unauthorised. Persistent settings, runtime switching, watering, physical emotional animations, notification delivery and a dedicated asset updater remain out of scope. The completed experiment and backup are developer-confirmed; GPSAM needs no redesign.

## Milestones

| Day | Increment | Main dependencies/files | Acceptance |
|---|---|---|---|
| 1 | Specifications and visual direction | `specs/frontend/*` | Human review of API, layout, resource budget and profile-switch semantics |
| 2 | Local monitoring experience | `data/www/*`, `frontend/tools`, fixtures | Main layout verified at both desktop resolutions; explicit unavailable/stale/disconnected states |
| 3 | Early read-only integration, conditionally approved | Publisher and HTTP GET routes; no mutation endpoints | Experiment complete, deployment explicitly approved, display contract/log identity/asset-update procedure reviewed; live snapshot semantics match mock |
| 4 | Shared OLED animations, catalogue and personalisation | Shared animation exporter, display owner, catalogue and preview views | Eighteen pack/state combinations; diagnostics preserved; state consistency verified |
| 5 | Reviewed mutation integration | Command queue, settings and profile controller | Persistence and safe switch/reboot tests; isolated-network mutation protection; no false success |
| 6 | Integration correction; secondary functions if stable | Watering, About, basic settings; optional Telegram worker | Core stability gates pass before optional work |
| 7 | Presentation rehearsal and contingency | Documentation, packaged assets, demo fixtures | Reproducible launch; correct live/demo labelling; stable projector layout |

Read-only implementation has been brought forward after visual acceptance and experiment completion. Deployment is still conditional. Do not start later animation/catalogue/mutation increments while physical read-only acceptance is pending.

## Current increment completion record

- Implemented fixed-size publication, bounded JSON projection, read-only HTTP/static serving and filesystem arbitration.
- Preserved existing GPSAM/evaluation/acquisition modules, checkpoints, logger implementation and OLED diagnostics; only orchestration/publication additions were made to the sketch.
- Added private local WiFi configuration without credentials in public files.
- Updated UI source/display-status reporting while preserving the approved layout and illustration/logo.
- Compiled successfully for Arduino-ESP32 4.0.0, ESP32 Dev Module, 4 MB/default partition, PSRAM disabled.
- Executed host contract/regression/concurrency tests, browser mock and production-contract checks, accessibility scans and offline LittleFS build/extract verification with copies of exported logs.
- See [EMBEDDED_VALIDATION.md](../../frontend/EMBEDDED_VALIDATION.md) for actual counts and sizes, and [DEPLOYMENT.md](../../frontend/DEPLOYMENT.md) for the approval-gated manual procedure/checklist.

## Local mock environment

Implement a standard-library Python server bound to `127.0.0.1`.

It serves the same static files and `/api/v1` contract as the ESP32. The browser does not need a separate simulated-risk implementation.

Fixtures cover:

- all nine plant states;
- both packs;
- initial acquisition;
- insufficient daily history;
- unavailable UTC;
- invalid and stale sensors;
- air humidity without risk;
- low instantaneous light without confirmed deficiency;
- unquantified daily alerts;
- pending state transitions;
- active alerts with missing current data;
- network timeout, malformed response and recovery;
- reboot, revision conflict and failed persistence;
- profile switch;
- watering without a clock.

Fixtures contain explicit assessment outputs. They are not a second GPSAM evaluator. Where useful, later generate golden fixtures from the existing C++ evaluator on a host.

The current mock is read-only. Scenario selection is request-local and does not simulate persistent mutations. Revision-conflict, failed-persistence, profile-switch and watering-write fixtures belong to later increments.

## Required verification

### Browser and contract

- Desktop screenshots at 1366×768 and 1920×1080.
- Keyboard, focus, contrast and reduced-motion checks.
- No external requests for core functionality.
- Contract tests for nullable numbers, enum handling and error responses.
- No overlapping polling requests or stale-response replacement.
- No fabricated values or browser-derived plant states.

### Embedded integration

- Concurrent HTTP reads cannot observe mixed profile generations.
- Slow clients do not stall acquisition or GPSAM.
- API uses the consolidated state; physical OLED remains explicitly diagnostic-only in this increment. Shared emotional rendering is a later acceptance criterion.
- Filesystem streaming and logging preserve record integrity.
- NVS failure does not produce a false save confirmation.
- Profile A → B → A never restores incompatible old evidence.
- Power-loss fault cases around settings commit and checkpoint creation.
- Restart preserves configuration and follows existing checkpoint semantics.
- Snapshot ages remain correct across reboot and supported timer rollover.
- OLED transfers do not cause unacceptable sensor delays.
- Repeated requests show stable heap and acceptable stack margins.

New tests belong outside the archived test directory.

Mutation-specific criteria above (settings failure, A → B → A and commit power loss) remain deferred. Hardware HTTP concurrency, I2C/acquisition cadence, NVS restoration and heap/stack stability are not established by host tests.

## Telegram increment

Use only `AlertManager` events:

`OPENED`, `ESCALATED`, `REMINDER`, `RESOLVED`.

A separate worker consumes a bounded queue. It uses connection/read timeouts, bounded retries with backoff and observable delivery failures.

Notification payloads include profile-generation context. Queue overflow is reported; it must not block monitoring. Do not promise exactly-once Telegram delivery after an ambiguous network failure.

An initial RAM queue may lose pending deliveries on reboot; persistent delivery queues require a separate storage decision.

TLS validation, credential handling and offline behaviour are mandatory acceptance criteria. If they cannot be completed, defer Telegram.

## Deferred functionality

Defer in this order when the core is at risk:

1. additional animation packs and advanced settings;
2. full watering history;
3. guided calibration and factory reset;
4. Telegram;
5. custom profiles;
6. unsourced educational content.

Keep the polished monitoring page, both complete packs, catalogue selection and persistent personalisation as the core target. Unsourced educational claims must never be published, regardless of available time.

## Factory-reset proposal requiring separate approval

Proposed semantics:

- preserve firmware, web assets, built-in profiles and experimental logs;
- remove user preferences, custom profiles, watering records, Telegram credentials, pairing sessions and profile checkpoints;
- return to the approved default profile;
- restore calibration defaults;
- define WiFi credential removal only after credentials have been moved out of compiled constants.

Because some of these settings are not currently stored dynamically, this operation must not be implemented as a blanket NVS erase or LittleFS format.

## Backend changes eventually required

- Publish a coherent monitoring snapshot with availability diagnostics.
- Add an HTTP service, authentication and bounded command handling.
- Replace the forced production profile override with approved selection precedence.
- Add versioned preference persistence and generation-aware checkpoints.
- Add a profile-switch coordinator.
- Introduce one OLED owner with emotional and diagnostic modes.
- Coordinate shared filesystem access.
- Add device information and capability reporting.
- Add watering persistence in a later increment.
- Add runtime calibration only in a separately approved increment.
- Add asynchronous Telegram delivery without modifying alert evaluation.

GPSAM equations, thresholds, prioritisation and alert rules remain under the existing backend design.

## Risks and open decisions

- Confirm the physical board/FQBN and existing on-device partition scheme before upload. Installed Arduino-ESP32 is 4.0.0; the compiled default table provides 1,310,720 bytes per application slot and 1,441,792 raw LittleFS partition bytes. Actual device-reported usage remains pending.
- Isolated-network prototype security is approved; review owner-session implementation before mutations. No public exposure. Web Telegram-token entry remains gated on protected transport.
- Profile-switch semantics are approved in principle; implementation and recovery tests remain required.
- Spanish is approved. Diagnostic-mode API semantics are now specified and require pre-integration review.
- Deferring Telegram, custom profiles, calibration and factory reset is approved if needed for core stability.
- Review versioned experimental profile identification and non-destructive web updates in `ARCHITECTURE.md` before firmware integration.
- Budget the shared I2C bus before increasing OLED frame rate.
- Prepare the demonstration for legitimate `UNKNOWN` states: without a valid previous-day checkpoint, complete daily evidence may take approximately 24–48 hours of uninterrupted monitoring after startup. Do not force `HAPPY` for presentation purposes.

## Verification status

Baseline visual results remain in `frontend/VALIDATION.md`. Current firmware compilation, host checks, resource accounting and explicit unexecuted hardware tests are recorded in `frontend/EMBEDDED_VALIDATION.md`. Compilation and browser verification do not imply physical deployment or runtime heap validation.
