# Software architecture

[Project README](../README.md) · [Documentation index](../README.md#documentation)

## Technology stack

| Technology | Role |
|---|---|
| C++ / Arduino / ESP32 | Embedded firmware and hardware integration |
| FreeRTOS | Concurrent sensor acquisition and synchronisation |
| I2C / ADC | Digital and analogue sensor interfaces |
| ArduinoJson / JSON | Botanical profiles and management requests |
| LittleFS | Botanical catalogue, web assets and experimental logs |
| NVS / Preferences | Monitoring checkpoints, WiFi credentials and device settings |
| WiFi / SNTP | Local network access and UTC time synchronisation |
| ESP-IDF HTTP server | Embedded HTTP API and static asset delivery |
| U8g2 | OLED rendering |
| HTML / CSS / JavaScript | Browser-based monitoring and configuration |
| Node.js / esbuild | Frontend build and minification |
| Python / PySerial / Playwright | Development tools, log extraction and automated validation |

## System architecture

```mermaid
flowchart TD
    S[Sensors] --> ACQ[SensorManager / FreeRTOS]
    ACQ --> E[GPSAM evaluation]
    FS[(LittleFS)] --> P[Botanical profiles]
    P --> E
    CLOCK[SNTP / UTC and local time] --> E
    E --> PUB[MonitoringPublisher]
    E --> OLED[OLED display]
    E --> NVS[(NVS checkpoints)]
    E --> LOG[Optional DataLogger]
    LOG --> FS
    PUB --> JSON[MonitoringJson]
    JSON --> HTTP[WebApi / HTTP server]
    FS --> HTTP
    HTTP --> UI[Browser interface]
    UI -->|Management requests| API[ManagementApi]
    API --> CMD[Context mailbox / device settings]
    CMD --> OWNER[Main loop / backend owner]
    OWNER --> P
    OWNER --> E
    WIFI[WifiProvisioner] --> HTTP
    WIFI --> CLOCK
```

The main sketch, [`TErraBuddy.ino`](../TErraBuddy/TErraBuddy.ino), coordinates the firmware lifecycle and owns the evaluation pipeline. Acquisition tasks and the HTTP server operate concurrently. The server reads a coherent published snapshot and forwards configuration changes to the backend owner rather than modifying GPSAM state directly.

The monitoring pipeline does not depend on the browser being connected or experimental logging being enabled. Instantaneous evaluation can continue without WiFi; UTC-dependent calculations and automatic nighttime detection require a valid clock.

## GPSAM processing pipeline

```mermaid
flowchart TD
    S[Sensor snapshot] --> V[Validity and freshness checks]
    V --> R[RiskEvaluator]
    V --> H[HistoryManager]
    V --> U[UtcLightTracker]
    P[Active botanical profile] --> R
    P --> H
    P --> T[TemporalEvaluator]
    P --> U
    R --> T
    H --> T
    T --> C[CombinedRiskEvaluator]
    U --> D[Daily temporal assessment]
    C --> Q[PriorityManager]
    D --> Q
    C --> A[AlertManager]
    D --> A
    V --> ND[NightDetector]
    CLK[UTC clock] --> U
    CLK --> ND
    TZ[Local timezone] --> ND
    Q --> M[StateManager]
    ND --> M
    D --> CV[Coverage checks]
    R --> CV
    CV --> M
    M --> OUT[Monitoring snapshot / display]
    A --> OUT
    C --> OUT
    D --> OUT
```

GPSAM combines instantaneous risk, temporal persistence, environmental interactions and dynamic priorities. Daily light enters priority and alert evaluation separately from instantaneous interactions. Air humidity is monitored but is not assigned a numerical risk score. Unknown measurements and thresholds remain explicit instead of being replaced by assumed values.

The state machine applies hysteresis and transition confirmation. Independent alert lifecycles allow multiple environmental conditions to require attention simultaneously. Automatic nighttime detection combines local time and sustained low illumination; it does not override environmental risks that require attention.

See [GPSAM](GPSAM.md) for the mathematical model, coverage rules, state transitions and limitations. GPSAM is an engineering heuristic, not a scientifically validated physiological stress model.

## Firmware modules

### Acquisition and evaluation

| Module | Responsibility |
|---|---|
| [`SensorManager`](../TErraBuddy/src/SensorManager.cpp) | Concurrent sensor acquisition, calibration, filtering and validity checks. |
| [`ProfileStore`](../TErraBuddy/src/ProfileStore.cpp) | Loading botanical profiles from LittleFS. |
| [`ProfileCodec`](../TErraBuddy/src/ProfileCodec.cpp) | Decoding and validating botanical profile definitions. |
| [`HistoryManager`](../TErraBuddy/src/HistoryManager.cpp) | Circular buffers, statistics, trends and continuous exposure durations. |
| [`RiskEvaluator`](../TErraBuddy/src/RiskEvaluator.cpp) | Individual environmental risk assessment. |
| [`TemporalEvaluator`](../TErraBuddy/src/TemporalEvaluator.cpp) | Comparison of exposure durations with botanical tolerances. |
| [`UtcLightTracker`](../TErraBuddy/src/UtcLightTracker.cpp) | UTC-aligned daily light integration and consecutive-day tracking. |
| [`CombinedRiskEvaluator`](../TErraBuddy/src/CombinedRiskEvaluator.cpp) | Environmental interactions and adjusted risk scores. |
| [`PriorityManager`](../TErraBuddy/src/PriorityManager.cpp) | Dynamic ranking of environmental deviations. |
| [`StateManager`](../TErraBuddy/src/StateManager.cpp) | Plant states, hysteresis and transition confirmation. |
| [`NightDetector`](../TErraBuddy/src/NightDetector.cpp) | Nighttime detection using local time and measured illumination. |
| [`AlertManager`](../TErraBuddy/src/AlertManager.cpp) | Independent alert lifecycles and events. |

`HistoryManager` tracks rolling statistics and continuous threshold exposure. `UtcLightTracker` integrates daily light exposure across UTC boundaries in both the firmware and the temporal validation sketches.

### Configuration, persistence and presentation

| Module | Responsibility |
|---|---|
| [`Catalogue`](../TErraBuddy/src/Catalogue.cpp) | Built-in catalogue access and validation of custom profiles. |
| [`SessionContext`](../TErraBuddy/src/SessionContext.cpp) | Volatile active profile, plant name, context identity and command mailbox. |
| [`ContextTransition`](../TErraBuddy/src/ContextTransition.cpp) | Owner-controlled context changes and reset of incompatible monitoring history. |
| [`StorageManager`](../TErraBuddy/src/StorageManager.cpp) | Versioned and integrity-checked monitoring checkpoints in NVS. |
| [`FilesystemAccess`](../TErraBuddy/src/FilesystemAccess.cpp) | Synchronised access to the shared filesystem. |
| [`DataLogger`](../TErraBuddy/src/DataLogger.cpp) | Optional experimental records, events, context metadata and serial export. |
| [`DiagnosticDisplay`](../TErraBuddy/src/DiagnosticDisplay.cpp) | OLED diagnostics and hardware display access. |
| [`PlantFaceController`](../TErraBuddy/src/faces/PlantFaceController.cpp) | Nine animated OLED expressions representing GPSAM states. |
| [`MonitoringPublisher`](../TErraBuddy/src/MonitoringPublisher.cpp) | Coherent publication of evaluated monitoring snapshots. |
| [`MonitoringJson`](../TErraBuddy/src/MonitoringJson.cpp) | Bounded JSON serialisation of monitoring and device information. |
| [`WebApi`](../TErraBuddy/src/WebApi.cpp) | Local HTTP server, monitoring endpoints and static asset delivery. |
| [`ManagementApi`](../TErraBuddy/src/ManagementApi.cpp) | Catalogue, preferences, context operations and device settings endpoints. |
| [`WifiProvisioner`](../TErraBuddy/src/WifiProvisioner.cpp) | WiFi configuration, connection and provisioning lifecycle. |
| [`WifiForm`](../TErraBuddy/src/WifiForm.cpp) | Parsing and validation of provisioning form input. |
| [`DeviceSettings`](../TErraBuddy/src/include/DeviceSettings.h) | Timezone selection and coordinated device configuration actions. |
| [`TErraBuddy.ino`](../TErraBuddy/TErraBuddy.ino) | Initialisation, evaluation ownership and integration of all subsystems. |

Public interfaces and shared types are located in [`src/include/`](../TErraBuddy/src/include/). GPIO assignments, sampling periods and calibration are centralised in [`Config.h`](../TErraBuddy/src/include/Config.h).

## Sensors and acquisition

Three independent FreeRTOS tasks perform periodic acquisition using `vTaskDelayUntil()`. `SensorManager::getSnapshot()` returns a copy of the latest readings.

| Sensor | Measurements | Sampling period | Freshness limit |
|---|---|---|---|
| SHT3X | Temperature (°C), relative air humidity (%) | 30 s | 45 s |
| BH1750 | Illuminance (lux) | 30 s | 45 s |
| Analogue soil sensor | Relative calibrated soil moisture (%) | 300 s | 450 s |

Temperature and air humidity are acquired together and share a timestamp. A snapshot contains the latest reading of each parameter, not necessarily simultaneous measurements. Freshness limits are 1.5 times the corresponding sampling period.

Soil moisture is calculated from averaged ADC samples, mapped between dry and wet calibration values and clamped to 0–100%. This is a relative calibrated index, not volumetric water content. A numerically valid ADC reading does not establish that the probe is physically connected.

Invalid or stale readings are excluded from evaluation and break continuous exposure tracking. The web interface distinguishes initial acquisition, invalid readings, stale readings and disabled measurements.

## Concurrency and ownership

```mermaid
flowchart LR
    T[SHT3X task] --> B[I2C mutex]
    L[BH1750 task] --> B
    OLED[OLED transfer] --> B
    T --> SM[Sensor snapshot mutex]
    L --> SM
    ADC[ADC task] --> SM
    SM --> OWNER[Main loop / backend owner]
    OWNER --> GPSAM[GPSAM state and history]
    GPSAM --> PUB[Published snapshot / short critical section]
    PUB --> HTTP[HTTP server task]
    HTTP --> MB[Context command mailbox]
    MB --> OWNER
    HTTP --> FM[Filesystem mutex]
    OWNER --> FM
    FM --> FS[(LittleFS)]
```

The sensor snapshot mutex protects shared readings, while a separate I2C mutex serialises physical bus access, including OLED transfers. The acquisition tasks use the configured priority and stack settings. The main loop owns mutable GPSAM history, daily integration, state and alert data; `HistoryManager` therefore does not require its own mutex.

`MonitoringPublisher` copies a fixed-size evaluated snapshot under a short critical section. JSON serialisation, filesystem access and network I/O occur outside this section. The HTTP task does not run the risk model. A stale published snapshot is rejected rather than presented as current data.

Management requests enter a bounded mailbox. The owner applies accepted changes at a controlled evaluation boundary and publishes their result. The filesystem mutex coordinates access by catalogue loading, web asset delivery and experimental logging.

A dedicated FreeRTOS OLED task owns the framebuffer and animation controller, receiving display requests from the main loop. It targets 20 FPS on the shared 400 kHz I2C bus, skipping transfers when the bus is busy. See [OLED animations](OLED_ANIMATIONS.md).

## Data model and resource constraints

The firmware uses strongly typed enumerations, fixed-size structures, explicit validity flags and confidence levels (`UNKNOWN`, `ESTIMATED`, `DOCUMENTED`). Core assessment types are separated from hardware acquisition.

| Data types | Purpose |
|---|---|
| `SensorReading`, `SensorSnapshot` | Individual measurements and latest readings. |
| `Threshold`, `ParameterLimits`, `PlantProfile` | Species-specific requirements and threshold confidence. |
| `ParameterHistory` | Historical statistics, trends and continuous exposure durations. |
| `RiskAssessment`, `TemporalAssessment`, `CombinedAssessment` | Instantaneous, temporal and interaction-adjusted assessments. |
| `PriorityAssessment`, `StateAssessment`, `AlertStatus` | Ranked conditions, plant state and independent alerts. |
| `MonitoringSnapshot` | Coherent published readings, assessments, context and device status. |
| `ContextCommand`, `ContextOperation` | Bounded configuration commands and operation results. |

The evaluation pipeline uses bounded collections, including 16 historical samples per tracked parameter, three environmental interactions, four ranked conditions, seven alerts and 24 hourly checkpoint records. JSON loading and hardware libraries may allocate memory; the entire firmware is not allocation-free.

The web frontend is minified to reduce LittleFS consumption. Experimental logs have bounded growth and free-space checks. Nominal file-size budgets do not include all filesystem overhead, so configured logging limits must not be interpreted as guaranteed usable capacity.

## Monitoring contexts and persistence

A monitoring context identifies the active botanical profile and its associated evaluation history. The context includes a boot identifier, generation, configuration revision and profile hash. Built-in species and custom definitions use the same GPSAM evaluation pipeline.

Changing species or explicitly starting a new context invalidates incompatible checkpoints and resets history, daily exposure, pending states, alerts and nighttime detection. New measurements are required before the new context is evaluated. This prevents readings and accumulated exposure from the previous profile from influencing the new one.

The active custom definition, runtime species selection and personalised plant name are volatile. A reboot restores the configured default profile and name. Renaming a plant changes its configuration revision without resetting its monitoring history. Temporary monitoring contexts do not overwrite the default profile's monitoring checkpoint.

| Storage | Contents | Lifetime |
|---|---|---|
| RAM | Sensor snapshots, assessment history, active context and personalised name | Current execution |
| NVS | Compatible monitoring checkpoints, WiFi credentials and timezone | Across reboots |
| LittleFS `/plants/` | Built-in botanical JSON profiles | Installed filesystem image |
| LittleFS `/www/` | Production web assets | Installed filesystem image |
| LittleFS `/logs/` | Optional experimental measurements, events and context metadata | Until exported and cleared or filesystem replaced |
| Browser local storage | Local watering reminder | Browser-specific |

`StorageManager` and `DataLogger` serve different purposes. Checkpoints support recovery of compatible monitoring information; experimental logs provide evidence for analysis and are not required by GPSAM. Logging is disabled by default and can be controlled through serial commands. See [data logging](DATA_LOGGING.md) and [botanical profiles](BOTANICAL_PROFILES.md).

## Local web interface

The ESP32 serves the production frontend from LittleFS. The browser uses HTML, CSS and JavaScript without a separate application server. It polls the monitoring API, displays the backend's results and submits configuration requests. The nine facial expressions represent backend states; expression previews are independent of live monitoring.

| Endpoint | Method | Purpose |
|---|---|---|
| `/api/v1/monitoring` | GET | Coherent measurements, risks, daily light, state and alerts |
| `/api/v1/device` | GET | Device capabilities, connectivity and resources |
| `/api/v1/display` | GET | Physical display status |
| `/api/v1/profiles` | GET | Built-in catalogue and active context |
| `/api/v1/profiles/{slug}` | GET | Botanical profile details |
| `/api/v1/active-profile` | PUT | Select a built-in species or restart a context |
| `/api/v1/custom-profiles` | POST | Validate and activate a custom profile |
| `/api/v1/preferences` | GET / PATCH | Read or change the plant name |
| `/api/v1/operations/{id}` | GET | Track queued context operations |
| `/api/v1/settings` | GET / POST | Timezone, WiFi changes and factory reset |

Mutating context requests include the expected boot identifier, generation and revision. Accepted requests are queued; acceptance is not equivalent to completion. The frontend observes operation results before treating a change as successful.

The HTTP server is intended for trusted local networks. Host and origin validation, bounded requests and a static asset allowlist constrain access, but they do not constitute user authentication or encrypted transport. The firmware should not be exposed directly to the public Internet.

The mock server provides simulated scenarios for development and testing without an ESP32. The source frontend is located in `frontend/src/`; the build produces deployable assets in `TErraBuddy/data/www/`. See the [frontend guide](../frontend/README.md) and [deployment guide](DEPLOYMENT.md).

## Time references and network provisioning

Monotonic milliseconds govern scheduling, freshness, temporal persistence and state transitions. SNTP provides UTC for dated records and complete-day light integration. The configured local timezone is used for nighttime detection and local clock presentation, not for changing UTC daily-light boundaries.

WiFi provisioning uses a temporary protected access point when network configuration is required. Credentials are stored in NVS after successful connection; they do not need to be embedded in the source code. Device settings allow a timezone change, network reconfiguration and factory reset. These actions are coordinated with the backend owner.

If the network or clock becomes unavailable, instantaneous assessment can continue while time-dependent results remain explicitly unavailable when their prerequisites are not met.

## Repository structure

```text
.
├── README.md
├── README.es.md
├── LICENSE
├── docs/                 # Technical guides and figures
├── frontend/
│   ├── src/              # Editable web source
│   ├── fixtures/         # Simulated monitoring scenarios
│   └── tools/            # Build, mock server and development utilities
├── TErraBuddy/
│   ├── data/
│   │   ├── plants/       # Botanical catalogue
│   │   └── www/          # Production web assets
│   ├── src/              # Firmware implementations
│   │   ├── faces/        # OLED animations
│   │   └── include/      # Headers and configuration
│   └── TErraBuddy.ino    # Main firmware sketch
├── test/
│   ├── backend/          # Host-based firmware tests
│   ├── frontend/         # Browser and mock server tests
│   ├── gpsam/            # Incremental GPSAM sketches
│   ├── hardware/         # Physical hardware checks
│   ├── wifi/             # Provisioning tests
│   └── prepare_test.py
└── tools/
    └── extract_logs.py   # Experimental data extraction
```

The inner `TErraBuddy/` directory contains the deployable firmware and filesystem assets. Development dependencies and test infrastructure are kept outside the production sketch. The repository retains both editable and prebuilt frontend assets so normal deployment does not require Node.js.

See [validation](VALIDATION.md) for test coverage, experimental results and limitations, and [development methodology](DEVELOPMENT.md) for the SDD workflow.
