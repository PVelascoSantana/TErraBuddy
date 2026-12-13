# Botanical profiles

[Project README](../README.md) · [Documentation index](../README.md#documentation)

[`ProfileStore`](../TErraBuddy/src/ProfileStore.cpp) loads versioned JSON botanical profiles from LittleFS using ArduinoJson 7. The built-in catalogue contains ten species under [`data/plants/`](../TErraBuddy/data/plants/), one file per species. The web interface also supports one active custom profile, created at runtime. All profiles use the same [GPSAM](GPSAM.md) evaluation logic.

## Botanical sources and confidence

The built-in profiles are based on specialist botanical and horticultural references selected for their reliability. Each JSON file records its supporting references in the `sources` field, grouped by environmental parameter, so the origin of the configuration can be consulted directly.

Published cultivation guidance does not always provide precise numerical critical limits or exposure tolerances suitable for an embedded risk model. Where necessary, qualitative guidance is translated into provisional numerical estimates, with confidence codes distinguishing documented, derived, estimated and unknown values. Unsupported values remain unknown rather than being assigned arbitrary numbers.

The references support the botanical basis of the catalogue; they do not establish that every threshold, tolerance or GPSAM coefficient has been scientifically validated. The profiles remain provisional, and the confidence codes describe the provenance of the values rather than statistical confidence.

## JSON schema (version 1)

| Field | Description |
| --- | --- |
| `schema_version` | Schema version (currently 1). |
| `id`, `slug` | Numerical identifier and textual identifier matching the filename. Both must be unique across the catalogue. |
| `name`, `scientific_name` | Common and scientific names. |
| `provisional`, `identification_confirmed` | Profile validation and species identification flags. |
| `temperature` | Temperature thresholds (°C). |
| `soil_moisture` | Relative calibrated soil moisture thresholds (%). |
| `light` | Instantaneous illuminance thresholds (lux). |
| `daily_light` | Daily accumulated light exposure thresholds (lux·h). |
| `persistence` | Exposure durations used for alert evaluation. |
| `sources` | Botanical references grouped by environmental parameter. |

Each environmental parameter defines `critical_min`, `optimal_min`, `optimal_max` and `critical_max`. Each threshold consists of a value and a confidence code, for example:

```json
{"critical_min": {"value": 12, "confidence": "M"}}
```

| JSON confidence | Meaning | C++ representation |
| --- | --- | --- |
| `A` | High confidence, documented value | `DOCUMENTED` |
| `M` | Medium confidence, derived value | `ESTIMATED` |
| `B` | Low confidence, experimental estimation | `ESTIMATED` |
| `ND` | Unknown, represented as `null` | `UNKNOWN` |

Persistence durations use the same value/confidence structure. They are expressed in seconds, except `persistence.daily_light.below_optimal_days` and `above_optimal_days`, which are expressed in consecutive days and converted to seconds on loading. Tracking consecutive days is not implemented by the loader itself.

## Implementation and validation

- [`ProfileStore.h`](../TErraBuddy/src/include/ProfileStore.h) defines the public interface, `ProfileDuration`, `PersistenceLimits` and `BotanicalProfile`. The latter contains a core `PlantProfile`, extended daily light limits, temporal tolerances and botanical metadata.
- [`ProfileStore.cpp`](../TErraBuddy/src/ProfileStore.cpp) mounts LittleFS without automatic formatting and loads the requested profile into RAM through `ProfileStore::load()`, avoiding repeated filesystem reads during evaluation.
- [`ProfileCodec`](../TErraBuddy/src/ProfileCodec.cpp) provides shared decoding and validation for botanical definitions. The loading path validates schema, IDs, slugs, metadata, data types, ranges and threshold ordering; JSON files are limited to 16 KiB, and positive durations and their conversion are checked.
- Unknown numerical thresholds become `NAN`; unknown durations use `seconds = 0` and `known = false`. The output is updated only after the entire profile passes validation.
- The original M/B distinction, `sources` and `identification_confirmed` remain in JSON and are not preserved separately in the loaded C++ profile. Catalogue-wide ID uniqueness is a requirement, not a check performed by the individual profile loader.

## Uploading the catalogue to ESP32 flash

The JSON catalogue is stored in LittleFS independently of the firmware binary, alongside the production web assets. See the [deployment guide](DEPLOYMENT.md) for the complete installation procedure.

1. Install ArduinoJson 7 using the Arduino IDE Library Manager.
2. Download the [Arduino LittleFS Filesystem Uploader](https://github.com/earlephilhower/arduino-littlefs-upload/releases) `.vsix` extension, place it in `~/.arduinoIDE/plugins/` and restart Arduino IDE.
3. Ensure the sketch's [`data/plants/`](../TErraBuddy/data/plants/) directory contains the catalogue and `data/www/` contains the production frontend.
4. Connect the ESP32, select its serial port and close the Serial Monitor.
5. Open the command palette with `Ctrl + Shift + P` and select `Upload LittleFS to Pico/ESP8266/ESP32`.
6. The uploader builds and writes a filesystem image. Reopen the Serial Monitor and reset the ESP32.

The current setup uses 4 MB of flash and a LittleFS partition of approximately 1.375 MiB beginning at `0x290000`. These values are specific to the current partition configuration.

Export any experimental logs before uploading a new filesystem image, since the upload replaces the filesystem contents.

## Catalogue

The current application provides a fixed catalogue of ten built-in species and a custom-profile option. The catalogue is explicitly supported by both the firmware and the frontend; it is not dynamically populated from arbitrary JSON files found in LittleFS.

| Slug | Common name |
|---|---|
| `aloe` | Aloe |
| `boston_fern` | Boston fern |
| `jade` | Jade plant |
| `monstera` | Monstera |
| `peace_lily` | Peace lily |
| `philodendron` | Philodendron |
| `pothos` | Pothos |
| `rubber_plant` | Rubber plant |
| `snake_plant` | Snake plant |
| `spider_plant` | Spider plant |

## Profile selection and customisation

The local web interface allows users to browse the catalogue, select a species and personalise the plant name. Selecting a species provides access to its botanical information, environmental requirements and associated illustration. The application uses the active profile to interpret measurements rather than applying the same limits to every plant.

<p align="center">
  <img src="assets/UI_pics/personalization_1.png" alt="Plant customisation and species catalogue" width="48%" />
  <img src="assets/UI_pics/personalization_2.png" alt="Selected botanical profile and environmental requirements" width="48%" />
</p>

### Custom profiles

A custom profile can be created from an existing species or defined manually. Users can configure environmental thresholds and temporal tolerances without editing the firmware or uploading a new filesystem image. Template-based profiles retain unchanged numerical values and their confidence; modified numerical values are marked `B`, while unknown values are marked `ND`. A manually defined profile uses the same validation rules and GPSAM pipeline.

[`Catalogue`](../TErraBuddy/src/Catalogue.cpp) validates custom definitions, while [`ManagementApi`](../TErraBuddy/src/ManagementApi.cpp) handles configuration requests. The active custom profile is held in RAM under the slug `custom` and is not added as a permanent JSON file to LittleFS. Runtime species selection, custom definitions and the personalised name are volatile: rebooting restores the default profile and name.

Activating a different profile starts a new monitoring context, clearing incompatible history, daily exposure, states and alerts. Renaming a plant alone does not reset monitoring history. See [architecture](ARCHITECTURE.md#monitoring-contexts-and-persistence).

## Extending the built-in catalogue

For ordinary use, the custom-profile option is the simplest way to monitor a species outside the built-in catalogue. Permanently adding another illustrated species is a development task. The current fixed catalogue deliberately keeps supported species and their presentation explicit; adding a JSON file alone is insufficient.

1. **Botanical definition:** copy an existing profile into [`data/plants/`](../TErraBuddy/data/plants/), assign a unique nonzero ID (avoiding the custom-profile ID `65535`) and slug, and define the thresholds, tolerances, confidence codes and references. The filename must match the slug. Keep unsupported values as `null` with confidence `ND`.
2. **Firmware catalogue:** extend the supported slug list and any associated catalogue-size assumptions in [`Catalogue`](../TErraBuddy/src/Catalogue.cpp) and its header. The generic profile decoder and GPSAM algorithms do not need species-specific changes.
3. **Frontend:** update the relevant catalogue presentation, species mappings and care information in [`frontend/src/`](../frontend/src/). Review `js/manage.js` and `js/app.js` for species-specific content and assumptions; add the matching botanical illustration to `assets/icons.svg` if a dedicated illustration is desired, you should use the same structure from the other plants in the svg file.
4. **Development tools and tests:** update the mock server's supported species list, affected fixtures and catalogue assertions. Validate profile loading, selection, context reset and rendering.
5. **Deployment:** rebuild the production frontend (`npm run build` from `frontend/`), run the affected tests, compile and upload the firmware, and upload the updated LittleFS image.

The separation between botanical definitions and the generic evaluation model makes extending the catalogue possible without redesigning GPSAM. Fully dynamic discovery and presentation of arbitrary installed species is not supported by the current application.

## Nested schema and constraints

`temperature`, `soil_moisture`, `light` and `daily_light` each contain the four threshold objects listed above. `persistence.temperature`, `persistence.soil_moisture` and `persistence.light` each contain the same four keys, with positive integer seconds or unknown values. `persistence.daily_light` contains `below_optimal_days` and `above_optimal_days`. Each value object has `value` and `confidence`. Temperature must be finite; soil is 0–100; light and daily exposure are nonnegative. Known limits must be nondecreasing, with a critical boundary strictly outside its corresponding optimal boundary when both are defined. Slugs contain lowercase ASCII letters, digits and underscores, maximum 47 characters; names fit 48-byte buffers and scientific names 64-byte buffers including terminators. IDs are nonzero uint16 values. The loader does not validate the contents of `sources` or `identification_confirmed`. The JSON files are the authoritative configuration records and contain the individual scientific names, source references and threshold values. The `custom` runtime profile additionally carries custom-definition metadata and uses the reserved ID `65535`.