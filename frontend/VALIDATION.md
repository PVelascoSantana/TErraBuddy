# Local prototype validation — historical visual increment

This report records the approved visual increment before embedded integration. Current firmware compilation, tests and asset sizes (including the subsequently added project logo) are in [EMBEDDED_VALIDATION.md](EMBEDDED_VALIDATION.md). Historical results below are retained rather than presented as current hardware evidence.

## Scope and environment

Executed on 2026-12-09 on Linux, using Python 3.14.10, Node.js 26.13.1 and headless Chromium 159.0.8154.6 through Playwright. The optional accessibility scan used axe-core 4.14.1.

All checks used the loopback mock server. No firmware was compiled or uploaded, no physical ESP32 was contacted, and no experimental records were accessed. The existing firmware, botanical profiles and archived test files are unchanged.

## Actual results

| Check | Result |
|---|---|
| Python server/fixture suite | **8 tests passed** in the preceding increment; server and fixtures unchanged by this visual refinement |
| Browser functional/layout suite | **141 assertions passed** after the approved refinements |
| Browser uncaught JavaScript errors | **0** |
| External resource requests during browser suite | **0** |
| Automated axe WCAG 2 A/AA and 2.1 AA scan | **0 detected violations** across four views, scenario dialog and five risk/availability scenarios (10 scans) |
| Desktop composition | Four measurements and daily-light/action band fit at **1366×768** and **1920×1080**, without horizontal overflow |
| Mobile smoke check | No horizontal overflow at **390×844** and **320×740**; long light values and units stay within their cards |
| JavaScript syntax checks | Changed application modules passed `node --check`; API module unchanged from its preceding passing check |
| Uncompressed web payload | **67,451 bytes / 65.87 KiB**, below the 128 KiB budget |

### Approved minimalist refinement

- Preserved palette, typography, botanical artwork, desktop grid, animation selector, navigation/footer links and responsive structure.
- Applied the exact approved headings, logo subtitle and footer text.
- Removed decorative captions, introductory eyebrows, repeated connected-state badges and nontechnical card filler.
- Increased desktop values from 38 to **46 px** at 1366×768 and from 52 to **62 px** at 1920×1080; units are **22 px** and **26 px** respectively.
- Strengthened mild/moderate/severe/critical visual treatments using the existing warm palette, card accents and explicit labels/icons. Humidity remains neutral.
- Verified all nine approved messages in monitoring and both preview packs, backend-specific `UNKNOWN` messages, unspecified-cause fallback and the separate **Sin conexión** condition.
- Retained practical recommendations, sensor validity/ages, relative-soil qualification, humidity scoring exclusion and daily-light context.

### Behaviours verified

- All nine API-supplied plant states render correctly.
- Air humidity remains visually neutral for every state.
- Instantaneous low light remains unquantified and does not create `LOW_LIGHT` in the browser.
- Missing history, invalid sensors, initial acquisition, stale measurements and unavailable UTC have distinct presentation.
- Unavailable/disconnected readings use `—`, not a fabricated zero.
- Pending state transitions retain the consolidated expression.
- Active alerts survive unavailable data and disconnection.
- Failed responses, malformed snapshots and genuine aborted requests do not silently produce live readings; successful reconnection restores them.
- A failed cold start has no fabricated last-successful-update timestamp.
- Every snapshot identifies simulated data even if device discovery fails.
- All nine states in both preview styles leave the monitored expression unchanged.
- Sleeping preview explicitly states that night detection is not implemented.
- Reduced motion disables expression animations; normal motion enables lightweight blinking.
- Dialogs close with Escape and restore focus to the trigger.
- Unimplemented actions and views are labelled honestly.
- Mock route traversal, filesystem exposure, invalid Host and unsupported mutations are rejected.
- Fixture requests are isolated; one client's scenario does not change another client's response.

### Issues found and corrected

- External SVG symbols initially inherited incorrect fill/stroke presentation; corrected shared icon styling.
- A broad pack selector matched SVG data attributes; restricted controls to buttons.
- A rotated decorative halo produced a small mobile overflow; clipped the illustration stage and repositioned its caption.
- Initial secondary-text colours failed automated contrast checks; darkened them and reran the scan successfully.

## Actual asset accounting

Only `TErraBuddy/data/www/` contributes to this web payload:

| Asset | Bytes |
|---|---:|
| `assets/fern.svg` | 3,921 |
| `assets/icons.svg` | 2,401 |
| `css/style.css` | 23,481 |
| `index.html` | 9,878 |
| `js/api.js` | 5,052 |
| `js/app.js` | 17,746 |
| `js/expressions.js` | 4,972 |
| **Web total** | **67,451** |
| **Remaining web budget** | **63,621** |
| Existing ten botanical profiles | 45,888 |
| **Web + profiles** | **113,339** |

Using the documented 1,408 KiB partition, the existing 1,024 KiB CSV allowance, 96 KiB event allowance and 64 KiB logger reserve leaves **116,037 nominal bytes** after current web files and profiles. This is arithmetic, not measured free space; filesystem overhead, optional files and update staging still consume capacity.

No compression or build-time minification is required. Screenshots, fixtures, tools and tests are outside the web payload. Re-run `python3 frontend/tools/measure_assets.py` after asset changes; the tool exits unsuccessfully above 128 KiB.

## Screenshots

Captured with reduced motion for stable review images. Filenames identify the browser viewport; full-page images may be taller when alerts, a disconnect notice or secondary content require scrolling.

- [My plant — 1366×768](screenshots/my-plant-1366x768.png)
- [My plant — 1920×1080](screenshots/my-plant-1920x1080.png)
- [Thirsty state and active alert — 1366×768](screenshots/thirsty-1366x768.png)
- [Disconnected with retained alert — 1366×768](screenshots/disconnected-1366x768.png)
- [Isolated animation preview — 1366×768](screenshots/animation-preview-1366x768.png)
- [Mobile smoke check — 390×844](screenshots/my-plant-390x844.png)
- [Narrow mobile smoke check — 320×740](screenshots/my-plant-320x740.png)

## Limitations and remaining work

- The prototype has simulated data only; there is no ESP32 HTTP service or physical OLED integration.
- Expression geometry is a provisional browser implementation. Shared-definition export, hardware timing and monochrome parity require the OLED increment.
- The main illustration is a stylised Boston fern, not a complete ten-species illustration set.
- Species is an explicit placeholder. Settings is read-only. Plant naming and pack selection are not persistent.
- Watering opens an explanatory dialog and records nothing.
- Telegram, custom profiles, guided recalibration, factory reset and runtime profile switching are not implemented.
- Botanical care/placement/toxicity content has not been invented; verified species-specific educational content remains pending.
- Primary layout fits the target desktop viewports; additional alerts or error notices can legitimately extend the page vertically.
- Browser verification covers Chromium only. Firefox/Safari, screen-reader use, real projector readability and extended usability testing remain unverified.
- Automated accessibility results do not establish full accessibility conformance.
- No device RAM, firmware size, actual partition capacity, flash wear, networking load, TLS or hardware timing has been measured.
- Protected embedded mutations and non-destructive asset deployment remain future reviewed work. The current mock rejects writes and binds only to loopback.

**Stop point:** refinements are complete; final human visual approval is required before proceeding to further implementation.
