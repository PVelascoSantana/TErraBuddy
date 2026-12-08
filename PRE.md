# TErraBuddy

[English](#english) | [Español](#español) | [Repository / Repositorio](#repository-structure--estructura-del-repositorio) | [CSV](#csv-column-order--orden-de-columnas-csv)

## English

### Overview

TErraBuddy is an ESP32-based plant monitoring project that evaluates environmental conditions, estimates plant stress risks and automatically prioritises alerts according to species-specific needs. The integrated backend is operational for experimental validation; the OLED currently provides diagnostics, while the final user interface and Telegram delivery remain pending.

### Software architecture

```mermaid
flowchart LR
  S[Sensors] --> R[Individual risk]
  P[Botanical profile] --> R
  S --> H[History and daily light]
  P --> H
  R --> C[Temporal and combined risk]
  H --> C
  H --> Q
  H --> A
  C --> Q[Dynamic priorities]
  Q --> M[Plant state]
  C --> A[Independent alerts]
  S --> L[Logging and persistence]
  H --> L
  M --> L
  A --> L
  L --> O[OLED diagnostics]
```

| Module | Responsibility |
| --- | --- |
| [`SensorManager`](TErraBuddy/src/SensorManager.cpp) | Sensor acquisition, calibration, filtering and validation. |
| [`ProfileStore`](TErraBuddy/src/ProfileStore.cpp) | Loading and validation of JSON botanical profiles from LittleFS. |
| [`HistoryManager`](TErraBuddy/src/HistoryManager.cpp) | Circular buffers, historical statistics, trends and continuous exposure durations. |
| [`DailyLightTracker`](TErraBuddy/src/HistoryManager.cpp) | Daily light integration and consecutive-day tracking (within [`HistoryManager`](TErraBuddy/src/HistoryManager.cpp) files). |
| [`TemporalEvaluator`](TErraBuddy/src/TemporalEvaluator.cpp) | Comparison of exposure durations against botanical tolerances. |
| [`RiskEvaluator`](TErraBuddy/src/RiskEvaluator.cpp) | Individual GPSAM risk assessment for each parameter (0–100). |
| [`CombinedRiskEvaluator`](TErraBuddy/src/CombinedRiskEvaluator.cpp) | Evaluation of environmental interactions and adjusted risk scores. |
| [`PriorityManager`](TErraBuddy/src/PriorityManager.cpp) | Dynamic ranking of environmental deviations by severity and temporal criteria. |
| [`StateManager`](TErraBuddy/src/StateManager.cpp) | Consolidation of plant states through hysteresis and transition confirmation. |
| [`AlertManager`](TErraBuddy/src/AlertManager.cpp) | Independent alert lifecycles and event generation. |
| [`StorageManager`](TErraBuddy/src/StorageManager.cpp) | Versioned NVS checkpoints and profile selection. |
| [`UtcLightTracker`](TErraBuddy/src/UtcLightTracker.cpp) | UTC-aligned daily light integration. |
| [`DataLogger`](TErraBuddy/src/DataLogger.cpp) | Autonomous LittleFS logs and serial export. |
| [`DiagnosticDisplay`](TErraBuddy/src/DiagnosticDisplay.cpp) | Temporary OLED hardware diagnostics. |
| [`TErraBuddy.ino`](TErraBuddy/TErraBuddy.ino) | Integrated 48-hour validation sketch. |

### Sensors and acquisition

[`SensorManager`](TErraBuddy/src/SensorManager.cpp) encapsulates hardware access and exposes the latest measurements through `getSnapshot()`. Three independent FreeRTOS tasks perform periodic acquisition using `vTaskDelayUntil()`.

| Sensor | Measurements | Sampling period |
| --- | --- | --- |
| SHT3X | Temperature (°C), relative air humidity (%) | 30 s |
| BH1750 | Illuminance (lux) | 30 s |
| Analog soil sensor | Calibrated relative moisture (%) | 300 s |

- The I2C mutex serialises bus access; the snapshot mutex protects reading and updating the shared snapshot. `getI2CMutex()` exposes the bus mutex for cooperating modules.
- Temperature and air humidity are acquired together and share a timestamp. Timestamps use `millis()` (milliseconds since boot). A snapshot contains the latest reading of each parameter, not necessarily simultaneous measurements.
- Soil moisture is calculated from the average of 16 ADC samples, mapped between the dry and wet calibration values and clamped to 0–100%. This is a relative calibrated index, not volumetric water content.
- Temperature, air humidity and light readings are validated. Soil readings are currently always marked valid.
- [`Config.h`](TErraBuddy/src/include/Config.h) centralises GPIO assignments, I2C addresses, sampling periods, soil calibration and FreeRTOS task settings.

### Botanical profiles

[`ProfileStore`](TErraBuddy/src/ProfileStore.cpp) loads versioned JSON botanical profiles from LittleFS using ArduinoJson 7. The initial catalogue contains ten profiles under [`data/plants/`](TErraBuddy/data/plants/), one file per species. Species can be added without modifying the firmware's profile loading or risk evaluation logic. The botanical profiles draw on specialist references included in each JSON file. Estimated thresholds and temporal tolerances still require experimental validation.

#### JSON schema (version 1)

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

#### Implementation and validation

- [`ProfileStore.h`](TErraBuddy/src/include/ProfileStore.h) defines the public interface, `ProfileDuration`, `PersistenceLimits` and `BotanicalProfile`. The latter contains a core `PlantProfile`, extended daily light limits, temporal tolerances and botanical metadata.
- [`ProfileStore.cpp`](TErraBuddy/src/ProfileStore.cpp) mounts LittleFS without automatic formatting and loads the requested profile into RAM through `ProfileStore::load()`, avoiding repeated filesystem reads during evaluation.
- The loader validates schema, IDs, slugs, metadata, data types, ranges and threshold ordering; JSON files are limited to 16 KiB, and positive durations and their conversion are checked.
- Unknown numerical thresholds become `NAN`; unknown durations use `seconds = 0` and `known = false`. The output is updated only after the entire profile passes validation.
- The original M/B distinction, `sources` and `identification_confirmed` remain in JSON and are not preserved separately in the loaded C++ profile. Catalogue-wide ID uniqueness is a requirement, not a check performed by the individual profile loader.

#### Uploading the catalogue to ESP32 flash

The JSON catalogue is stored in LittleFS independently of the firmware.

1. Install ArduinoJson 7 using the Arduino IDE Library Manager.
2. Download the [Arduino LittleFS Filesystem Uploader](https://github.com/earlephilhower/arduino-littlefs-upload/releases) `.vsix` extension, place it in `~/.arduinoIDE/plugins/` and restart Arduino IDE.
3. Place the JSON files in the sketch's [`data/plants/`](TErraBuddy/data/plants/) directory.
4. Connect the ESP32, select its serial port and close the Serial Monitor.
5. Open the command palette with `Ctrl + Shift + P` and select `Upload LittleFS to Pico/ESP8266/ESP32`.
6. The uploader builds and writes a filesystem image. Reopen the Serial Monitor and reset the ESP32.

The current setup uses 4 MB of flash and a LittleFS partition of approximately 1.375 MiB beginning at `0x290000`. These values are specific to the current partition configuration.

#### Adding a species

Copy an existing profile, assign a unique nonzero ID and slug, rename the file to match the slug, define thresholds, temporal tolerances and references, and preserve unknown values as `null` with confidence `ND`. Upload the filesystem again after adding or modifying JSON files. No changes to the profile loader are required.

### GPSAM: plant stress risk assessment

The **Generalized Plant Stress Assessment Model (GPSAM)** is a project-specific, parametric engineering heuristic, not an established scientific standard. It combines individual risk scores (0–100), exposure duration, historical trends, daily light exposure and environmental interactions. Priorities are determined automatically; users do not assign sensor weights. Scores estimate environmental risk, not measured physiological damage.

#### Instantaneous risk

[`RiskEvaluator`](TErraBuddy/src/RiskEvaluator.cpp) implements the first stage of GPSAM as a stateless, hardware-independent evaluator. It receives a `SensorReading` and species-specific `ParameterLimits`, and returns a `RiskAssessment` without maintaining history or accessing hardware.

For supported deviations outside the optimal interval, the model uses linear interpolation and extrapolation, capped at 100:

$$
R=\min\left(100,\frac{|x-O|}{|C-O|}\cdot80\right)
$$

Where $x$ is the measured value, $O$ is the corresponding optimal boundary, $C$ is the corresponding critical boundary, and $R$ is the risk score. Inside the optimal interval, the score is zero. At a critical boundary it is 80. The score is rounded to the nearest integer after saturation.

| Score | Risk level |
| --- | --- |
| 0–19 | `OPTIMAL` |
| 20–39 | `MILD` |
| 40–59 | `MODERATE` |
| 60–79 | `SEVERE` |
| 80–100 | `CRITICAL` |

- Temperature and soil moisture are evaluated in both deviation directions; instantaneous light is evaluated within or above its optimal interval. Air humidity and instantaneous light deficiency are excluded from numerical evaluation.
- Invalid or non-finite readings, missing optimal boundaries, or missing or inconsistent critical boundaries required for a deviation yield an invalid assessment with level `UNKNOWN`. A known deviation direction may still be retained. Critical boundaries are not required for an in-range reading.
- Confidence is `DOCUMENTED` only when both thresholds used for scoring (or both optimal boundaries for an in-range reading) are documented; otherwise a valid assessment is `ESTIMATED`.
- Consumers must check `valid` before interpreting `score`: an unknown assessment has a zero-initialised numerical field, not a meaningful zero-risk score. `OPTIMAL` as a severity category also includes small nonzero deviations.

#### Persistence and trends

GPSAM distinguishes transient deviations from persistent adverse conditions. Temporal persistence and historical trends remain separate from instantaneous risk scores.

[`HistoryManager`](TErraBuddy/src/HistoryManager.cpp) maintains a circular buffer of up to 16 valid samples for each of temperature, soil moisture and light. Continuous exposure counters are independent of buffer capacity. [`TemporalEvaluator`](TErraBuddy/src/TemporalEvaluator.cpp) compares exposure against species-specific tolerances. [`DailyLightTracker`](TErraBuddy/src/HistoryManager.cpp), defined in [`HistoryManager.h`](TErraBuddy/src/include/HistoryManager.h) and implemented in [`HistoryManager.cpp`](TErraBuddy/src/HistoryManager.cpp), integrates light exposure across explicitly opened and closed days.

##### Mathematical model

Temporal persistence is dimensionless:

$$P=\frac{t_{\mathrm{exposure}}}{t_{\mathrm{tolerance}}}$$

Both durations are expressed in seconds. When $P<1$ the tolerance has not been reached; $P=1$ indicates it has been reached; $P>1$ indicates it has been exceeded. `attentionDue` is true when $P\geq1$. Unknown tolerances leave persistence unknown; the instantaneous score is not modified. The applicable tolerance is selected using actual threshold boundaries, not rounded scores.

The arithmetic mean, minimum and maximum describe the current historical window:

$$\bar{x}=\frac{1}{N}\sum_{i=1}^{N}x_i$$

Here $N$ is the number of stored valid measurements. The trend uses the oldest and newest samples:

$$T=\frac{x_{\mathrm{last}}-x_{\mathrm{first}}}{(t_{\mathrm{last}}-t_{\mathrm{first}})/3600}$$

With timestamps expressed in seconds, the units are °C/h, percentage points/h or lux/h. The implementation uses millisecond timestamps and a conversion factor of 3,600,000. Positive trends indicate increasing values, negative trends decreasing values; biological significance depends on the thresholds and deviation. A trend requires at least two samples.

##### Historical storage and integrity

| Parameter | Sampling period | Window with 16 samples |
| --- | --- | --- |
| Temperature | 30 s | 7.5 min |
| Light | 30 s | 7.5 min |
| Soil moisture | 300 s | 75 min |

These windows assume uninterrupted sampling at the sampling periods (15 intervals). Exposure is accumulated only when both endpoints violate the same threshold. Optimal deviations use strict comparisons and critical exposure includes equality. Duplicate or non-forward timestamps are rejected; unsigned timestamp subtraction handles counter rollover within the supported half-range. Invalid readings and excessive gaps reset historical continuity. Unknown thresholds do not contribute to exposure counters.

#### Daily light exposure

[`UtcLightTracker`](TErraBuddy/src/UtcLightTracker.cpp) integrates light using UTC milliseconds from `gettimeofday()` after SNTP configuration (`pool.ntp.org`, `time.nist.gov`). The sketch estimates the acquisition UTC timestamp by subtracting the reading age from current UTC. `millis()` remains the reference for acquisition, exposure, hysteresis and alert timing. UTC is used for dated records and daily boundaries; instantaneous evaluation can continue without WiFi. UTC availability is determined by the clock range (2024-01-01 through UINT32_MAX epoch seconds), not by a direct SNTP status check.

Daily exposure uses the trapezoidal rule:

$$E=\sum_{i=1}^{N}\frac{L_{i-1}+L_i}{2}\frac{t_i-t_{i-1}}{3600}$$

Here timestamps are in seconds; the implementation divides millisecond intervals by 3,600,000. For a midnight boundary $b$, linear interpolation estimates the boundary illuminance:

$$L_b=L_a+(L_c-L_a)\frac{b-t_a}{t_c-t_a}$$

The two subintervals are integrated separately. Both monotonic and UTC gaps must be within the configured maximum (45 s for light), with a difference no greater than 2 s. Duplicate samples are rejected; backward time or jumps across more than one day reset integration. A valid day requires exactly 86,400,000 ms of coverage and known ordered optimal limits. Only the immediately preceding valid UTC day is available to daily assessment; incomplete days break consecutive-day evidence. Completed checkpoints are not overwritten by an older or equal day. Partial integration is not restored.

Complete days are compared with the profile’s optimal daily limits. Consecutive deficient or excessive days are counted and converted to seconds for persistence assessment, without assigning a fabricated instantaneous score.

#### Combined risks

[`CombinedRiskEvaluator`](TErraBuddy/src/CombinedRiskEvaluator.cpp) extends GPSAM with a stateless, hardware- and species-independent interaction model. It consumes three `TemporalAssessment` objects (temperature, soil moisture and instantaneous light) and returns a `CombinedAssessment` containing adjusted risks and three interaction results.

| Interaction | Temperature | Other parameter |
| --- | --- | --- |
| `DEHYDRATION` | Above optimal | Soil moisture below optimal |
| `HEAT_LIGHT_STRESS` | Above optimal | Light above optimal |
| `ROOT_STRESS` | Below optimal | Soil moisture above optimal |

##### Mathematical model

A rule is active only if both individual instantaneous assessments are valid, their deviation directions match the rule and both original scores are at least 20. The bonus is:

$$\Delta R=\operatorname{round}\left(\min(20,0.25\cdot\min(R_A,R_B))\right)$$

Here $R_A$ and $R_B$ are the original instantaneous risk scores. The adjusted risk for parameter $i$ is:

$$R'_i=\min\left(100,R_i+\max(\{0\}\cup\{\Delta R_{i,j}:j\text{ active}\})\right)$$

Only the largest applicable bonus is used; bonuses do not accumulate. Without an active rule, the bonus is zero. For example, scores of 60 and 40 yield a bonus of 10 and adjusted scores of 70 and 50. Adjusted severity is classified using `RiskEvaluator::classify()`.

Adjusted assessments retain exposure, persistence and trend. Interactions are marked `ESTIMATED`; invalid risks cannot activate rules. Daily light assessments are not substitutes for instantaneous light inputs.

#### Dynamic prioritisation

[`PriorityManager`](TErraBuddy/src/PriorityManager.cpp) ranks environmental deviations from the individual, temporal and combined GPSAM assessments. It accepts a `CombinedAssessment` and an optional latest valid daily light `TemporalAssessment`, returning a `PriorityAssessment` with up to four entries ordered by decreasing priority. The module is stateless, hardware- and species-independent and uses fixed-size arrays and insertion sort without dynamic allocation.

##### Priority groups and ordering

| Priority group | Eligibility |
| --- | --- |
| Highest | Quantified deviations with adjusted scores of 20–100. |
| Intermediate | Unquantified deviations with a known tolerance that has been reached or exceeded. |
| Lowest | Quantified deviations with adjusted scores of 0–19. |

Within each group, conditions are compared lexicographically: higher adjusted score (when both are quantified), attention due, known temporal information, shorter remaining tolerance, shorter total tolerance, higher relative persistence, and an unfavourable trend. Remaining ties are resolved by soil moisture, temperature and light, then instantaneous before daily light for the same parameter. There are no user-defined weights or fixed sensor precedence except for tie-breaking.

##### Mathematical model

Remaining tolerance time, in seconds:

$$U_i=\max(0,t_{\mathrm{tolerance}}-t_{\mathrm{exposure}})$$

Lower values indicate higher urgency. The total tolerance duration is used as a provisional proxy for potential damage speed. Relative persistence is:

$$P_i=\frac{t_{\mathrm{exposure}}}{t_{\mathrm{tolerance}}}$$

Higher values indicate greater persistence. The comparator calculates ratios from the original durations using double precision. An instantaneous trend is unfavourable when a below-optimal measurement decreases or an above-optimal measurement increases.

The first entry is the dominant condition; its severity may be unknown. Conditions without a directional deviation are excluded. Persistent daily light deviations can qualify without a numerical score.

#### Plant state and hysteresis

[`StateManager`](TErraBuddy/src/StateManager.cpp) is a stateful, hardware-, species- and frontend-independent module that converts ranked GPSAM conditions into stable plant states. It receives a `PriorityAssessment`, a monotonic millisecond timestamp and caller-supplied coverage and nighttime flags. `StateAssessment` returns the consolidated state, pending candidate, transition-pending flag, change flag, coverage indicator and current state activation timestamp (`sinceMs`).

##### State mapping and stabilisation

| Condition | State |
| --- | --- |
| Low / high temperature | `COLD` / `HOT` |
| Dry / excessively wet soil | `THIRSTY` / `OVERWATERED` |
| Daily light deficiency / excess light | `LOW_LIGHT` / `EXCESS_LIGHT` |
| No eligible adverse condition, adequate coverage | `HAPPY` or `SLEEPING` at night |
| No eligible adverse condition, inadequate coverage | `UNKNOWN` |

| Parameter | Value |
| --- | --- |
| Entry threshold | 20 (inclusive) |
| Retention threshold | 10 (exclusive) |
| Minimum switching margin | 10 |
| Transition confirmation | 60,000 ms |
| Critical threshold | 80 (inclusive) |

An adverse condition qualifies for entry when its valid adjusted score is at least 20 or `attentionDue` is true. An incumbent condition remains eligible while its valid score exceeds 10 or its temporal tolerance remains reached. The highest-ranked eligible candidate is selected; an eligible incumbent may prevent a switch. When both competing risks are quantified and the critical override does not apply, switching requires:

$$R'_{\mathrm{candidate}}-R'_{\mathrm{current}}\geq10$$

Unquantified overdue conditions use the existing priority ordering without a fabricated score or numerical switching margin. Normally the selected target state must remain selected for:

$$t_{\mathrm{now}}-t_{\mathrm{pending}}\geq60000\ \mathrm{ms}$$

A different target restarts confirmation; selection of the current state cancels it. A transition to `UNKNOWN` is immediate, as is a selected critical candidate when no critical eligible incumbent exists. Unsigned timestamp subtraction accommodates millisecond counter rollover. Confirmation tracks the target state, not the identity of a particular risk entry. Recovery and ordinary day/night transitions also require confirmation.

Inadequate coverage does not automatically override an eligible adverse condition. Nighttime only selects the default healthy state; it does not suppress adverse conditions. The caller must supply fresh assessments and reliable flags. `reset()` restores the initial unknown state.

#### Alert management

[`AlertManager`](TErraBuddy/src/AlertManager.cpp) tracks seven environmental conditions independently: cold, heat, dry soil, wet soil, instantaneous excess light, daily light deficiency and daily light excess. Unlike [`StateManager`](TErraBuddy/src/StateManager.cpp), it does not restrict its evaluation to the dominant condition. It consumes a `CombinedAssessment`, a monotonic millisecond timestamp and an optional daily `TemporalAssessment`, returning an `AlertBatch` with up to seven events. It is stateful, hardware-independent and species-independent, and does not implement notification delivery.

##### Alert lifecycle

| Event | Meaning |
| --- | --- |
| `OPENED` | A new condition meets the activation criteria. |
| `ESCALATED` | A known severity band of at least 2 exceeds the highest previously reported band. |
| `REMINDER` | An unresolved condition qualifies for a repeated notice. |
| `RESOLVED` | Recovery has been confirmed. |

An alert opens for a matching deviation when either the adjusted risk is known and critical, or a known positive temporal tolerance has been reached:

$$R'_i\geq80\quad\text{or}\quad P_i\geq1$$

Temporal activation additionally requires `persistenceKnown`, `attentionDue`, and a non-unknown tolerance confidence. Unknown severity is not assigned a fabricated score: `scoreKnown` distinguishes an unavailable score from a genuine zero. `dataKnown` indicates that the expected parameter and deviation direction are available, not necessarily that severity is quantified.

Severity bands are 1 (0–19), 2 (20–39), 3 (40–59), 4 (60–79) and 5 (80–100); band 0 denotes unknown severity. Escalation takes precedence over reminders and the highest notified band is retained until resolution. A reminder is eligible when an active, non-recovering condition has a known score or overdue tolerance and:

$$t_{\mathrm{now}}-t_{\mathrm{lastNotice}}\geq21600000\ \mathrm{ms}$$

Every emitted event updates the notice timestamp. The six-hour interval is measured from event generation, not successful delivery.

Recovery becomes eligible when the known deviation no longer matches the alert direction, or its known adjusted score is at most 10 and its tolerance is not overdue. Recovery must remain eligible across updates for:

$$t_{\mathrm{now}}-t_{\mathrm{recovery}}\geq60000\ \mathrm{ms}$$

Missing or unknown deviation data cancels recovery confirmation without closing the alert or generating a reminder. Matching unquantified, non-overdue deviations cannot confirm recovery, escalation or reminders. Unsigned timestamp subtraction supports millisecond counter rollover. The caller must supply fresh assessments, mark missing instantaneous deviations as `UNKNOWN`, and pass `nullptr` for missing or stale daily data.

### Backend integration

[`TErraBuddy.ino`](TErraBuddy/TErraBuddy.ino) loads the profile and checkpoint, starts optional WiFi/SNTP, sensor tasks and diagnostics, then evaluates fresh readings through history, instantaneous and temporal risks, daily light, combined risk, priorities, states and alerts. It logs and persists results. The loop delays 1000 ms, so diagnostic refresh is approximate. Coverage requires valid quantified temperature and soil risk, valid light with a quantified or below-optimal assessment, and an available previous valid daily assessment. Night is passed as `false`; automatic night detection is not implemented.

### Data persistence

[`StorageManager`](TErraBuddy/src/StorageManager.cpp) uses ESP32 NVS through `Preferences` (default namespace `terrabuddy`). The `profile` key stores the selected slug; `checkpoint` stores a 624-byte version-1 binary record with magic `0x54425231`, a profile-content hash, CRC32, 24 hourly records, the latest daily checkpoint and packed alert state. Each hourly record is 24 bytes and contains Unix epoch seconds (0 if unavailable), validity mask and four measurements; each daily checkpoint is 20 bytes. The ring overwrites the oldest hourly record when full. Records are sampled hourly relative to boot, not at UTC hour boundaries.

The sketch hashes the selected JSON contents using 32-bit FNV-1a (zero mapped to one). Loading rejects incompatible schema, profile hash, size, CRC or invalid checkpoint metadata. CRC32 uses reflected polynomial `0xEDB88320` over bytes preceding the CRC field; it detects corruption, not authenticity. The selected slug is stored separately without this CRC. Dirty checkpoints are saved with at least 5 seconds between attempts; failed writes are retried. NVS initialisation failure allows RAM-only operation.

`AlertManager::checkpoint()` packs seven four-bit values into a `uint32_t`: 0 = inactive, 1–6 = active with highest notified band plus one. `restore(packed, nowMs)` validates the encoding and restores active conditions and bands. Alert age and reminder timing restart at reboot; recovery confirmation, recent trends, continuous exposure and pending state transitions are not restored. The system does not assume conditions during downtime.

### Experimental logging

[`DataLogger`](TErraBuddy/src/DataLogger.cpp) is accessed only from the main loop, after LittleFS is mounted. `/logs/monitoring.csv` (1024 KiB) and `/logs/events.txt` (96 KiB) are append-only until explicitly cleared; at least 64 KiB of free filesystem space is reserved by the write guard. Each write is flushed and closed; this reduces but does not eliminate power-loss risk. Limits and write failures block the affected stream; existing records are not rotated. `active()` means enabled and ready, not necessarily writable. Logging starts immediately on the first running loop and then every 60 s. Events include boot, profile, health changes, completed days, alerts, state transitions and selected errors.

| Serial command | Effect |
| --- | --- |
| `LOG_INFO` | Reports enabled status, file sizes, filesystem usage and blocked flags. |
| `LOG_DUMP` | Stops logging and exports both files with framing markers. |
| `LOG_STOP` | Stops logging. |
| `LOG_START` | Reinitialises logging and clears blocked flags; does not erase files. |
| `LOG_CLEAR` | Deletes both logs and, on success, starts logging again with a new CSV header. |

#### CSV schema (47 fields)

See the [shared CSV schema](#csv-column-order--orden-de-columnas-csv). `boot` is a hexadecimal random boot identifier; `utc_s=0` means unavailable. Validity mask bits 0–3 correspond to temperature, humidity, soil and light. Ages are milliseconds; invalid readings use `nan`, unknown risk scores and absent dominant fields use `-1`. The `t_`, `s_`, `l_` groups contain instantaneous/adjusted scores, exposure seconds, persistence ratio, trend per hour and attention flag. Interactions bits 0–2 denote dehydration, heat/light stress and root stress. State and dominant fields use C++ enum ordinals; `alert_bits` is the packed checkpoint, not a seven-bit mask. UTC day fields are days since Unix epoch; `completed_valid` denotes availability of the previous valid day, not merely the stored checkpoint flag. Unknown persistence, trends and unavailable light integrals may be `nan`; unavailable consecutive-day counts are zero.

### Diagnostic OLED

[`DiagnosticDisplay`](TErraBuddy/src/DiagnosticDisplay.cpp) uses U8g2 with `U8G2_SH1107_SEEED_128X128_F_HW_I2C`, rotation `U8G2_R0` and address `0x3C` (shifted for U8g2). It displays four sensor readings, WiFi, UTC, LittleFS, NVS, logger health and uptime. Sensor statuses are `OK`, `WAIT`, `ERR`, `STALE`, `OFF`; freshness is limited to 1.5 times the sampling period. Buffer rendering occurs outside the shared I2C mutex; transfer uses a 100 ms lock timeout. The ADC asterisk warns that a valid reading does not establish physical probe presence. NVS status reflects initialisation, not every save result. The interface is temporary, not the final frontend.

### Setup and operation

Arduino IDE with ESP32 board support; ArduinoJson 7, Adafruit SHT31, BH1750 and U8g2 libraries; ESP32 core facilities Wire, FreeRTOS, LittleFS, Preferences, WiFi and SNTP. Python 3 and PySerial are required for host extraction (`python -m pip install pyserial`, preferably in a virtual environment).

1. Configure the ESP32 board/partition and upload the botanical LittleFS image as described in the catalogue upload instructions. **Export existing logs before uploading a new filesystem image.**
2. Configure `PROFILE_OVERRIDE` (empty uses stored selection; default fallback `boston_fern`), `SOIL_READY`, and optional WiFi credentials in the sketch. Do not commit real credentials to GitHub. Connect and calibrate the probe before enabling it.
3. Upload the firmware, open serial at 115200 baud and verify diagnostic status. For a new experiment only, issue `LOG_CLEAR` (destructive). Power the board independently if desired.
4. After the experiment, close the serial monitor and run `python extract_logs.py /dev/ttyUSB0 --out validation48h`.

The extractor stops logging, obtains file sizes and reads exact byte counts between framing markers. It refuses to overwrite output files, retains `.part` on incomplete transfer and does not erase device logs. Opening serial may reset the board; logging remains stopped after export until restarted or rebooted.

### Testing and validation

A 48-hour autonomous trial with the Boston fern reference plant, powered by a USB charger, has been initiated. Initial diagnostics, UTC availability and cleared logs were reported. Approximately 2,880 periodic records are expected, subject to uptime, scheduling and storage limits.

| Verification | Reported result |
| --- | --- |
| Priority management | 18/18 desktop C++11 tests passed |
| State machine | 20/20 desktop C++11 tests passed |
| Alerts | 18/18 desktop C++11 tests passed |
| Persistence and UTC light | All tests reportedly passed on ESP32; individual results not supplied |
| 48-hour autonomous trial | Results pending; no monitoring files analysed |

**Current limitations:** botanical thresholds, soil calibration (10-bit ADC dry/wet references 1023/365), GPSAM coefficients and timing rules remain provisional. Physical ADC probe disconnection cannot be reliably detected; air humidity is monitored but excluded from risk scoring. Automatic night detection, final frontend and notification delivery remain pending. A 48-hour trial cannot establish three consecutive complete deficient days or scientifically validate physiological stress. Software tests do not constitute biological validation.

#### Test suite

The [test directory](TErraBuddy/test/README.md) contains 14 independent Arduino sketches covering hardware diagnostics, Steps 1–10 and integration of Steps 1–5. Each sketch must be compiled separately.

| Sketch | Scope |
| --- | --- |
| [`Hardware_AllSensorsOLED`](TErraBuddy/test/Hardware_AllSensorsOLED/Hardware_AllSensorsOLED.ino) | Joint sensor and OLED diagnostics |
| [`Hardware_I2CScanner`](TErraBuddy/test/Hardware_I2CScanner/Hardware_I2CScanner.ino) | I2C bus discovery |
| [`Hardware_SoilCalibration`](TErraBuddy/test/Hardware_SoilCalibration/Hardware_SoilCalibration.ino) | Raw 10-bit ADC calibration |
| [`Step01_Types`](TErraBuddy/test/Step01_Types/Step01_Types.ino) | Data model |
| [`Step02_Sensors`](TErraBuddy/test/Step02_Sensors/Step02_Sensors.ino) | FreeRTOS acquisition |
| [`Step03_ProfileStore`](TErraBuddy/test/Step03_ProfileStore/Step03_ProfileStore.ino) | JSON profile loading |
| [`Step04_InstantRisk`](TErraBuddy/test/Step04_InstantRisk/Step04_InstantRisk.ino) | 14 instantaneous risk checks |
| [`Step05_Temporal`](TErraBuddy/test/Step05_Temporal/Step05_Temporal.ino) | 13 historical and temporal checks |
| [`Integration_01_05`](TErraBuddy/test/Integration_01_05/Integration_01_05.ino) | 17 integration checks and live monitoring |
| [`Step06_CombinedRisk`](TErraBuddy/test/Step06_CombinedRisk/Step06_CombinedRisk.ino) | 12 combined risk checks |
| [`Step07_Priority`](TErraBuddy/test/Step07_Priority/Step07_Priority.ino) | 18 priority checks |
| [`Step08_State`](TErraBuddy/test/Step08_State/Step08_State.ino) | 20 state machine checks |
| [`Step09_Alerts`](TErraBuddy/test/Step09_Alerts/Step09_Alerts.ino) | 18 alert checks |
| [`Step10_Storage`](TErraBuddy/test/Step10_Storage/Step10_Storage.ino) | 15 persistence and UTC light checks |

##### Running tests

From the firmware directory ([`TErraBuddy/`](TErraBuddy/)):

```bash
python test/prepare_test.py Step07_Priority
```

The helper copies [`src/`](TErraBuddy/src/) and [`data/`](TErraBuddy/data/) into a temporary sketch directory and adjusts local include paths without changing the production sketch. Open the printed `.ino` path in Arduino IDE, select the ESP32 board, compile and upload. Use the existing firmware libraries and a serial monitor at 115200 baud. Profile-based tests require botanical files already uploaded to LittleFS. Step 10 uses the `tb_test` NVS namespace.

**Do not upload test firmware or a LittleFS image during the 48-hour experiment.** Firmware upload interrupts monitoring and filesystem upload may erase experimental logs. Restore the production firmware after testing.

The suite combines original and AI-reconstructed tests. Counts describe included checks, not newly confirmed passes. Compilation of the complete suite against the current firmware has not been reverified.

### Development methodology

TErraBuddy combines **AI-assisted software development**, a **multi-agent workflow** and principles of **Spec-Driven Development (SDD)**.

AI-assisted software development integrates artificial intelligence into the software engineering process while maintaining active human participation in technical decisions and implementation.

Spec-Driven Development establishes requirements, expected behaviour and module responsibilities before implementation, providing a common reference for both the developer and AI agents.

#### Agent roles

| Role | Responsibility |
| --- | --- |
| Human developer | Architecture, technical decisions and collaborative programming. |
| Programming agent | Backend design and implementation in collaboration with the human developer. Test creation, review and integration verification. |
| Documentation agent | Source code documentation and README maintenance. |
| Plant expert agent | Plant requirements, biological monitoring criteria and mathematical specification of GPSAM. |
| Research agent | Information gathering and research support. |
| Frontend agent | User interface and Telegram bot development. |

#### Development workflow

The development approach is organised around the following stages:

1. Define functional requirements and plant monitoring criteria.
2. Specify the responsibilities and expected behaviour of each software module.
3. Implement the software collaboratively with the programming agent.
4. Review and test the implementation against its specifications.
5. Document the modules and update the project documentation as development progresses.

#### AI-generated testing infrastructure

The entire [`TErraBuddy/test/`](TErraBuddy/test/) directory, including all test sketches, the [`prepare_test.py`](TErraBuddy/test/prepare_test.py) helper and its dedicated README, was generated entirely by AI by the programming agent.

### Data model

The backend defines its core data types independently of hardware drivers and Arduino-specific libraries. It uses strongly typed enumerations, fixed-size data structures, explicit validity flags and confidence levels (`UNKNOWN`, `ESTIMATED`, `DOCUMENTED`).

| Data types | Purpose |
| --- | --- |
| `SensorReading`, `SensorSnapshot` | Individual measurements and snapshots of the four monitored parameters. |
| `Threshold`, `ParameterLimits`, `PlantProfile` | Species-specific optimal and critical limits, threshold confidence and daily light requirements. |
| `ParameterHistory`, `DailyLightExposure` | Historical statistics, trends, exposure durations and accumulated daily light in lux-hours. |
| `RiskAssessment` | Individual risk score, severity, deviation, urgency, damage speed, exposure duration, trend and confidence. |
| `PlantStatus` | Global plant state, three individual risk assessments, dominant risk and night indicator. |

---

## Español

### Descripción general

TErraBuddy es un proyecto de monitorización de plantas basado en ESP32 que evalúa las condiciones ambientales, estima los riesgos de estrés vegetal y prioriza automáticamente las alertas según las necesidades de cada especie. El backend integrado está operativo para su validación experimental; la pantalla OLED proporciona actualmente información de diagnóstico, mientras que la interfaz final y el envío por Telegram siguen pendientes.

### Arquitectura del software

```mermaid
flowchart LR
  S[Sensores] --> R[Riesgo individual]
  P[Perfil botánico] --> R
  S --> H[Historial y luz diaria]
  P --> H
  R --> C[Riesgo temporal y combinado]
  H --> C
  H --> Q
  H --> A
  C --> Q[Prioridades dinámicas]
  Q --> M[Estado de la planta]
  C --> A[Alertas independientes]
  S --> L[Registro y persistencia]
  H --> L
  M --> L
  A --> L
  L --> O[Diagnóstico OLED]
```

| Módulo | Responsabilidad |
| --- | --- |
| [`SensorManager`](TErraBuddy/src/SensorManager.cpp) | Lectura, calibración, filtrado y validación de sensores. |
| [`ProfileStore`](TErraBuddy/src/ProfileStore.cpp) | Carga y validación de perfiles botánicos JSON desde LittleFS. |
| [`HistoryManager`](TErraBuddy/src/HistoryManager.cpp) | Buffers circulares, estadísticas históricas, tendencias y tiempos de exposición continua. |
| [`DailyLightTracker`](TErraBuddy/src/HistoryManager.cpp) | Integración lumínica diaria y seguimiento de días consecutivos (en los archivos de [`HistoryManager`](TErraBuddy/src/HistoryManager.cpp)). |
| [`TemporalEvaluator`](TErraBuddy/src/TemporalEvaluator.cpp) | Comparación de tiempos de exposición con las tolerancias botánicas. |
| [`RiskEvaluator`](TErraBuddy/src/RiskEvaluator.cpp) | Cálculo del riesgo individual GPSAM de cada parámetro (0–100). |
| [`CombinedRiskEvaluator`](TErraBuddy/src/CombinedRiskEvaluator.cpp) | Evaluación de interacciones ambientales y puntuaciones de riesgo ajustadas. |
| [`PriorityManager`](TErraBuddy/src/PriorityManager.cpp) | Ordenación dinámica de desviaciones ambientales según gravedad y criterios temporales. |
| [`StateManager`](TErraBuddy/src/StateManager.cpp) | Consolidación de estados de la planta mediante histéresis y confirmación de transiciones. |
| [`AlertManager`](TErraBuddy/src/AlertManager.cpp) | Gestión independiente del ciclo de vida de las alertas y generación de eventos. |
| [`StorageManager`](TErraBuddy/src/StorageManager.cpp) | Persistencia versionada NVS y selección de perfil. |
| [`UtcLightTracker`](TErraBuddy/src/UtcLightTracker.cpp) | Integración lumínica diaria UTC. |
| [`DataLogger`](TErraBuddy/src/DataLogger.cpp) | Registro autónomo LittleFS y exportación serie. |
| [`DiagnosticDisplay`](TErraBuddy/src/DiagnosticDisplay.cpp) | Diagnóstico temporal OLED (para pruebas). |
| [`TErraBuddy.ino`](TErraBuddy/TErraBuddy.ino) | Sketch integrado de validación de 48 horas. |

### Sensores y adquisición

[`SensorManager`](TErraBuddy/src/SensorManager.cpp) encapsula el acceso al hardware y proporciona las últimas mediciones mediante `getSnapshot()`. Tres tareas independientes de FreeRTOS realizan la adquisición periódica mediante `vTaskDelayUntil()`.

| Sensor | Mediciones | Periodo de muestreo |
| --- | --- | --- |
| SHT3X | Temperatura (°C), humedad relativa ambiental (%) | 30 s |
| BH1750 | Luminosidad (lux) | 30 s |
| Sensor analógico de suelo | Humedad relativa del sustrato (calibrada) (%) | 300 s |

- Un mutex serializa el acceso al bus I2C y otro protege las lecturas y actualizaciones del conjunto de mediciones. `getI2CMutex()` permite compartir el mutex del bus con otros módulos que respeten este mecanismo.
- La temperatura y la humedad ambiental se adquieren conjuntamente y comparten marca temporal. Las marcas temporales utilizan `millis()` (milisegundos desde el arranque). El conjunto contiene la última lectura de cada parámetro, no necesariamente simultánea.
- La humedad del sustrato se calcula promediando 16 muestras del ADC, convirtiendo el resultado según los valores de calibración seco y húmedo (definidas en [`Config.h`](TErraBuddy/src/include/Config.h)) y limitándolo al intervalo 0–100 %. Es un índice relativo calibrado, y se deben obtener los valores probando el sensor en sustrato seco y en sustrato muy húmedo (representando esto el 100%)
- Se validan las lecturas de temperatura, humedad ambiental y luz. Las lecturas del suelo se marcan siempre como válidas en esta versión.
- [`Config.h`](TErraBuddy/src/include/Config.h) centraliza los pines GPIO, direcciones I2C, periodos de muestreo, calibración del suelo y configuración de las tareas FreeRTOS.

### Perfiles botánicos

[`ProfileStore`](TErraBuddy/src/ProfileStore.cpp) carga perfiles botánicos JSON versionados desde LittleFS mediante ArduinoJson 7. El catálogo inicial contiene diez perfiles en [`data/plants/`](TErraBuddy/data/plants/), con un archivo por especie. Se pueden añadir especies sin modificar la lógica de carga de perfiles ni de evaluación de riesgos del firmware.  

Los perfiles botánicos se apoyan en fuentes especializadas consultables en cada JSON. Los umbrales estimados y las tolerancias temporales siguen pendientes de validación experimental.

#### Esquema JSON (versión 1)

| Campo | Descripción |
| --- | --- |
| `schema_version` | Versión del esquema (actualmente 1). |
| `id`, `slug` | Identificador numérico y textual coincidente con el nombre del archivo. Ambos deben ser únicos en el catálogo. |
| `name`, `scientific_name` | Nombre común y científico. |
| `provisional`, `identification_confirmed` | Indicadores de validación del perfil y confirmación de la especie. |
| `temperature` | Umbrales de temperatura (°C). |
| `soil_moisture` | Umbrales de humedad relativa calibrada del sustrato (%). |
| `light` | Umbrales instantáneos de iluminancia (lux). |
| `daily_light` | Umbrales de exposición diaria acumulada a la luz (lux·h). |
| `persistence` | Duraciones de exposición utilizadas para evaluar alertas. |
| `sources` | Referencias botánicas agrupadas por parámetro ambiental. |

Cada parámetro ambiental define `critical_min`, `optimal_min`, `optimal_max` y `critical_max`. Cada umbral contiene un valor y un código de confianza, por ejemplo:

```json
{"critical_min": {"value": 12, "confidence": "M"}}
```

| Confianza JSON | Significado | Representación en C++ |
| --- | --- | --- |
| `A` | Confianza alta, valor documentado | `DOCUMENTED` |
| `M` | Confianza media, valor derivado | `ESTIMATED` |
| `B` | Confianza baja, estimación experimental | `ESTIMATED` |
| `ND` | Desconocido, representado como `null` | `UNKNOWN` |

Las duraciones de persistencia utilizan la misma estructura de valor y confianza. Se expresan en segundos, excepto `persistence.daily_light.below_optimal_days` y `above_optimal_days`, expresadas en días consecutivos y convertidas a segundos durante la carga. El cargador no implementa por sí mismo el seguimiento de días consecutivos.

#### Implementación y validación

- [`ProfileStore.h`](TErraBuddy/src/include/ProfileStore.h) define la interfaz pública, `ProfileDuration`, `PersistenceLimits` y `BotanicalProfile`. Esta última contiene un `PlantProfile`, límites ampliados de luz diaria, tolerancias temporales y metadatos botánicos.
- [`ProfileStore.cpp`](TErraBuddy/src/ProfileStore.cpp) monta LittleFS sin formateo automático y carga el perfil solicitado en RAM mediante `ProfileStore::load()`, evitando accesos repetidos al sistema de archivos durante la evaluación.
- El cargador valida el esquema, identificadores, slugs, metadatos, tipos, rangos y orden de los umbrales; limita los JSON a 16 KiB y comprueba las duraciones positivas y su conversión.
- Los umbrales numéricos desconocidos se representan como `NAN`; las duraciones desconocidas utilizan `seconds = 0` y `known = false`. El perfil de salida solo se actualiza tras superar toda la validación.
- La distinción original entre M y B, `sources` e `identification_confirmed` permanecen en el JSON y no se conservan de forma diferenciada en el perfil C++ cargado. La unicidad de identificadores en todo el catálogo es un requisito, no una comprobación realizada por el cargador individual.

#### Carga del catálogo en la memoria flash del ESP32

El catálogo JSON se almacena en LittleFS independientemente del firmware.

1. Instalar ArduinoJson 7 mediante el gestor de bibliotecas de Arduino IDE.
2. Descargar la extensión `.vsix` de [Arduino LittleFS Filesystem Uploader](https://github.com/earlephilhower/arduino-littlefs-upload/releases), colocarla en `~/.arduinoIDE/plugins/` y reiniciar Arduino IDE.
3. Colocar los JSON en el directorio [`data/plants/`](TErraBuddy/data/plants/) del sketch.
4. Conectar el ESP32, seleccionar su puerto serie y cerrar el monitor serie.
5. Abrir la paleta de comandos con `Ctrl + Shift + P` y seleccionar `Upload LittleFS to Pico/ESP8266/ESP32`.
6. La herramienta genera y escribe una imagen del sistema de archivos. Volver a abrir el monitor serie y reiniciar el ESP32.

La configuración actual utiliza 4 MB de flash y una partición LittleFS de aproximadamente 1,375 MiB que comienza en `0x290000`. Estos valores dependen de la configuración de particiones actual.

#### Añadir una especie

Copiar un perfil existente, asignar un ID distinto de cero y un slug únicos, renombrar el archivo para que coincida con el slug, definir los umbrales, las tolerancias temporales y las referencias, y conservar los valores desconocidos como `null` con confianza `ND`. Volver a cargar el sistema de archivos tras añadir o modificar los JSON. No se requieren cambios en el cargador de perfiles.

### GPSAM: evaluación del riesgo vegetal

El **Generalized Plant Stress Assessment Model (GPSAM)**, o modelo generalizado de evaluación del estrés vegetal, es una heurística paramétrica de ingeniería propia del proyecto, no un estándar científico establecido. Combina puntuaciones individuales de riesgo (0–100), duración de la exposición, tendencias históricas, exposición lumínica diaria e interacciones ambientales. Las prioridades se determinan automáticamente, sin que el usuario tenga que asignar pesos a los sensores. Las puntuaciones estiman riesgo ambiental, no daño fisiológico medido.

#### Riesgo instantáneo

[`RiskEvaluator`](TErraBuddy/src/RiskEvaluator.cpp) implementa la primera etapa de GPSAM como un evaluador sin estado e independiente del hardware. Recibe una estructura `SensorReading` y los límites `ParameterLimits` de la especie, y devuelve un `RiskAssessment` sin mantener un historial ni acceder al hardware.

Para las desviaciones admitidas fuera del intervalo óptimo, el modelo utiliza interpolación y extrapolación lineales, con un máximo de 100:

$$
R=\min\left(100,\frac{|x-O|}{|C-O|}\cdot80\right)
$$

Donde $x$ es el valor medido, $O$ es el límite óptimo correspondiente, $C$ es el límite crítico correspondiente y $R$ es la puntuación de riesgo. Dentro del intervalo óptimo, la puntuación es cero. En el límite crítico es 80. La puntuación se redondea al entero más próximo tras aplicar el límite máximo.

| Puntuación | Nivel de riesgo |
| --- | --- |
| 0–19 | `OPTIMAL` (óptimo) |
| 20–39 | `MILD` (leve) |
| 40–59 | `MODERATE` (moderado) |
| 60–79 | `SEVERE` (grave) |
| 80–100 | `CRITICAL` (crítico) |

- La temperatura y la humedad del sustrato se evalúan en ambas direcciones; la luz instantánea se evalúa dentro o por encima del intervalo óptimo. La humedad ambiental y el déficit instantáneo de luz quedan excluidos de la evaluación numérica.
- Las lecturas inválidas o no finitas, los límites óptimos desconocidos y los límites críticos desconocidos o incoherentes necesarios para evaluar una desviación producen una evaluación inválida de nivel `UNKNOWN`. Se puede conservar la dirección de desviación conocida. Las lecturas dentro del intervalo óptimo no requieren límites críticos.
- La confianza es `DOCUMENTED` únicamente cuando los dos umbrales utilizados para calcular el riesgo (o ambos límites óptimos para una lectura dentro del intervalo) están documentados; en caso contrario, una evaluación válida es `ESTIMATED`.
- Los módulos consumidores deben comprobar `valid` antes de interpretar `score`: una evaluación desconocida contiene un campo numérico inicializado a cero, no una puntuación de riesgo válida. La categoría de gravedad `OPTIMAL` también incluye pequeñas desviaciones con puntuación distinta de cero.

#### Persistencia y tendencias

GPSAM distingue desviaciones transitorias de condiciones adversas persistentes. La persistencia temporal y las tendencias históricas se mantienen separadas de las puntuaciones instantáneas.

[`HistoryManager`](TErraBuddy/src/HistoryManager.cpp) mantiene un buffer circular de hasta 16 muestras válidas para cada parámetro: temperatura, humedad del sustrato y luz. Los contadores de exposición continua son independientes de la capacidad del buffer. [`TemporalEvaluator`](TErraBuddy/src/TemporalEvaluator.cpp) compara la exposición con las tolerancias de cada especie. [`DailyLightTracker`](TErraBuddy/src/HistoryManager.cpp), definido en [`HistoryManager.h`](TErraBuddy/src/include/HistoryManager.h) e implementado en [`HistoryManager.cpp`](TErraBuddy/src/HistoryManager.cpp), integra la luz durante días abiertos y cerrados explícitamente.

##### Modelo matemático

La persistencia temporal es adimensional:

$$P=\frac{t_{\mathrm{exposure}}}{t_{\mathrm{tolerance}}}$$

Ambas duraciones se expresan en segundos. Si P<1 no se alcanza la tolerancia; P=1 indica que se ha alcanzado; P>1 indica que se ha superado. `attentionDue` se activa cuando P >= 1. Las tolerancias desconocidas dejan la persistencia indeterminada; la puntuación instantánea no se modifica. La tolerancia aplicable se selecciona según los umbrales reales, no según la puntuación redondeada.

La media aritmética, el mínimo y el máximo describen la ventana histórica actual:

$$\bar{x}=\frac{1}{N}\sum_{i=1}^{N}x_i$$

$N$ es el número de muestras válidas almacenadas. La tendencia utiliza las muestras más antigua y más reciente:

$$T=\frac{x_{\mathrm{last}}-x_{\mathrm{first}}}{(t_{\mathrm{last}}-t_{\mathrm{first}})/3600}$$

Con marcas temporales en segundos, las unidades son °C/h, puntos porcentuales/h o lux/h. La implementación utiliza milisegundos y un factor de conversión de 3.600.000. Una tendencia positiva indica aumento y una negativa descenso; su significado biológico depende de los umbrales y la desviación. Se necesitan al menos dos muestras.

##### Almacenamiento histórico e integridad

| Parámetro | Periodo de muestreo | Ventana con 16 muestras |
| --- | --- | --- |
| Temperatura | 30 s | 7,5 min |
| Luz | 30 s | 7,5 min |
| Humedad del sustrato | 300 s | 75 min |

Estas ventanas presuponen muestreo continuo con los periodos de muestreo (15 intervalos). La exposición se acumula solo cuando ambos extremos del intervalo incumplen el mismo umbral. Las desviaciones óptimas utilizan comparaciones estrictas y la exposición crítica incluye la igualdad. Se rechazan marcas temporales duplicadas o no ascendentes; la resta sin signo permite gestionar el desbordamiento del contador dentro del semirrango admitido. Las lecturas inválidas y los intervalos excesivos interrumpen la continuidad histórica. Los umbrales desconocidos no contribuyen a los contadores.

#### Exposición lumínica diaria

[`UtcLightTracker`](TErraBuddy/src/UtcLightTracker.cpp) integra la luz con milisegundos UTC obtenidos mediante `gettimeofday()` tras configurar SNTP (`pool.ntp.org`, `time.nist.gov`). El sketch estima la marca UTC de adquisición restando la antigüedad de la lectura al UTC actual. `millis()` sigue siendo la referencia para adquisición, exposición, histéresis y alertas. UTC se utiliza para registros fechados y límites diarios. La evaluación instantánea puede continuar sin WiFi. La disponibilidad UTC se determina por el rango del reloj (desde 2024-01-01 hasta UINT32_MAX segundos Unix), no por una comprobación directa del estado SNTP.

La exposición diaria se calcula mediante la regla del trapecio:

$$E=\sum_{i=1}^{N}\frac{L_{i-1}+L_i}{2}\frac{t_i-t_{i-1}}{3600}$$

Los tiempos de la fórmula están en segundos; el código divide los intervalos en milisegundos entre 3.600.000. En el límite de medianoche $b$ se interpola linealmente:

$$L_b=L_a+(L_c-L_a)\frac{b-t_a}{t_c-t_a}$$

Se integran ambos subintervalos por separado. Los intervalos UTC y monotónico deben respetar el máximo configurado (45 s para luz) y diferir como máximo 2 s. Se rechazan duplicados y se reinicia la integración ante retrocesos temporales o saltos de más de un día. Un día válido requiere exactamente 86.400.000 ms de cobertura y límites óptimos conocidos y ordenados. Solo el día UTC anterior válido puede utilizarse en la evaluación diaria; los días incompletos interrumpen la consecutividad. No se sobrescribe un día completado por otro igual o anterior. La integración parcial no se restaura.

Los días completos se comparan con los límites óptimos diarios del perfil. Se contabilizan días consecutivos de déficit o exceso y se convierten en segundos para evaluar su persistencia, sin asignar una puntuación instantánea ficticia.

#### Riesgos combinados

[`CombinedRiskEvaluator`](TErraBuddy/src/CombinedRiskEvaluator.cpp) amplía GPSAM mediante un modelo de interacciones sin estado interno e independiente del hardware y de la especie. Recibe tres objetos `TemporalAssessment` (temperatura, humedad del sustrato y luz instantánea) y devuelve un `CombinedAssessment` con los riesgos ajustados y los resultados de tres interacciones.

| Interacción | Temperatura | Otro parámetro |
| --- | --- | --- |
| `DEHYDRATION` | Por encima del óptimo | Humedad del sustrato por debajo del óptimo |
| `HEAT_LIGHT_STRESS` | Por encima del óptimo | Luz por encima del óptimo |
| `ROOT_STRESS` | Por debajo del óptimo | Humedad del sustrato por encima del óptimo |

##### Modelo matemático

Una regla se activa únicamente si ambas evaluaciones instantáneas individuales son válidas, sus direcciones de desviación coinciden con la regla y ambas puntuaciones originales son iguales o superiores a 20. La bonificación es:

$$\Delta R=\operatorname{round}\left(\min(20,0.25\cdot\min(R_A,R_B))\right)$$

$R_A$ y $R_B$ son las puntuaciones de riesgo instantáneo originales. El riesgo ajustado del parámetro $i$ es:

$$R'_i=\min\left(100,R_i+\max(\{0\}\cup\{\Delta R_{i,j}:j\text{ activa}\})\right)$$

Se utiliza únicamente la mayor bonificación aplicable, sin acumularlas. Si no hay reglas activas, la bonificación es cero. Por ejemplo, puntuaciones de 60 y 40 producen una bonificación de 10 y puntuaciones ajustadas de 70 y 50. La gravedad ajustada se clasifica mediante `RiskEvaluator::classify()`.

Las evaluaciones ajustadas conservan la exposición, persistencia y tendencia. Las interacciones se marcan como `ESTIMATED`; los riesgos inválidos no activan reglas. Las evaluaciones de luz diaria no sustituyen a las instantáneas.

#### Priorización dinámica

[`PriorityManager`](TErraBuddy/src/PriorityManager.cpp) ordena las desviaciones ambientales a partir de las evaluaciones individuales, temporales y combinadas de GPSAM. Recibe un `CombinedAssessment` y, opcionalmente, el último `TemporalAssessment` diario válido de luz. Devuelve un `PriorityAssessment` con hasta cuatro condiciones ordenadas de mayor a menor prioridad. El módulo no mantiene estado interno, es independiente del hardware y de la especie y utiliza arrays de tamaño fijo y ordenación por inserción sin asignación dinámica de memoria.

##### Grupos y criterios de prioridad

| Grupo de prioridad | Condiciones de inclusión |
| --- | --- |
| Mayor | Desviaciones cuantificadas con puntuaciones ajustadas de 20–100. |
| Intermedio | Desviaciones no cuantificadas cuya tolerancia conocida se ha alcanzado o superado. |
| Menor | Desviaciones cuantificadas con puntuaciones ajustadas de 0–19. |

Dentro de cada grupo se realiza una comparación lexicográfica: mayor puntuación ajustada (si ambas están cuantificadas), necesidad de atención, información temporal conocida, menor tolerancia restante, menor tolerancia total, mayor persistencia relativa y tendencia desfavorable. Los empates restantes se resuelven por humedad del sustrato, temperatura y luz, y después por evaluación instantánea antes que diaria para el mismo parámetro. No existen pesos definidos por el usuario ni una jerarquía fija de sensores salvo como criterio de desempate.

##### Modelo matemático

Tiempo restante de tolerancia, en segundos:

$$U_i=\max(0,t_{\mathrm{tolerance}}-t_{\mathrm{exposure}})$$

Los valores menores indican mayor urgencia. La duración total de la tolerancia se utiliza como indicador provisional de la velocidad potencial de daño. La persistencia relativa es:

$$P_i=\frac{t_{\mathrm{exposure}}}{t_{\mathrm{tolerance}}}$$

Los valores mayores indican mayor persistencia. El comparador calcula los cocientes a partir de las duraciones originales con precisión doble. Una tendencia instantánea es desfavorable cuando una medición inferior al óptimo disminuye o una medición superior al óptimo aumenta.

La primera entrada es la condición dominante; su gravedad puede ser desconocida. Se excluyen las condiciones sin dirección de desviación. Las desviaciones persistentes de luz diaria pueden clasificarse sin puntuación numérica.

#### Estado de la planta e histéresis

[`StateManager`](TErraBuddy/src/StateManager.cpp) mantiene estado interno y es independiente del hardware, la especie y el frontend. Convierte las condiciones GPSAM ordenadas en estados estables. Recibe un `PriorityAssessment`, una marca temporal monotónica en milisegundos y los indicadores de cobertura y nocturnidad proporcionados por el llamante. `StateAssessment` devuelve el estado consolidado, el candidato pendiente, el indicador de transición pendiente, el indicador de cambio, la cobertura y la marca temporal de activación del estado actual (`sinceMs`).

##### Correspondencia y estabilización de estados

| Condición | Estado |
| --- | --- |
| Temperatura baja / alta | `COLD` / `HOT` |
| Sustrato seco / excesivamente húmedo | `THIRSTY` / `OVERWATERED` |
| Déficit lumínico diario / exceso de luz | `LOW_LIGHT` / `EXCESS_LIGHT` |
| Sin condición adversa elegible y con cobertura adecuada | `HAPPY` o `SLEEPING` durante la noche |
| Sin condición adversa elegible y con cobertura insuficiente | `UNKNOWN` |

| Parámetro | Valor |
| --- | --- |
| Umbral de entrada | 20 (inclusive) |
| Umbral de retención | 10 (exclusive) |
| Margen mínimo de cambio | 10 |
| Confirmación de transición | 60 000 ms |
| Umbral crítico | 80 (inclusive) |

Una condición adversa puede activarse si su puntuación ajustada válida es al menos 20 o `attentionDue` es verdadero. La condición actual sigue siendo elegible mientras su puntuación válida sea superior a 10 o su tolerancia temporal siga agotada. Se selecciona el candidato elegible de mayor prioridad; una condición actual todavía elegible puede impedir el cambio. Cuando ambos riesgos están cuantificados y no se aplica la excepción crítica, el cambio exige:

$$R'_{\mathrm{candidate}}-R'_{\mathrm{current}}\geq10$$

Las condiciones no cuantificadas cuya tolerancia se ha alcanzado utilizan la ordenación existente sin inventar puntuaciones ni aplicar un margen numérico. Normalmente el estado objetivo debe mantenerse seleccionado durante:

$$t_{\mathrm{now}}-t_{\mathrm{pending}}\geq60000\ \mathrm{ms}$$

Un objetivo diferente reinicia la confirmación; seleccionar el estado actual la cancela. La transición a `UNKNOWN` es inmediata, al igual que la transición a un candidato crítico seleccionado cuando no existe una condición actual elegible crítica. La resta de marcas temporales sin signo permite gestionar el desbordamiento del contador de milisegundos. La confirmación sigue el estado objetivo, no la identidad de una entrada de riesgo concreta. La recuperación y las transiciones ordinarias entre día y noche también requieren confirmación.

La cobertura insuficiente no invalida automáticamente una condición adversa elegible. La nocturnidad solo determina el estado saludable por defecto y no suprime condiciones adversas. El llamante debe proporcionar evaluaciones recientes e indicadores fiables. `reset()` restaura el estado desconocido inicial.

#### Gestión de alertas

[`AlertManager`](TErraBuddy/src/AlertManager.cpp) realiza el seguimiento independiente de siete condiciones ambientales: frío, calor, sustrato seco, exceso de humedad del sustrato, exceso instantáneo de luz, déficit lumínico diario y exceso lumínico diario. A diferencia de [`StateManager`](TErraBuddy/src/StateManager.cpp), no limita la evaluación a la condición dominante. Recibe un `CombinedAssessment`, una marca temporal monotónica en milisegundos y un `TemporalAssessment` diario opcional, y devuelve un `AlertBatch` con hasta siete eventos. Mantiene estado interno, es independiente del hardware y de la especie y no implementa el envío de notificaciones.

##### Ciclo de vida de las alertas

| Evento | Significado |
| --- | --- |
| `OPENED` | Una nueva condición cumple los criterios de activación. |
| `ESCALATED` | Una banda de gravedad conocida de al menos 2 supera la mayor banda notificada anteriormente. |
| `REMINDER` | Una condición activa sin resolver cumple los requisitos para emitir un recordatorio. |
| `RESOLVED` | Se ha confirmado la recuperación. |

Una alerta se activa para una desviación coincidente cuando el riesgo ajustado es conocido y crítico, o se ha alcanzado una tolerancia temporal positiva y conocida:

$$R'_i\geq80\quad\text{o}\quad P_i\geq1$$

La activación temporal requiere además `persistenceKnown`, `attentionDue` y una confianza de tolerancia distinta de `UNKNOWN`. No se inventan puntuaciones para gravedades desconocidas: `scoreKnown` distingue una puntuación desconocida de un cero real. `dataKnown` indica que se dispone del parámetro esperado y la dirección de la desviación, no necesariamente de una gravedad cuantificada.

Las bandas de gravedad son 1 (0–19), 2 (20–39), 3 (40–59), 4 (60–79) y 5 (80–100); la banda 0 representa gravedad desconocida. El escalamiento precede al recordatorio y la mayor banda notificada se conserva hasta la resolución. Un recordatorio puede emitirse cuando una condición activa que no está en recuperación tiene puntuación conocida o tolerancia agotada y:

$$t_{\mathrm{now}}-t_{\mathrm{lastNotice}}\geq21600000\ \mathrm{ms}$$

Cada evento emitido actualiza la marca temporal del último aviso. El intervalo de seis horas se mide desde la generación del evento, no desde su entrega efectiva.

La recuperación es elegible cuando la desviación conocida deja de coincidir con la dirección de la alerta, o su puntuación ajustada conocida es como máximo 10 y la tolerancia no está agotada. Debe mantenerse elegible entre actualizaciones durante:

$$t_{\mathrm{now}}-t_{\mathrm{recovery}}\geq60000\ \mathrm{ms}$$

Los datos ausentes o con desviación desconocida cancelan la confirmación de recuperación sin cerrar la alerta ni generar recordatorios. Las desviaciones coincidentes no cuantificadas cuya tolerancia no se ha agotado no permiten confirmar la recuperación, el escalamiento ni los recordatorios. La resta de marcas temporales sin signo permite gestionar el desbordamiento del contador de milisegundos. El llamante debe proporcionar evaluaciones recientes, marcar como `UNKNOWN` la desviación de los datos instantáneos ausentes y pasar `nullptr` para datos diarios ausentes u obsoletos.

### Integración del backend

[`TErraBuddy.ino`](TErraBuddy/TErraBuddy.ino) carga perfil y checkpoint, inicia WiFi/SNTP opcional, tareas de sensores y diagnóstico, y procesa lecturas recientes mediante historial, riesgos instantáneos y temporales, luz diaria, riesgos combinados, prioridades, estados y alertas. Registra y persiste resultados. El bucle espera 1000 ms, por lo que la actualización OLED es aproximada. La cobertura requiere riesgos de temperatura y suelo cuantificados, luz válida con evaluación cuantificada o inferior al óptimo y disponibilidad del día anterior válido. El indicador nocturno se pasa como `false`; no existe detección automática de noche.

### Persistencia de datos

[`StorageManager`](TErraBuddy/src/StorageManager.cpp) utiliza NVS del ESP32 mediante `Preferences` (espacio de nombres predeterminado `terrabuddy`). La clave `profile` almacena el slug seleccionado; `checkpoint` contiene un registro binario de 624 bytes, versión 1, con identificador `0x54425231`, hash del contenido del perfil, CRC32, 24 registros horarios, último registro diario y estado de alertas empaquetado. Cada registro horario ocupa 24 bytes e incluye segundos Unix (0 si no disponibles), máscara de validez y cuatro mediciones; el registro diario ocupa 20 bytes. El buffer circular sustituye el registro más antiguo al llenarse. El muestreo horario se realiza respecto al arranque, no a las horas en punto UTC.

El sketch calcula FNV-1a de 32 bits sobre el contenido JSON (cero se transforma en uno). La carga rechaza tamaños, versiones, hashes, CRC o metadatos incompatibles. El CRC32 utiliza el polinomio reflejado `0xEDB88320` sobre los bytes anteriores al campo CRC; detecta corrupción, no autentica datos. El slug se guarda aparte sin este CRC. Los cambios se guardan con al menos 5 segundos entre intentos; los fallos se reintentan. Si falla la inicialización de NVS, se puede operar en RAM.

`AlertManager::checkpoint()` empaqueta siete valores de cuatro bits en un `uint32_t`: 0 = inactiva, 1–6 = activa con la mayor banda notificada más uno. `restore(packed, nowMs)` valida el formato y recupera las alertas activas y sus bandas. La antigüedad y el temporizador de recordatorios se reinician; no se recuperan confirmaciones de recuperación, tendencias recientes, exposición continua ni transiciones pendientes. No se presupone el estado ambiental durante el apagado.

### Registro experimental

[`DataLogger`](TErraBuddy/src/DataLogger.cpp) se utiliza exclusivamente desde el bucle principal tras montar LittleFS. `/logs/monitoring.csv` (1024 KiB) y `/logs/events.txt` (96 KiB) crecen por adición hasta su borrado explícito; la comprobación de escritura reserva 64 KiB libres. Cada escritura se vacía y cierra, reduciendo sin eliminar el riesgo de pérdida por corte eléctrico. Los límites o fallos bloquean el flujo afectado; no hay rotación. `active()` indica habilitación e inicialización, no garantiza escritura. Se registra inmediatamente en el primer ciclo operativo y después cada 60 s. Los eventos incluyen arranque, perfil, cambios de salud, cierre diario, alertas, transiciones y determinados errores.

| Comando serie | Efecto |
| --- | --- |
| `LOG_INFO` | Estado, tamaños, uso del sistema de archivos e indicadores de bloqueo. |
| `LOG_DUMP` | Detiene el registro y exporta ambos archivos con delimitadores. |
| `LOG_STOP` | Detiene el registro. |
| `LOG_START` | Reinicializa el registro y elimina los bloqueos; conserva archivos. |
| `LOG_CLEAR` | Borra ambos registros y, si tiene éxito, reinicia el registro con una cabecera CSV nueva. |

#### Esquema CSV (47 campos)

Consultar el [esquema CSV compartido](#csv-column-order--orden-de-columnas-csv). `boot` es un identificador aleatorio hexadecimal del arranque; `utc_s=0` indica ausencia de hora. Los bits 0–3 de validez representan temperatura, humedad ambiental, suelo y luz. Las antigüedades se expresan en ms; las lecturas inválidas usan `nan`, las puntuaciones desconocidas y los campos dominantes ausentes usan `-1`. Los grupos `t_`, `s_`, `l_` contienen riesgo instantáneo/ajustado, exposición en segundos, persistencia, tendencia por hora y atención. Los bits 0–2 de interacciones representan deshidratación, estrés térmico/lumínico y estrés radicular. Los estados y campos dominantes usan ordinales de enumeraciones C++; `alert_bits` es el checkpoint empaquetado, no una máscara de siete bits. Los días UTC se cuentan desde la época Unix; `completed_valid` indica disponibilidad del día anterior válido, no solo el indicador del registro guardado. Persistencia, tendencias e integrales no disponibles pueden ser `nan`; los contadores diarios no disponibles son cero.

### Pantalla OLED de diagnóstico

[`DiagnosticDisplay`](TErraBuddy/src/DiagnosticDisplay.cpp) utiliza U8g2 con `U8G2_SH1107_SEEED_128X128_F_HW_I2C`, rotación `U8G2_R0` y dirección `0x3C` (desplazada para U8g2). Muestra las cuatro lecturas, WiFi, UTC, LittleFS, NVS, registro y tiempo de funcionamiento. Los estados de sensores son `OK`, `WAIT`, `ERR`, `STALE`, `OFF`; la antigüedad máxima es 1,5 veces el periodo de muestreo. El dibujo del buffer se realiza fuera del mutex I2C; la transferencia utiliza una espera máxima de 100 ms. El asterisco ADC advierte que una lectura válida no confirma presencia física. El estado NVS refleja la inicialización, no cada escritura. Es una interfaz temporal, no el frontend final.

### Instalación y funcionamiento

Arduino IDE con soporte ESP32; bibliotecas ArduinoJson 7, Adafruit SHT31, BH1750 y U8g2; componentes del núcleo ESP32 Wire, FreeRTOS, LittleFS, Preferences, WiFi y SNTP. Para la extracción: Python 3 y PySerial (`python -m pip install pyserial`, preferiblemente en un entorno virtual).

1. Configurar placa/partición y cargar la imagen LittleFS con perfiles según las instrucciones de carga del catálogo. **Exportar los registros existentes antes de cargar una nueva imagen.**
2. Configurar `PROFILE_OVERRIDE` (vacío usa selección guardada; alternativa predeterminada `boston_fern`), `SOIL_READY` y credenciales WiFi opcionales. No subir credenciales reales a GitHub. Conectar y calibrar la sonda antes de habilitarla.
3. Cargar firmware, abrir el puerto serie a 115200 baudios y comprobar el diagnóstico. Solo para un experimento nuevo, ejecutar `LOG_CLEAR` (destructivo). Alimentar la placa de forma autónoma si procede.
4. Al finalizar, cerrar el monitor serie y ejecutar `python extract_logs.py /dev/ttyUSB0 --out validation48h`.

El extractor detiene el registro, obtiene tamaños y lee el número exacto de bytes entre delimitadores. Rechaza sobrescribir archivos, conserva `.part` si la transferencia es incompleta y no borra los registros del dispositivo. Abrir el puerto puede reiniciar la placa; tras exportar, el registro permanece detenido hasta reactivarlo o reiniciar.

### Pruebas y validación

Se ha iniciado un ensayo autónomo de 48 horas con el helecho de Boston de referencia, alimentado mediante un cargador USB. Se comunicaron diagnósticos iniciales correctos, disponibilidad UTC y borrado de registros. Se esperan aproximadamente 2.880 registros periódicos, sujetos al tiempo de funcionamiento, la planificación y los límites de almacenamiento.

| Verificación | Resultado comunicado |
| --- | --- |
| Gestión de prioridades | 18/18 pruebas C++11 en ordenador superadas |
| Máquina de estados | 20/20 pruebas C++11 en ordenador superadas |
| Alertas | 18/18 pruebas C++11 en ordenador superadas |
| Persistencia y luz UTC | Todas las pruebas superadas en ESP32 según el informe; sin resultados individuales |
| Ensayo autónomo de 48 horas | Resultados pendientes; no se han analizado los registros |

**Limitaciones actuales:** los umbrales botánicos, la calibración del suelo (referencias ADC de 10 bits seco/húmedo 1023/365), los coeficientes GPSAM y los criterios temporales siguen siendo provisionales. No se detecta de forma fiable la desconexión física de la sonda ADC; la humedad ambiental se monitoriza, pero no interviene en la puntuación de riesgo. La detección automática de noche, la interfaz final y el envío de notificaciones siguen pendientes. Un ensayo de 48 horas no permite demostrar tres días completos consecutivos de déficit ni validar científicamente el estrés fisiológico. Las pruebas de software no constituyen una validación biológica.

#### Suite de pruebas

El [directorio de pruebas](TErraBuddy/test/README.md) contiene 14 sketches independientes de Arduino que cubren el diagnóstico del hardware, los pasos 1–10 y la integración de los pasos 1–5. Cada sketch debe compilarse por separado.

| Sketch | Alcance |
| --- | --- |
| [`Hardware_AllSensorsOLED`](TErraBuddy/test/Hardware_AllSensorsOLED/Hardware_AllSensorsOLED.ino) | Diagnóstico conjunto de sensores y OLED |
| [`Hardware_I2CScanner`](TErraBuddy/test/Hardware_I2CScanner/Hardware_I2CScanner.ino) | Detección de dispositivos I2C |
| [`Hardware_SoilCalibration`](TErraBuddy/test/Hardware_SoilCalibration/Hardware_SoilCalibration.ino) | Calibración ADC de 10 bits |
| [`Step01_Types`](TErraBuddy/test/Step01_Types/Step01_Types.ino) | Modelo de datos |
| [`Step02_Sensors`](TErraBuddy/test/Step02_Sensors/Step02_Sensors.ino) | Adquisición mediante FreeRTOS |
| [`Step03_ProfileStore`](TErraBuddy/test/Step03_ProfileStore/Step03_ProfileStore.ino) | Carga de perfiles JSON |
| [`Step04_InstantRisk`](TErraBuddy/test/Step04_InstantRisk/Step04_InstantRisk.ino) | 14 comprobaciones de riesgo instantáneo |
| [`Step05_Temporal`](TErraBuddy/test/Step05_Temporal/Step05_Temporal.ino) | 13 comprobaciones históricas y temporales |
| [`Integration_01_05`](TErraBuddy/test/Integration_01_05/Integration_01_05.ino) | 17 comprobaciones de integración y monitorización en directo |
| [`Step06_CombinedRisk`](TErraBuddy/test/Step06_CombinedRisk/Step06_CombinedRisk.ino) | 12 comprobaciones de riesgo combinado |
| [`Step07_Priority`](TErraBuddy/test/Step07_Priority/Step07_Priority.ino) | 18 comprobaciones de prioridad |
| [`Step08_State`](TErraBuddy/test/Step08_State/Step08_State.ino) | 20 comprobaciones de la máquina de estados |
| [`Step09_Alerts`](TErraBuddy/test/Step09_Alerts/Step09_Alerts.ino) | 18 comprobaciones de alertas |
| [`Step10_Storage`](TErraBuddy/test/Step10_Storage/Step10_Storage.ino) | 15 comprobaciones de persistencia e integración lumínica UTC |

##### Ejecución de las pruebas

Desde el directorio del firmware ([`TErraBuddy/`](TErraBuddy/)):

```bash
python test/prepare_test.py Step07_Priority
```

El script copia [`src/`](TErraBuddy/src/) y [`data/`](TErraBuddy/data/) a un directorio temporal y adapta las rutas de inclusión sin modificar el sketch de producción. Abrir la ruta del `.ino` indicada por el script en Arduino IDE, seleccionar la placa ESP32, compilar y cargar. Utilizar las bibliotecas existentes del firmware y el monitor serie a 115200 baudios. Las pruebas basadas en perfiles requieren que los archivos botánicos estén previamente cargados en LittleFS. El paso 10 utiliza el espacio de nombres NVS `tb_test`.

**No cargar firmware de pruebas ni imágenes LittleFS durante el experimento de 48 horas.** La carga de firmware interrumpe la monitorización y la del sistema de archivos puede borrar los registros experimentales. Restaurar el firmware de producción después de las pruebas.

La suite combina pruebas originales y reconstruidas mediante IA. Las cifras indican comprobaciones incluidas, no nuevas pruebas superadas. No se ha verificado nuevamente la compilación de toda la suite contra el firmware actual.

### Metodología de desarrollo

TErraBuddy combina el **desarrollo de software asistido por IA (AI-assisted software development)**, un **flujo de trabajo multiagente** y los principios del **desarrollo guiado por especificaciones (Spec-Driven Development, SDD)**.

El desarrollo asistido por IA integra la inteligencia artificial en el proceso de ingeniería del software, manteniendo la participación activa del desarrollador humano en las decisiones técnicas y la implementación.

El desarrollo guiado por especificaciones establece los requisitos, el comportamiento esperado y las responsabilidades de los módulos antes de su implementación, proporcionando una referencia común para el desarrollador y los agentes de IA.

#### Roles de los agentes

| Rol | Responsabilidad |
| --- | --- |
| Desarrollador humano | Arquitectura, decisiones técnicas y programación colaborativa. |
| Agente de programación | Diseño e implementación del backend en colaboración con el desarrollador humano. También realiza tareas de creación de test, revisión y verificación de la integración.  |
| Agente de documentación | Documentación del código fuente y mantenimiento del README. |
| Agente experto en plantas | Requisitos de las plantas y criterios biológicos de monitorización. Especificación matemática del modelo GPSAM. |
| Agente de investigación | Búsqueda de información y apoyo a la investigación. |
| Agente de frontend | Desarrollo de la interfaz de usuario y bot Telegram.  |

#### Flujo de desarrollo

El enfoque de desarrollo se organiza en las siguientes etapas:

1. Definir los requisitos funcionales y los criterios de monitorización.
2. Especificar las responsabilidades y el comportamiento esperado de cada módulo.
3. Implementar el software de forma colaborativa con el agente de programación.
4. Revisar y probar la implementación respecto a sus especificaciones.
5. Documentar los módulos y actualizar la documentación conforme avance el desarrollo.

#### Infraestructura de pruebas generada mediante IA

Todo el directorio [`TErraBuddy/test/`](TErraBuddy/test/), incluidos los sketches de pruebas, el script auxiliar [`prepare_test.py`](TErraBuddy/test/prepare_test.py) y su README específico, ha sido generado íntegramente mediante IA por el agente programador.

### Modelo de datos

El backend define sus tipos de datos centrales de forma independiente de los controladores de hardware y las bibliotecas específicas de Arduino. Utiliza enumeraciones fuertemente tipadas, estructuras de tamaño fijo, indicadores explícitos de validez y niveles de confianza (`UNKNOWN`, `ESTIMATED`, `DOCUMENTED`).

| Tipos de datos | Finalidad |
| --- | --- |
| `SensorReading`, `SensorSnapshot` | Mediciones individuales y conjuntos de lecturas de los cuatro parámetros monitorizados. |
| `Threshold`, `ParameterLimits`, `PlantProfile` | Límites óptimos y críticos por especie, confianza de los umbrales y necesidades diarias de luz. |
| `ParameterHistory`, `DailyLightExposure` | Estadísticas históricas, tendencias, tiempos de exposición y luz diaria acumulada en lux-hora. |
| `RiskAssessment` | Puntuación de riesgo individual, gravedad, desviación, urgencia, velocidad de daño, tiempo de exposición, tendencia y confianza. |
| `PlantStatus` | Estado global de la planta, tres evaluaciones de riesgo individuales, riesgo dominante e indicador nocturno. |

---

## Repository structure / Estructura del repositorio

The tree lists repository files and directories; individual botanical profiles are omitted. / El árbol recoge los archivos y directorios del repositorio; se omiten los perfiles botánicos individuales.

```text
.
├── README.md
└── TErraBuddy/
    ├── data/
    │   └── plants/
    ├── extract_logs.py
    ├── src/
    │   ├── include/
    │   │   ├── AlertManager.h
    │   │   ├── CombinedRiskEvaluator.h
    │   │   ├── Config.h
    │   │   ├── DataLogger.h
    │   │   ├── DiagnosticDisplay.h
    │   │   ├── HistoryManager.h
    │   │   ├── PriorityManager.h
    │   │   ├── ProfileStore.h
    │   │   ├── RiskEvaluator.h
    │   │   ├── SensorManager.h
    │   │   ├── StateManager.h
    │   │   ├── StorageManager.h
    │   │   ├── TemporalEvaluator.h
    │   │   ├── Types.h
    │   │   └── UtcLightTracker.h
    │   ├── AlertManager.cpp
    │   ├── CombinedRiskEvaluator.cpp
    │   ├── DataLogger.cpp
    │   ├── DiagnosticDisplay.cpp
    │   ├── HistoryManager.cpp
    │   ├── PriorityManager.cpp
    │   ├── ProfileStore.cpp
    │   ├── RiskEvaluator.cpp
    │   ├── SensorManager.cpp
    │   ├── StateManager.cpp
    │   ├── StorageManager.cpp
    │   ├── TemporalEvaluator.cpp
    │   └── UtcLightTracker.cpp
    ├── TErraBuddy.ino
    └── test/
        ├── README.md
        ├── prepare_test.py
        ├── Hardware_AllSensorsOLED/
        │   └── Hardware_AllSensorsOLED.ino
        ├── Hardware_I2CScanner/
        │   └── Hardware_I2CScanner.ino
        ├── Hardware_SoilCalibration/
        │   └── Hardware_SoilCalibration.ino
        ├── Integration_01_05/
        │   └── Integration_01_05.ino
        ├── Step01_Types/
        │   └── Step01_Types.ino
        ├── Step02_Sensors/
        │   └── Step02_Sensors.ino
        ├── Step03_ProfileStore/
        │   └── Step03_ProfileStore.ino
        ├── Step04_InstantRisk/
        │   └── Step04_InstantRisk.ino
        ├── Step05_Temporal/
        │   └── Step05_Temporal.ino
        ├── Step06_CombinedRisk/
        │   └── Step06_CombinedRisk.ino
        ├── Step07_Priority/
        │   └── Step07_Priority.ino
        ├── Step08_State/
        │   └── Step08_State.ino
        ├── Step09_Alerts/
        │   └── Step09_Alerts.ino
        └── Step10_Storage/
            └── Step10_Storage.ino
```

### CSV column order / Orden de columnas CSV

| # | Field / Campo |
| --- | --- |
| 1 | `boot` |
| 2 | `uptime_ms` |
| 3 | `utc_s` |
| 4 | `temp_c` |
| 5 | `rh_pct` |
| 6 | `soil_pct` |
| 7 | `light_lux` |
| 8 | `valid_mask` |
| 9 | `temp_age_ms` |
| 10 | `rh_age_ms` |
| 11 | `soil_age_ms` |
| 12 | `light_age_ms` |
| 13 | `t_risk` |
| 14 | `t_adjusted` |
| 15 | `t_exposure_s` |
| 16 | `t_persistence` |
| 17 | `t_trend_h` |
| 18 | `t_due` |
| 19 | `s_risk` |
| 20 | `s_adjusted` |
| 21 | `s_exposure_s` |
| 22 | `s_persistence` |
| 23 | `s_trend_h` |
| 24 | `s_due` |
| 25 | `l_risk` |
| 26 | `l_adjusted` |
| 27 | `l_exposure_s` |
| 28 | `l_persistence` |
| 29 | `l_trend_h` |
| 30 | `l_due` |
| 31 | `interactions` |
| 32 | `dominant_type` |
| 33 | `dominant_source` |
| 34 | `dominant_deviation` |
| 35 | `state` |
| 36 | `pending_state` |
| 37 | `transition_pending` |
| 38 | `coverage` |
| 39 | `alert_bits` |
| 40 | `utc_day` |
| 41 | `partial_lux_h` |
| 42 | `covered_s` |
| 43 | `completed_day` |
| 44 | `completed_valid` |
| 45 | `completed_lux_h` |
| 46 | `low_days` |
| 47 | `high_days` |