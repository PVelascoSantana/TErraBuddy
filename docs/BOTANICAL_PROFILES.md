# Botanical profiles

[Project README](../README.md) · [Documentation index](../README.md#documentation)

[`ProfileStore`](../TErraBuddy/src/ProfileStore.cpp) loads versioned JSON botanical profiles from LittleFS using ArduinoJson 7. The initial catalogue contains ten profiles under [`data/plants/`](../TErraBuddy/data/plants/), one file per species. Species can be added without modifying the firmware's profile loading or risk evaluation logic. The botanical profiles draw on specialist references included in each JSON file. Estimated thresholds and temporal tolerances still require experimental validation.

### JSON schema (version 1)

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

### Implementation and validation

- [`ProfileStore.h`](../TErraBuddy/src/include/ProfileStore.h) defines the public interface, `ProfileDuration`, `PersistenceLimits` and `BotanicalProfile`. The latter contains a core `PlantProfile`, extended daily light limits, temporal tolerances and botanical metadata.
- [`ProfileStore.cpp`](../TErraBuddy/src/ProfileStore.cpp) mounts LittleFS without automatic formatting and loads the requested profile into RAM through `ProfileStore::load()`, avoiding repeated filesystem reads during evaluation.
- The loader validates schema, IDs, slugs, metadata, data types, ranges and threshold ordering; JSON files are limited to 16 KiB, and positive durations and their conversion are checked.
- Unknown numerical thresholds become `NAN`; unknown durations use `seconds = 0` and `known = false`. The output is updated only after the entire profile passes validation.
- The original M/B distinction, `sources` and `identification_confirmed` remain in JSON and are not preserved separately in the loaded C++ profile. Catalogue-wide ID uniqueness is a requirement, not a check performed by the individual profile loader.

### Uploading the catalogue to ESP32 flash

The JSON catalogue is stored in LittleFS independently of the firmware.

1. Install ArduinoJson 7 using the Arduino IDE Library Manager.
2. Download the [Arduino LittleFS Filesystem Uploader](https://github.com/earlephilhower/arduino-littlefs-upload/releases) `.vsix` extension, place it in `~/.arduinoIDE/plugins/` and restart Arduino IDE.
3. Place the JSON files in the sketch's [`data/plants/`](../TErraBuddy/data/plants/) directory.
4. Connect the ESP32, select its serial port and close the Serial Monitor.
5. Open the command palette with `Ctrl + Shift + P` and select `Upload LittleFS to Pico/ESP8266/ESP32`.
6. The uploader builds and writes a filesystem image. Reopen the Serial Monitor and reset the ESP32.

The current setup uses 4 MB of flash and a LittleFS partition of approximately 1.375 MiB beginning at `0x290000`. These values are specific to the current partition configuration.

### Adding a species

Copy an existing profile, assign a unique nonzero ID and slug, rename the file to match the slug, define thresholds, temporal tolerances and references, and preserve unknown values as `null` with confidence `ND`. Upload the filesystem again after adding or modifying JSON files. No changes to the profile loader are required.

## Initial catalogue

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

## Nested schema and constraints

`temperature`, `soil_moisture`, `light` and `daily_light` each contain the four threshold objects listed above. `persistence.temperature`, `persistence.soil_moisture` and `persistence.light` each contain the same four keys, with positive integer seconds or unknown values. `persistence.daily_light` contains `below_optimal_days` and `above_optimal_days`. Each value object has `value` and `confidence`. Temperature must be finite; soil is 0–100; light and daily exposure are nonnegative. Known limits must be nondecreasing. Slugs contain lowercase ASCII letters, digits and underscores, maximum 47 characters; names fit 48-byte buffers and scientific names 64-byte buffers including terminators. IDs are nonzero uint16 values. The loader does not validate the contents of `sources` or `identification_confirmed`. The actual JSON files are the authoritative botanical references; their contents were not supplied for this restructuring, so individual scientific names, source URLs and threshold values are not reproduced here.
