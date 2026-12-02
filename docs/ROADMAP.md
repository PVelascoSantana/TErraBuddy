# Development roadmap

Versions follow the original proposal; parallel work changes start order, not acceptance gates. All unchecked items are pending confirmation, not evidence that no work exists.

## Phase 0 — Shared foundation (before parallel sessions)
- [ ] F01 Inspect repo, confirm board/toolchain and create minimal directory structure.
- [ ] F02 Review API and state model; agree on unresolved decisions.
- [ ] F03 Create Flask mock with deterministic status scenarios and API contract tests.
- [ ] F04 Establish web asset build/copy script and ignore rules.

## V0 — Component validation (previous work)
- [x] OLED SH1107/U8g2 initial test.
- [x] SHT3x initial reading test.
- [x] Soil probe initial raw readings.
- [x] ESP32 WiFi AP initial test.
- [ ] Resolve BH1750 detection and host USB access; verify actual hardware setup.
- [ ] Calibrate soil probe in actual substrate.

## V1 — Functional Tamagotchi (firmware track)
- [ ] FW01 Sensor snapshot model and acquisition/validation.
- [ ] FW02 Filtering and calibration interface.
- [ ] FW03 Pure PlantEngine with configurable thresholds, alerts and priority tests.
- [ ] FW04 Nonblocking OLED animation manager and default assets.
- [ ] FW05 Integrate sensors, evaluation and animations on ESP32.
Gate: changed conditions update state and OLED without blocking; unavailable sensors explicitly represented.

## V2 — Connected plant (web + firmware tracks)
- [ ] UI01 Establish palette, layout and character SVG placeholder.
- [ ] UI02 Dashboard with mock API, all states and disconnected/loading/stale behavior.
- [ ] UI03 Responsive and accessibility checks.
- [ ] NET01 WiFi AP/STA setup and recovery.
- [ ] NET02 Implement /api/status and static file serving.
- [ ] INT01 Build/copy assets, upload LittleFS and integrate browser with real ESP32.
Gate: local browser displays actual sensor snapshot, state and alerts. Can start UI01/UI02 after F02/F03, in parallel with V1.

## V3 — Species and customization
- [ ] SP01 Define catalog schema and source a small set of profiles; identify actual plant.
- [ ] SP02 SpeciesRepository and validated effective threshold merging.
- [ ] SP03 Persistent configuration and API endpoints.
- [ ] UI04 Catalog, species detail and selection.
- [ ] UI05 Appearance variants and settings screens.
- [ ] INT02 Verify settings persist after reboot and alter evaluation consistently.
Gate: user can select a species, inspect needs, customize animations and verify effective thresholds. Original proposal regards V3 as consolidated project.

## V4 — Telegram and autonomous power (extension)
- [ ] TG01 STA Internet, TLS/time sync and secure provisioning design.
- [ ] TG02 Authorized bot commands and status formatting.
- [ ] TG03 Alert transition notifications, cooldown and bounded retry.
- [ ] TG04 Verify network loss does not block local operation.
- [ ] PW01 Measure power consumption and evaluate battery/solar strategy.
Gate: notifications work without breaking offline functionality; autonomous power validated separately.

## Parallel workflow
Agree F02 before concurrent implementation. Firmware session owns firmware; frontend session owns frontend; design session owns assets with explicit coordination; mock session owns mock-server. Use small task branches or separate worktrees. Merge shared contract changes first. Review each task, run available tests, record hardware-only checks and update this roadmap only after verification.
