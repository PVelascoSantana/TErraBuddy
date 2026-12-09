# Frontend implementation plan

**Status:** Architecture approved with adjustments; local browser prototype authorised. Stop after the prototype for human visual/functionality review.

Related specifications: [Requirements](REQUIREMENTS.md), [Architecture](ARCHITECTURE.md), [API contract](API_CONTRACT.md), [UI design](UI_DESIGN.md).

## Approval gates

1. Architecture and prototype scope approved; review implementation details before embedded mutations.
2. Confirm board, Arduino-ESP32 version, partition configuration and build process.
3. Approve each implementation increment.
4. Obtain separate hardware-deployment approval after the experiment and preservation of its records.

This increment authorises local HTML/CSS/JavaScript, SVG assets, a Python mock server and tests only. No C++ modifications or hardware uploads. Persistent settings, runtime switching and notification delivery remain out of scope.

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

Hardware deployment dates are conditional. Bring read-only integration forward immediately after visual prototype acceptance when the experiment and deployment gates permit it. If blocked, continue local animation/catalogue work; never interrupt the experiment to meet this schedule.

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
- API and OLED use the consolidated state.
- Filesystem streaming and logging preserve record integrity.
- NVS failure does not produce a false save confirmation.
- Profile A → B → A never restores incompatible old evidence.
- Power-loss fault cases around settings commit and checkpoint creation.
- Restart preserves configuration and follows existing checkpoint semantics.
- Snapshot ages remain correct across reboot and supported timer rollover.
- OLED transfers do not cause unacceptable sensor delays.
- Repeated requests show stable heap and acceptable stack margins.

New tests belong outside the archived test directory.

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

- Confirm the board/FQBN, Arduino-ESP32 version and partition scheme. LittleFS capacity is documented, not measured in this phase.
- Isolated-network prototype security is approved; review owner-session implementation before mutations. No public exposure. Web Telegram-token entry remains gated on protected transport.
- Profile-switch semantics are approved in principle; implementation and recovery tests remain required.
- Spanish is approved. Diagnostic-mode API semantics are now specified and require pre-integration review.
- Deferring Telegram, custom profiles, calibration and factory reset is approved if needed for core stability.
- Review versioned experimental profile identification and non-destructive web updates in `ARCHITECTURE.md` before firmware integration.
- Budget the shared I2C bus before increasing OLED frame rate.
- Prepare the demonstration for legitimate `UNKNOWN` states: without a valid previous-day checkpoint, complete daily evidence may take approximately 24–48 hours of uninterrupted monitoring after startup. Do not force `HAPPY` for presentation purposes.

## Verification status

Baseline architecture findings derive from source inspection. Record current local tests, screenshots and measured asset sizes in `frontend/VALIDATION.md`. Browser verification does not imply firmware, hardware, flash-usage or heap verification.
