# TerraBuddy — Agent instructions

## Project
ESP32-based Tamagotchi-inspired plant monitor. Read `docs/ARCHITECTURE.md`, `docs/API.md`, `docs/DESIGN.md` and `docs/ROADMAP.md` before planning changes. The roadmap preserves the original V0–V4 proposal.

## Technical decisions (initial baseline)
- C++ with Arduino framework and PlatformIO; ESP32 Wrover Module, pending board/partition verification.
- HTML, CSS and vanilla JavaScript; local assets only; LittleFS for deployed web files.
- REST/JSON; Python/Flask mock server implementing the same contract.
- Telegram Bot API over HTTPS, optional in V4.

## Working rules
- Inspect existing files and git status before changes; never overwrite existing work without checking.
- Plan one small roadmap task at a time; do not implement later versions unless requested.
- Keep hardware access, plant evaluation, persistence, networking and UI separate.
- PlantEngine is the only authority for plant states and alerts. Frontend renders them.
- Keep the mock and firmware API compatible. Changes to shared contracts require explicit approval and synchronized documentation/tests.
- Avoid blocking delays and unbounded network waits; keep sensing and OLED responsive offline.
- Missing/invalid readings must be explicit, never fabricated as zero. Never invent sensor calibration or botanical thresholds.
- Do not commit credentials, bot tokens, local secrets or generated build output.
- Use readable English identifiers and documentation; UI copy initially in Spanish.
- Add focused tests and report what was actually executed versus what requires hardware.
- Do not commit, push, install global dependencies or flash hardware without user authorization.

## Ownership during parallel work
Firmware: `firmware/`; web: `frontend/`; simulator: `mock-server/`; shared interfaces: `shared/` and `docs/API.md` (coordinate changes). Design assets: `frontend/assets/` (coordinate with frontend). Integration: `scripts/` and build configuration. Use separate Git worktrees if sessions run concurrently.
