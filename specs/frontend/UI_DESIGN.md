# Frontend UI design

**Status:** Visual design and refinements approved. Read-only embedded integration preserves this design. Initial interface language: Spanish.

Related specifications: [Requirements](REQUIREMENTS.md), [Architecture](ARCHITECTURE.md), [API contract](API_CONTRACT.md), [Implementation plan](IMPLEMENTATION_PLAN.md).

## Visual direction

Preserve the approved palette, typography, desktop grid and measurement distribution, botanical illustration, animation selector, navigation/footer structure and responsive behaviour. Refine the existing interface; do not redesign it.

Prioritise a polished 16:9 projector composition at 1366×768 and 1920×1080. Increase emphasis on environmental readings. Personality should come primarily from the illustrated fern, expressive pot and animations rather than sentimental or decorative copy. Remove introductory eyebrows, phrases around the plant and nontechnical card filler.

Use cream backgrounds, dark-green text, soft-green surfaces, warm accents, rounded cards and local botanical illustrations. Use system fonts; avoid external font dependencies.

Suggested palette: cream `#F8F5E9`, soft green `#CBDDB5`, leaf green `#63845B`, dark green `#345443`, warm yellow `#E9C681`, terracotta `#C98D68`.

Recommended hierarchy:

- body text: approximately 18–20 px on desktop;
- measurement values: approximately 20% larger than the approved prototype (38 → 46 px at 1366×768; 52 → 62 px at 1920×1080);
- measurement units: stronger weight/contrast, 22 px at 1366×768 and 26 px at 1920×1080; allow wrapping on small screens rather than clipping;
- page/plant heading: 28–36 px;
- central illustration: approximately 280–420 px high, adapting to viewport height.

Colour combinations must be contrast-tested. Pale green and yellow are surfaces, not default small-text colours.

## Approved interface copy

Use the following exact Spanish text, including punctuation. Inline emphasis may preserve the existing typographic treatment without changing the text.

| Element | Approved text |
|---|---|
| Main page heading | Tu planta, en tiempo real. |
| Logo subtitle | Monitorización inteligente. |
| Personalisation heading | Dale personalidad a tu planta. |
| Footer | TErraBuddy · Monitorización inteligente de plantas. |

Keep the existing About and GitHub footer links. Do not retain “Tu rincón verde” or decorative captions around the illustration.

## Main desktop layout

```text
┌─────────────────────────────────────────────────────────────────────┐
│ TErraBuddy     My plant   Species   Personalise   Settings            │
├─────────────────────────────────────────────────────────────────────┤
│ Pepita · Helecho de Boston                  Connected · updated 2s ago│
│                                                                     │
│ ┌─────────────────┐       ┌─────────────────┐   ┌─────────────────┐ │
│ │ Temperature     │       │                 │   │ Light now       │ │
│ │ 23.4 °C         │       │  Large species  │   │ 1,500 lux       │ │
│ │ Comfortable     │       │  illustration   │   │ Daily context…  │ │
│ └─────────────────┘       │                 │   └─────────────────┘ │
│ ┌─────────────────┐       │   Pot + face    │   ┌─────────────────┐ │
│ │ Soil moisture   │       │                 │   │ Air humidity    │ │
│ │ 55 % relative   │       └─────────────────┘   │ 61 % · monitored│ │
│ │ Backend label   │       Friendly state text   │ Neutral styling │ │
│ └─────────────────┘                            └─────────────────┘ │
│                                                                     │
│ Daily light: collecting history       [ I've watered my plant ]      │
│ Relevant active alerts                Last watering: not recorded    │
├─────────────────────────────────────────────────────────────────────┤
│ Species care · educational information, available below if needed    │
│ About TErraBuddy                                         GitHub      │
└─────────────────────────────────────────────────────────────────────┘
```

Use a three-column desktop grid with a wider central column. At smaller widths, move measurements below the plant rather than stretching a mobile layout across desktop.

Multiple alerts may expand below the main composition; do not hide critical alerts merely to retain a single-screen layout.

## Measurement presentation

| Backend meaning | Presentation |
|---|---|
| `OPTIMAL` | Green accent and backend-derived comfortable/low-risk wording |
| `MILD` | Warm-yellow badge, subtle coloured card edge, mild-deviation text and icon |
| `MODERATE` | Stronger amber badge and card edge, moderate-risk text and icon |
| `SEVERE` | Terracotta badge and stronger edge, elevated-risk text and icon |
| `CRITICAL` | Dark terracotta badge with cream text, pronounced edge and critical-risk text/icon |
| `UNKNOWN` | Neutral treatment and reason text |
| Air humidity | Neutral, “Monitored; not included in the current assessment” |
| Instantaneous low light | Neutral/contextual, “Daily exposure determines whether more light is needed” |

Severity and freshness are separate. A disconnected browser must not continue presenting old green cards as current measurements.

Risk treatments use only the API's assessment level; they do not calculate severity from measurements. Air humidity stays neutral. Remove filler from temperature and instantaneous-light cards, while preserving units, severity/validity labels and measurement age. Retain the relative/non-volumetric soil-moisture qualification, exclusion of air humidity from scoring, low-light daily-exposure context, and sensor-error/stale explanations. Empty detail lines must be hidden.

Daily-light presentation distinguishes:

- collecting today's exposure;
- no valid completed day;
- clock unavailable;
- previous-day assessment;
- persistent condition requiring attention.

Do not turn partial daily exposure into a percentage of “plant health”.

## Emotional states

Both packs cover every state. Suggested expression vocabulary:

| State | Expression |
|---|---|
| `HAPPY` | Relaxed eyes and smile |
| `THIRSTY` | Drooping eyes and small open mouth |
| `OVERWATERED` | Uneasy eyes and wavy mouth |
| `HOT` | Strained eyes with a small heat/sweat cue |
| `COLD` | Shivering mouth and compact eyes |
| `LOW_LIGHT` | Searching eyes and subdued expression |
| `EXCESS_LIGHT` | Squinting eyes |
| `SLEEPING` | Closed eyes and slow resting pose |
| `UNKNOWN` | Curious expression |

Classic uses angular pixel-style features. Kawaii uses rounded features. Avoid rapid flashing and distressing imagery.

Use one concise message below the plant. Do not duplicate it in a connected-state badge. Add a short practical recommendation only when appropriate; `HAPPY` needs no filler subtitle. The animation preview uses the same approved messages without changing the real state.

| Backend state | Exact message |
|---|---|
| `HAPPY` | ¡Estoy genial! |
| `THIRSTY` | Tengo sed |
| `OVERWATERED` | Demasiada agua |
| `HOT` | Tengo calor |
| `COLD` | Tengo frío |
| `LOW_LIGHT` | Necesito más luz |
| `EXCESS_LIGHT` | Demasiada luz |
| `SLEEPING` | Zzz... |
| `UNKNOWN` | Estado indeterminado |

For `UNKNOWN`, use a specific message only when the backend supplies the corresponding explanation:

| Backend explanation | Exact message |
|---|---|
| `INITIAL_ACQUISITION` | Recopilando datos. |
| `DAILY_HISTORY_UNAVAILABLE` | Evaluando el entorno. |
| `MEASUREMENT_UNAVAILABLE` | Datos insuficientes. |
| `MEASUREMENT_STALE` | Esperando nuevas mediciones. |
| Unspecified cause | Estado indeterminado |

An unavailable clock or unknown profile limits can be explained in a short technical subtitle under `Estado indeterminado`. Never invent a cause from measurements. Browser disconnection is separate and labelled **Sin conexión**; preserve the last backend expression with an explicit last-received-state label, never substitute a new `UNKNOWN` state. Initial transport connection may show `Conectando…` until a response or error arrives.

Sleeping is available in previews and fixtures, clearly labelled; production does not infer nighttime from the browser clock.

## Other sections

### Species

- Desktop card grid with local illustrations.
- Search common and scientific names.
- Selected-profile badge and provisional-profile badge.
- Detail view with existing thresholds and separately sourced care content.
- Selection confirmation explains that monitoring history restarts.

### Personalise

- Plant-name field.
- Classic/Kawaii selectors.
- All-state preview independent of the actual monitoring state.
- Explicit Save action and persistence result.
- Preview changes must not change the live OLED until saved.

In the current local increment, Personalise contains only a clearly labelled, browser-local animation preview for all nine states and both visual styles. There is no Save action and no preference mutation. The main page always returns to its API-supplied state and pack. `SLEEPING` explicitly notes that automatic night detection is not implemented.

### Settings

- Device and network information.
- Sensor, clock, storage and logger status.
- Diagnostic-display control.
- Clearly separated restart, calibration and reset sections.
- Capability-aware Telegram section.
- Unsupported actions explain their availability without pretending to execute.

### About

Explain that TErraBuddy measures environmental conditions and compares them with provisional species-specific requirements over time. Do not claim direct measurement of physiological stress.

Repository: <https://github.com/PVelascoSantana/TErraBuddy>.

## Interaction and accessibility

- Visible focus, meaningful labels and keyboard-operable dialogs.
- Explicit confirmation for disruptive or destructive actions.
- Polite live regions for save/watering results; do not announce every polling update.
- Reduced-motion support and stable page layout during refresh.
- Prominent demo-data label in the local mock environment.
- Offline and reconnecting messages preserve the timestamp of the last successful update.

## Refinement verification

- Verify exact approved headings, footer, all nine messages and backend-specific `UNKNOWN` reasons.
- At 1366×768 and 1920×1080, confirm enlarged values and units fit the existing composition and main monitoring content remains visible.
- Check narrow mobile screens, including long light values and the longer logo/footer copy, for overflow or clipped units.
- Recheck contrast for every risk treatment and retain text/icons in addition to colour.
- Preserve isolated preview behaviour, neutral humidity, stale/unavailable data handling and disconnected alert retention.
- Refresh review screenshots. No backend modification or hardware deployment is part of this refinement.

## Read-only embedded connection

The embedded increment preserves the approved design, including the project-provided logo. `source: DEVICE` shows **Conectado**, hides development scenario controls, and identifies **ESP32 · datos reales** in Settings. Device/display discovery failures never enable mock fallback. The OLED status is taken from the API and explicitly reports diagnostic mode; local expression previews still do not affect it. A known zero-soil reading remains visible as zero with the backend risk classification, not a fabricated sensor-error diagnosis.
