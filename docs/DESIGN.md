# Frontend design

## Concept
Friendly virtual pet interface rather than an industrial dashboard. Mobile-first, responsive, accessible, usable without Internet. Initial copy in Spanish.

## Visual direction
| Token | Color |
|---|---|
| Forest / primary | #244C37 |
| Sage | #73956F |
| Pastel green | #DFE9D4 |
| Warm yellow | #F3D889 |
| Cream / background | #FAF8EF |
| White / surface | #FFFFFF |

Use dark green text on light backgrounds, rounded cards, generous spacing, gentle animation and a rounded system font initially. Use locally stored SVG illustrations/icons; optional compressed WebP when appropriate. Avoid remote fonts, CDNs and heavy animation libraries. Respect reduced-motion preference and contrast; never communicate warnings only through color.

## Screens
### My plant (V2)
Header with TerraBuddy branding and connection indicator. Plant name and central animated character. Sensor cards around the character on wider screens; responsive grid below it on narrow screens. Show soil moisture, temperature, ambient humidity and light with units. State message and all active alerts. Last update and explicit unavailable/stale states. No fictional values when disconnected.

### Species (V3)
Searchable local catalog, illustration, common/scientific name, short description, documented requirements and select action. Unknown values labeled as unavailable. Begin with a small validated catalog; fern identification pending.

### Appearance (V3)
Preview and select prebuilt animation variants; no animation editor. Name personalization may live here or in settings.

### Settings (V3/V4)
Species selection, optional thresholds, validation and confirmation. WiFi setup/recovery and Telegram configuration when supported, never echo stored secrets.

## Character states
| Code | Spanish example | Expression |
|---|---|---|
| happy | ¡Estoy genial! | Smile, gentle movement |
| thirsty | Tengo sed | Drooping / worried |
| hot | ¡Qué calor! | Sweat / sun |
| cold | ¡Qué frío! | Shivering |
| sleeping | Zzz… | Closed eyes |
| unknown | No tengo suficientes datos | Neutral / question mark |

Keep silhouette, palette and proportions consistent. OLED variants are separate monochrome assets at 128x128; web art can share the character concept without sharing its file format. First dashboard may use a simple original SVG placeholder; iterate visually before expanding the catalog.

## Acceptance
Usable at 360 px and desktop widths; no horizontal overflow; keyboard accessible; all assets local; mock states, sensor failures, multiple alerts and disconnect tested. Track asset sizes and check actual LittleFS capacity before choosing a final budget.
