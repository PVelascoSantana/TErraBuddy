# Testing and experimental validation

[Project README](../README.md) · [GPSAM model](GPSAM.md) · [Software architecture](ARCHITECTURE.md) · [Documentation index](../README.md#documentation)

TErraBuddy was evaluated through automated software tests, physical hardware checks and a **50.09-hour autonomous monitoring experiment**. The validation focuses on functional reliability and mathematical consistency, rather than physiological validation of GPSAM.

## 1. Validation objectives

- Verify concurrent acquisition, monitoring, state management and persistent storage.
- Compare recorded GPSAM outputs with independently reconstructed calculations.
- Exercise edge cases and communication interfaces through deterministic tests.

## 2. Experimental methodology

The ESP32 monitored a Boston fern (*Nephrolepis exaltata*) without a permanently connected computer. Measurements and GPSAM outputs were recorded in LittleFS and subsequently exported through the serial interface for offline analysis.

| Parameter | Configuration |
|---|---|
| Power supply | USB charger |
| Planned / actual duration | 48 h / 50.09 h |
| Temperature and air humidity | SHT3X, every 30 s |
| Illuminance | BH1750, every 30 s |
| Soil moisture | Analogue probe, every 300 s |
| Logging period | Approximately 60 s |
| Experimental files | `monitoring.csv` (47 fields), `events.txt` |

Each record contains the latest available measurements, rather than every individual acquisition. See [data logging](DATA_LOGGING.md) for the recording and export procedures.

## 3. Results overview

| Metric | Result |
|---|---:|
| Continuous operation | **50.09 h** |
| Recorded snapshots | **2,958** |
| Snapshots with four valid readings | 100% |
| Unexpected reboots | 0 |
| Mean logging interval | 60.978 s |
| Minimum / maximum interval | 60.000 / 61.128 s |
| Logging interval standard deviation | 0.304 s |
| Quantifiable instantaneous risk mismatches | 0 |
| Daily light reconstruction relative error | 0.053% |
| Active interactions / alert activations | 0 / 0 |

The following results summarise the original offline analysis. They have not been recalculated from raw logs for this documentation revision. The mathematical definitions are available in [GPSAM](GPSAM.md).

## 4. Experimental analysis

### 4.1. Environmental measurements

![Environmental measurements](assets/graphs/01_sensors.png)

*Figure 1 — Sensor measurements during the experiment.*

| Parameter | Minimum | Mean | Maximum |
|---|---:|---:|---:|
| Temperature (°C) | 15.91 | 17.97 | 19.98 |
| Relative air humidity (%) | 52.62 | 63.30 | 72.92 |
| Relative soil moisture (%) | 49.95 | 54.38 | 59.57 |
| Illuminance (lux) | 0 | 22.23 | 135.83 |

Temperature remained within its configured optimal interval for approximately 99.8% of records, and soil moisture remained within its optimal interval throughout. Illumination was generally low. Air humidity was monitored but not scored.

### 4.2. Temporal stability and concurrency

![Logging cadence and sensor freshness](assets/graphs/06_cadence.png)

*Figure 2 — Logging intervals and measurement ages.*

The mean logging interval exceeded the 60-second target by approximately 1.63%. Sample ages followed the expected independent acquisition periods, supporting stable concurrent operation. These observations do not establish hard real-time guarantees.

### 4.3. Mathematical risk evaluation

![Instantaneous risk reconstruction](assets/graphs/02_risk.png)

*Figure 3 — Recorded and reconstructed instantaneous risks.*

Independent recalculation found no mismatches among quantifiable risks. The brief cold episode reached a maximum temperature score of 2/100, while soil risk remained zero. Scores of 1–2 belong to the `OPTIMAL` severity band despite the directional deviation. No interaction was activated; instantaneous light deficiency remained unquantified.

### 4.4. Temporal persistence

![Continuous exposure and persistence](assets/graphs/03_persistence.png)

*Figure 4 — Exposure accumulation and recovery during the cold episode.*

Cold exposure reached 270 seconds against a tolerance of 7,200 seconds (3.75%). The exposure counter reset on recovery, and no alert was triggered.

### 4.5. Trend analysis

![Historical trends](assets/graphs/07_trends.png)

*Figure 5 — Historical trends in measurement units per hour.*

Soil trend reconstruction agreed with the recorded values within numerical rounding. Temperature and light trends showed qualitatively consistent behaviour, but their complete internal sample histories cannot be reconstructed from the lower-frequency logs.

### 4.6. Daily light integration

![Daily light integration](assets/graphs/04_light.png)

*Figure 6 — UTC-aligned accumulation and completed-day exposure.*

| Metric | Result |
|---|---:|
| Recorded exposure | 534.448 lux·h |
| Reconstructed exposure | 534.164 lux·h |
| Relative difference | **0.053%** |
| Configured daily minimum | 32,400 lux·h |
| Valid deficient days / required days | 1 / 3 |

Only 8 December provided a complete valid UTC day. Although its exposure was approximately 1.65% of the configured minimum, the three-day tolerance had not been reached, so no daily deficiency alert opened. The reconstruction supports the integration algorithm under the observed conditions.

### 4.7. State transitions and alerts

![Plant state and daily coverage](assets/graphs/05_states.png)

*Figure 7 — Consolidated state during the experiment.*

| State | Records | Percentage |
|---|---:|---:|
| `UNKNOWN` | 1,788 | 60.45% |
| `HAPPY` | 1,170 | 39.55% |

The state remained `UNKNOWN` until complete daily evidence became available. Approximately 60.15 seconds after the valid day closed, it transitioned to `HAPPY`, consistent with the confirmation period. No alerts opened during the trial. `HAPPY` indicates adequate coverage and no eligible adverse state, not demonstrated physiological health.

## 5. Persistence and recovery

Separate checks performed after the continuous trial verified the response to an extreme soil reading and persistent recovery.

| Check | Observed result |
|---|---|
| Deliberate probe disconnection | 0% soil reading, risk 100, `THIRSTY` and `DRY_SOIL` alert |
| NVS recovery | Compatible daily information and active alerts restored without a duplicate `OPENED` event |
| LittleFS persistence | Experimental logs retained |

Probe disconnection is a functional test stimulus, not actual drought. Checkpoints do not reconstruct uninterrupted exposure, recent trends or pending transitions across reboot.

## 6. Unit and integration testing

**All tests were generated entirely by AI (100%) and subsequently reviewed.** See [development methodology](DEVELOPMENT.md) for authorship and workflow.

| Test suite | Scope |
|---|---|
| [GPSAM](../test/gpsam/) | Individual algorithms, interactions, temporal assessment, states, alerts and persistence |
| [Hardware](../test/hardware/) | I2C discovery, soil calibration, sensors and OLED |
| [Backend](../test/backend/) | Host-based firmware contracts, catalogue, context transitions, logging, API and filesystem checks |
| [Frontend](../test/frontend/) | Mock scenarios, browser behaviour, catalogue, production assets and accessibility |
| [WiFi](../test/wifi/) | Provisioning forms and network lifecycle |

Run the host suites from the repository root:

```bash
cd frontend
npm ci
npm test
```

See the [test guide](../test/README.md) for browser tests, hardware sketches and optional filesystem-image checks. Physical tests require the ESP32 and its peripherals.

The web interface, runtime profile management, provisioning and automatic nighttime detection were added after the prolonged experiment and assessed separately. The host tests have been reported passing after removal of the legacy daily light tracker, and the updated firmware has been exercised on physical hardware. This is not a new complete test execution report; optional checks and historical sketches should be tracked separately from host-suite results.

## 7. Experimental limitations

- The trial covered one species, one configuration and one complete UTC day; severe conditions, interactions and every alert lifecycle path were not exercised.
- Sensor validity flags do not independently establish calibration accuracy or probe presence. Soil moisture is a relative calibrated index, not volumetric water content.
- Logging frequency limits exact reconstruction of some internal histories and may miss transient events.
- The exact experimental firmware revision and complete physical setup remain unconfirmed. Later web and nighttime features were not covered by this trial.
- Botanical thresholds and model coefficients remain provisional; no independent physiological measurements were recorded.

## 8. Reproducibility

The original CSV, event log, processing scripts and Gnuplot scripts are retained outside the main source tree. The seven figures are included in [the documentation assets](assets/graphs/).

<!-- Add a link to the experimental archive when published in GitHub Releases. -->

Reproduction requires the original logs, profile and firmware revision. The archive should identify these inputs and the analysis scripts; no public archive link is confirmed here.

## 9. Conclusions

The experiment supports stable autonomous acquisition and logging, consistent risk scoring, temporal tracking and daily light integration on ESP32 hardware. Targeted tests complement the trial by exercising conditions that did not occur naturally.

These results support the functional and mathematical validity of the implementation within the tested conditions, not the scientific validity of GPSAM as a physiological stress model.