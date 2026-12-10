# Experimental validation

[Project README](../README.md) · [GPSAM model](GPSAM.md) · [Software architecture](ARCHITECTURE.md) · [Documentation index](../README.md#documentation)


TErraBuddy's embedded backend was evaluated through deterministic software tests, hardware diagnostics and a 50.09-hour autonomous monitoring experiment. The experiment demonstrates operational stability and mathematical consistency under the observed conditions; it does not establish the physiological validity of GPSAM or validate every possible adverse condition.

## 1. Validation objectives

The experiment was designed to assess whether the integrated ESP32 backend could acquire environmental measurements concurrently, evaluate them against a botanical profile, maintain temporal evidence, consolidate plant states and record results without a permanently connected computer.

Three distinct levels of evidence are considered:

| Level | Objective | Evidence |
|---|---|---|
| Functional | Verify acquisition, scheduling, logging, state management and recovery | Hardware diagnostics, continuous monitoring and targeted tests |
| Mathematical | Verify that recorded GPSAM outputs agree with the specified calculations | Independent reconstruction from exported measurements |
| Scientific | Establish whether model outputs accurately represent physiological plant stress | Outside the scope of this experiment |

## 2. Experimental methodology

### 2.1. Experimental setup

| Parameter | Configuration |
|---|---|
| Platform | ESP32 |
| Reference plant | Boston fern (*Nephrolepis exaltata*) |
| Power supply | USB charger; autonomous operation |
| Planned duration | 48 hours |
| Observed duration | 50.09 hours |
| Temperature and air humidity | SHT3X, every 30 s |
| Illuminance | BH1750, every 30 s |
| Soil moisture | Analogue probe, every 300 s |
| Logging period | Approximately 60 s |
| Evaluation model | Generalized Plant Stress Assessment Model (GPSAM) |

The trial used the integrated backend and the Boston fern botanical profile. Initial hardware diagnostics and UTC availability were reported as successful, and experimental logs were cleared before deployment. The exact firmware revision and detailed physical conditions of the setup have not been established here.

### 2.2. Data acquisition and logging

Three independent FreeRTOS tasks acquire temperature and relative humidity together, illuminance, and soil moisture. A shared I2C mutex serialises bus access, while a snapshot mutex protects the latest measurements. Acquisition is independent of the main evaluation and logging loop. See [software architecture](ARCHITECTURE.md).

The device records periodic snapshots in `/logs/monitoring.csv` and operational events in `/logs/events.txt` on LittleFS. The 47-field CSV includes readings, validity flags, sample ages, GPSAM assessments, temporal information, state, alerts and daily light integration. NVS checkpoints provide separate persistent storage. See [data logging](DATA_LOGGING.md) for the schema and export protocol.

The logger does not record every acquisition: each row contains the latest available values. Repeated soil measurements are therefore expected between acquisition cycles.

### 2.3. Data processing and verification

After the trial, the stored records were extracted through the serial interface. The [extraction script](../TErraBuddy/extract_logs.py) stops recording, checks file sizes and framing markers, and exports both files without erasing the device copies.

The previous offline analysis compared recorded values against the GPSAM equations and evaluated uptime, logging intervals, measurement freshness, risk scores, exposure counters, trends, daily light integration and state transitions. The event log provides complementary evidence of lifecycle events. The results below reproduce that analysis; the seven supplied figures provide visual corroboration. Raw logs and processing scripts were not supplied for a fresh numerical audit of this document.

## 3. Results overview

| Metric | Result |
|---|---:|
| Continuous operation | 50.09 h |
| Experimental records | 2,958 |
| Records containing four valid measurements | 100% |
| Unexpected reboots | 0 |
| Mean logging interval | 60.978 s |
| Minimum logging interval | 60.000 s |
| Maximum logging interval | 61.128 s |
| Logging interval standard deviation | 0.304 s |
| Quantifiable instantaneous risk recalculation mismatches | 0 |
| Daily light reconstruction relative error | Approximately 0.053% |
| Active environmental interactions observed | 0 |
| Alert activations during the continuous trial | 0 |

The observed record count is consistent with the effective duration and logging cadence: 2,957 intervals at the reported mean span approximately 50.09 hours. The originally expected 2,880 records assumed exactly 48 hours at 60-second intervals.

These metrics support stable operation in the tested configuration. A valid measurement flag is a software-level indication, not an independent calibration or physical sensor presence check.

## 4. Experimental analysis

### 4.1. Environmental measurements

![Temperature, relative humidity, soil moisture and illuminance over the monitoring experiment](assets/graphs/01_sensors.png)

*Figure 1 — Environmental measurements over approximately 50 hours.*

| Parameter | Minimum | Mean | Maximum |
|---|---:|---:|---:|
| Temperature (°C) | 15.91 | 17.97 | 19.98 |
| Relative air humidity (%) | 52.62 | 63.30 | 72.92 |
| Relative soil moisture (%) | 49.95 | 54.38 | 59.57 |
| Illuminance (lux) | 0 | 22.23 | 135.83 |

Temperature remained within the configured 16–24 °C optimal interval for approximately 99.8% of records. A short cold episode near hour 39.6 crossed the lower boundary. Soil moisture remained within its configured 45–75% interval throughout the trial. Its gradual changes should be interpreted as a relative calibrated index, not volumetric water content.

Air humidity varied throughout the trial but is not scored by the current GPSAM model. Illuminance exhibited alternating periods of darkness and low illumination, with brief peaks. These observations provide a realistic input sequence for testing the acquisition and evaluation pipeline, but the limited temperature and moisture excursions do not exercise severe environmental stress.

### 4.2. Temporal stability and concurrency

![Logging intervals and age of the latest sensor measurements](assets/graphs/06_cadence.png)

*Figure 2 — Logging cadence and sensor freshness.*

Logging intervals cluster around 60 and 61.1 seconds, rather than exactly 60 seconds. The mean exceeds the target by 0.978 s (approximately 1.63%). This is consistent with periodic logging being serviced by the main loop, whose execution and delay introduce scheduling granularity. The plot does not isolate the individual causes of that overhead.

The recurring age patterns remain within approximately 30 s for temperature and light and 300 s for soil moisture, consistent with the independent acquisition periods. Their gradual progression and reset reflect the relative timing of logging and acquisition rather than sensor readings being frozen.

Together with the reported absence of unexpected reboots and the 100% valid snapshot rate, this supports stable concurrent acquisition and logging during the trial. Snapshot-level observations do not prove hard real-time guarantees or exclude every transient failure between logged records.

### 4.3. Mathematical risk evaluation

![Instantaneous risk scores and independent reconstruction of the brief cold episode](assets/graphs/02_risk.png)

*Figure 3 — Instantaneous risks and detailed reconstruction of the cold episode.*

For supported deviations outside the optimal interval, GPSAM calculates the bounded risk score:

$$R=\min\left(100,80\frac{|x-O|}{|C-O|}\right)$$

Here $x$ is the measured value, $O$ the corresponding optimal boundary and $C$ the critical boundary. The result is rounded to the nearest integer; values within the optimal interval receive zero. See [GPSAM](GPSAM.md) for the complete specification.

The independent recalculation reported no mismatches among quantifiable instantaneous risks. The detailed panel shows the reconstructed temperature scores overlapping the logged values, with a maximum of 2. Soil risk remains zero. Although the figure labels the episode as mild cold, scores of 1–2 belong to the implementation's `OPTIMAL` severity band (0–19); they still represent a directional deviation.

Neither temperature nor soil reached the adverse-state entry threshold of 20 or the critical threshold of 80. No combined interactions were activated. Instantaneous low light is deliberately unquantified, not assigned zero risk; daily light exposure is evaluated separately.

This confirms the numerical behaviour of the model on the observed inputs, particularly its response to a small boundary crossing. It does not experimentally verify all severity bands, interaction rules or critical conditions.

### 4.4. Temporal persistence

![Continuous cold exposure and exposure-to-tolerance ratio](assets/graphs/03_persistence.png)

*Figure 4 — Accumulation and reset of exposure during the cold episode.*

The cold episode near hour 39.6 provides a useful check of temporal tracking under real acquisition. Continuous exposure increased to 270 s before returning to zero when the deviation ended. The configured tolerance was 7,200 s, giving:

$$P=\frac{t_{\mathrm{exposure}}}{t_{\mathrm{tolerance}}}=\frac{270}{7200}=0.0375$$

Only 3.75% of the tolerance was consumed. The maximum persistence remained far below the attention threshold of 1, and the risk score remained below the critical threshold. No alert was expected for this episode.

The plotted reset supports the intended distinction between a transient deviation and persistent stress. The exact duration between physical threshold crossings cannot be recovered from periodic samples, and the experiment does not exercise tolerance exhaustion for temperature.

### 4.5. Trend analysis

![Historical trends of temperature, soil moisture and illuminance](assets/graphs/07_trends.png)

*Figure 5 — Historical endpoint-based trends, expressed per hour.*

The trend uses the difference between the oldest and newest valid samples in a historical window:

$$T=\frac{x_{\mathrm{last}}-x_{\mathrm{first}}}{(t_{\mathrm{last}}-t_{\mathrm{first}})/3600}$$

Timestamps in this expression are in seconds. With 16 samples, the nominal windows are 7.5 minutes for temperature and light and 75 minutes for soil moisture.

Temperature trends are generally close to zero, with negative and positive excursions around the cold episode corresponding to cooling and recovery. Light trends change rapidly around illumination transitions. The soil trend exhibits a large initial excursion before settling close to zero; short initial windows can amplify hourly rates, so that excursion alone does not establish an abrupt change in the plant's water status.

Independent reconstruction of soil trends was reported to agree with the recorded values within numerical rounding. Temperature and illuminance are acquired every 30 s but logged approximately every 61 s, so not every internal historical sample is present in the exported CSV. Exact reconstruction of every temperature and light window is therefore not possible from these logs alone. The plots support qualitative consistency, not a complete numerical audit of those two trend series.

### 4.6. Daily light integration

![Daily light accumulation and comparison with the configured minimum](assets/graphs/04_light.png)

*Figure 6 — UTC-aligned light accumulation and completed-day comparison.*

The backend integrates illuminance using trapezoidal integration:

$$E=\sum_{i=1}^{N}\frac{L_{i-1}+L_i}{2}\frac{t_i-t_{i-1}}{3600}$$

Here $L$ is illuminance in lux, $t$ is time in seconds and $E$ is exposure in lux-hours. Intervals crossing UTC midnight are split using linear interpolation. Only complete days with valid coverage are eligible for daily assessment.

The graph shows partial accumulation before the first midnight, a complete integration period for 8 December, and another partial period. The completed valid exposure is retained while the next day's integral starts from zero.

| Metric | Result |
|---|---:|
| Recorded daily exposure | 534.448 lux·h |
| Independently reconstructed exposure | Approximately 534.164 lux·h |
| Absolute difference | 0.284 lux·h |
| Relative reconstruction error | Approximately 0.053% |
| Configured minimum daily exposure | 32,400 lux·h |
| Measured fraction of configured minimum | Approximately 1.65% |
| Required consecutive deficient days | 3 |
| Observed valid deficient days | 1 |

Using the recorded integral as the reference:

$$\varepsilon=\frac{|534.448-534.164|}{534.448}\times100\approx0.0531\%$$

The close agreement supports the numerical integration for the observed complete day. Exact equality is not expected when reconstructing from a lower-frequency log rather than the internal acquisition sequence.

The measured exposure is substantially below the configured minimum, yet the three-day persistence requirement was not met. The daily deficiency therefore did not activate an alert. This demonstrates why cumulative exposure and persistence are separated from instantaneous darkness. The configured minimum and duration are provisional botanical parameters, not scientifically established physiological requirements. Lux-hours are a photometric exposure measure, not a direct measurement of photosynthetic photon dose.

### 4.7. State transitions and alerts

![Consolidated plant state and availability of valid daily light evidence](assets/graphs/05_states.png)

*Figure 7 — State evolution and data coverage.*

| State | Records | Percentage |
|---|---:|---:|
| `UNKNOWN` | 1,788 | 60.45% |
| `HAPPY` | 1,170 | 39.55% |

The integrated backend requires adequate coverage, including a valid previous UTC day, before selecting its default healthy state. During the initial period, instantaneous measurements were available but complete daily evidence was absent, so the state remained `UNKNOWN`.

After the first complete valid day closed, coverage became adequate and the state transitioned to `HAPPY`. The reported transition occurred approximately 60.15 s after day closure, consistent with the 60-second confirmation period. The figure's hourly scale does not independently resolve that short delay. The state remained stable for the remainder of the trial, including the brief cold episode.

`HAPPY` means that no adverse condition is eligible under the current GPSAM thresholds and persistence rules with sufficient coverage. It does not certify physiological health or imply that daily light exposure was optimal. The deficient day had not exhausted its tolerance.

No alert was activated during the continuous trial. This is consistent with the observed low quantified risks and incomplete temporal tolerances. It supports the suppression of unnecessary state changes and alerts in this scenario, but does not demonstrate every hysteresis margin, critical transition, escalation, reminder or recovery path. Automatic nighttime determination was not exercised.

## 5. Persistence and recovery

The following checks were performed **after the continuous experiment** and are not included in its no-alert or no-reboot statistics.

### Deliberate probe disconnection

| Observation | Result |
|---|---|
| Relative soil moisture reading | 0% |
| Risk score | 100 |
| Consolidated state | `THIRSTY` |
| Alert | `DRY_SOIL` activated |

The result demonstrates that an extreme reported soil measurement propagates through GPSAM to a critical state and alert. It also exposes a hardware limitation: disconnection is not equivalent to actual drought, and the analogue probe cannot reliably distinguish physical absence from certain extreme readings. This is a functional stimulus, not a botanical stress experiment.

### Persistent recovery

Reported post-experiment checks included restoration of NVS checkpoints, retention of LittleFS logs, recovery of compatible daily light information and restoration of active alerts without a duplicate `OPENED` event.

The checkpoint preserves the active condition and previously notified severity band, not uninterrupted exposure or elapsed reminder time during downtime. Recent trends, continuous exposure and pending transitions are not reconstructed across reboot. These checks support recovery of the intended persistent information; they do not establish resilience to arbitrary power failures or corrupted storage under all circumstances.

## 6. Unit and integration testing

The [backend test suite](../TErraBuddy/test/README.md) contains 14 independent Arduino sketches covering hardware diagnostics, individual backend modules and integration. The archived suite includes original and reconstructed tests; its complete contents have not been recompiled against the current firmware. All files in the test directory were generated entirely by AI.

| Verification | Historical result or scope |
|---|---|
| Hardware diagnostics | I2C discovery, ADC calibration, combined sensors and OLED checks |
| Individual modules | Data types, acquisition, profiles, instantaneous, temporal and combined risks |
| Integration of Steps 1–5 | 17/17 reported passes and live monitoring |
| Priority management | 18/18 reported passes in desktop C++11 simulation |
| State machine | 20/20 reported passes in desktop C++11 simulation |
| Alert lifecycle | 18/18 reported passes in desktop C++11 simulation |
| Persistence and UTC light | All Step 10 tests reportedly passed on physical ESP32; individual results not supplied |
| Prolonged hardware validation | 50.09-hour trial described in this document |

Deterministic tests cover edge cases that did not arise naturally during prolonged monitoring. Desktop tests exercise algorithmic behaviour independently of hardware; integration and physical ESP32 tests address interactions with actual platform facilities. The autonomous trial complements rather than replaces those tests.

The archived sketches can be prepared from the firmware directory using `python test/prepare_test.py Step07_Priority`, for example. Follow the [test instructions](../TErraBuddy/test/README.md) for compilation and dependencies. Export experimental logs before uploading a new LittleFS image.

The web frontend, HTTP server and WiFi provisioning portal were implemented after this experiment. Their validation is documented separately in [frontend validation](../frontend/VALIDATION.md) and [embedded frontend validation](../frontend/EMBEDDED_VALIDATION.md). The trial did use WiFi-based UTC synchronisation; it did not test the later web and provisioning infrastructure.

## 7. Experimental limitations

- Only one species and one monitoring configuration were observed. Botanical thresholds, tolerances and GPSAM coefficients remain provisional (see [botanical profiles](BOTANICAL_PROFILES.md)).
- Only one complete valid UTC day was obtained; the three-consecutive-day deficiency rule could not be exercised fully.
- Severe risks, all environmental interactions and all state and alert lifecycle paths were not observed during continuous monitoring.
- Relative soil moisture is a calibrated index, not volumetric water content. Calibration is provisional (10-bit ADC references 1023 dry and 365 wet), and physical probe disconnection is not reliably detectable.
- Validity flags do not independently establish sensor accuracy or physical presence. No external reference-instrument comparison is documented.
- Logging frequency limits exact reconstruction of some historical windows and cannot reveal every transient acquisition event.
- The experiment predates web integration and the WiFi provisioning portal; automatic night detection was not exercised.
- Exact firmware revision and complete physical setup details remain unconfirmed.
- Mathematical agreement with GPSAM does not establish its scientific validity as a physiological stress indicator. No independent physiological measurements are reported.

## 8. Reproducibility

The experimental materials retained outside the main source tree comprise the original monitoring CSV, event log, processing scripts, Gnuplot scripts and generated figures. The seven figures are included in [the documentation assets](assets/graphs/).

A downloadable experimental archive is planned for distribution through GitHub Releases. No public download link is currently available. Reproduction should use the original firmware revision and botanical profile, preserve the raw logs, reconstruct the equations independently and compare only samples and intervals supported by the recorded data.

The exact firmware revision and processing scripts should be included or identified when publishing that archive. Until then, the numerical findings are reported results of the previous analysis rather than a newly reproduced audit.

## 9. Conclusions

TErraBuddy demonstrated stable autonomous operation over 50.09 hours on real ESP32 hardware, with 2,958 recorded snapshots, no reported unexpected reboots and valid readings for all four monitored parameters in every recorded snapshot. The observed logging cadence and freshness patterns support the intended concurrent acquisition architecture.

The independent risk reconstruction produced no mismatches for quantifiable instantaneous assessments, and the completed-day light integral was reconstructed with approximately 0.053% relative error. The transient cold episode, daily evidence acquisition and consolidated state transition behaved consistently with the specified GPSAM rules. Post-experiment checks additionally support critical alert activation and restoration of persistent checkpoints.

These findings establish functional stability and mathematical consistency within the conditions exercised. They provide a sound engineering basis for further backend and interface development, while broader environmental testing, exact reproducibility, sensor calibration and independent biological validation remain necessary before interpreting GPSAM as a scientifically validated measure of plant stress.