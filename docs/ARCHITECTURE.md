# Software architecture

[Project README](../README.md) · [Documentation index](../README.md#documentation)

## Technology stack

| Technology | Role |
|---|---|
| C++ / Arduino / ESP32 | Embedded firmware and hardware integration |
| FreeRTOS | Concurrent acquisition and synchronisation |
| I2C / ADC | Digital and analog sensor interfaces |
| ArduinoJson / JSON / LittleFS | Botanical profiles and filesystem |
| NVS / Preferences | Persistent checkpoints |
| WiFi / SNTP | UTC time synchronisation |
| U8g2 | OLED diagnostic display |
| Python / PySerial | Test preparation and serial log extraction |

## Integrated processing pipeline

```mermaid
flowchart TD
  S[SensorManager] --> H[HistoryManager]
  S --> R[RiskEvaluator]
  P[ProfileStore] --> H & R & T & U
  H --> T[TemporalEvaluator]
  R --> T
  S --> U[UtcLightTracker]
  W[SNTP / UTC] --> U
  U --> D[Daily temporal assessment]
  T --> C[CombinedRiskEvaluator]
  C --> Q[PriorityManager]
  D --> Q
  Q --> M[StateManager]
  C --> A[AlertManager]
  D --> A
  S --> O[DiagnosticDisplay]
  U --> N[StorageManager / NVS]
  A --> N
  S --> N
  S --> L[DataLogger / LittleFS]
  C --> L
  Q --> L
  M --> L
  A --> L
  U --> L
```

The main sketch coordinates the pipeline. Daily light enters priority and alert evaluation separately, not the instantaneous interaction evaluator. `DailyLightTracker` in `HistoryManager` is retained for explicit-boundary historical tests; the integrated sketch uses `UtcLightTracker`.

## Modules

| Module | Responsibility |
| --- | --- |
| [`SensorManager`](../TErraBuddy/src/SensorManager.cpp) | Sensor acquisition, calibration, filtering and validation. |
| [`ProfileStore`](../TErraBuddy/src/ProfileStore.cpp) | Loading and validation of JSON botanical profiles from LittleFS. |
| [`HistoryManager`](../TErraBuddy/src/HistoryManager.cpp) | Circular buffers, historical statistics, trends and continuous exposure durations. |
| [`DailyLightTracker`](../TErraBuddy/src/HistoryManager.cpp) | Historical test implementation: explicit day boundaries and consecutive-day tracking (within [`HistoryManager`](../TErraBuddy/src/HistoryManager.cpp) files). |
| [`TemporalEvaluator`](../TErraBuddy/src/TemporalEvaluator.cpp) | Comparison of exposure durations against botanical tolerances. |
| [`RiskEvaluator`](../TErraBuddy/src/RiskEvaluator.cpp) | Individual GPSAM risk assessment for each parameter (0–100). |
| [`CombinedRiskEvaluator`](../TErraBuddy/src/CombinedRiskEvaluator.cpp) | Evaluation of environmental interactions and adjusted risk scores. |
| [`PriorityManager`](../TErraBuddy/src/PriorityManager.cpp) | Dynamic ranking of environmental deviations by severity and temporal criteria. |
| [`StateManager`](../TErraBuddy/src/StateManager.cpp) | Consolidation of plant states through hysteresis and transition confirmation. |
| [`AlertManager`](../TErraBuddy/src/AlertManager.cpp) | Independent alert lifecycles and event generation. |
| [`StorageManager`](../TErraBuddy/src/StorageManager.cpp) | Versioned NVS checkpoints and profile selection. |
| [`UtcLightTracker`](../TErraBuddy/src/UtcLightTracker.cpp) | UTC-aligned daily light integration. |
| [`DataLogger`](../TErraBuddy/src/DataLogger.cpp) | Autonomous LittleFS logs and serial export. |
| [`DiagnosticDisplay`](../TErraBuddy/src/DiagnosticDisplay.cpp) | Temporary OLED hardware diagnostics. |
| [`TErraBuddy.ino`](../TErraBuddy/TErraBuddy.ino) | Integrated 48-hour validation sketch. |

## Sensors and acquisition

[`SensorManager`](../TErraBuddy/src/SensorManager.cpp) encapsulates hardware access and exposes the latest measurements through `getSnapshot()`. Three independent FreeRTOS tasks perform periodic acquisition using `vTaskDelayUntil()`.

| Sensor | Measurements | Sampling period |
| --- | --- | --- |
| SHT3X | Temperature (°C), relative air humidity (%) | 30 s |
| BH1750 | Illuminance (lux) | 30 s |
| Analog soil sensor | Calibrated relative moisture (%) | 300 s |

- The I2C mutex serialises bus access; the snapshot mutex protects reading and updating the shared snapshot. `getI2CMutex()` exposes the bus mutex for cooperating modules.
- Temperature and air humidity are acquired together and share a timestamp. Timestamps use `millis()` (milliseconds since boot). A snapshot contains the latest reading of each parameter, not necessarily simultaneous measurements.
- Soil moisture is calculated from the average of 16 ADC samples, mapped between the dry and wet calibration values and clamped to 0–100%. This is a relative calibrated index, not volumetric water content.
- Temperature, air humidity and light readings are validated. Soil readings are currently always marked valid.
- [`Config.h`](../TErraBuddy/src/include/Config.h) centralises GPIO assignments, I2C addresses, sampling periods, soil calibration and FreeRTOS task settings.

## Backend integration

[`TErraBuddy.ino`](../TErraBuddy/TErraBuddy.ino) loads the profile and checkpoint, starts optional WiFi/SNTP, sensor tasks and diagnostics, then evaluates fresh readings through history, instantaneous and temporal risks, daily light, combined risk, priorities, states and alerts. It logs and persists results. The loop delays 1000 ms, so diagnostic refresh is approximate. Coverage requires valid quantified temperature and soil risk, valid light with a quantified or below-optimal assessment, and an available previous valid daily assessment. Night is passed as `false`; automatic night detection is not implemented.

## Data model

The backend defines its core data types independently of hardware drivers and Arduino-specific libraries. It uses strongly typed enumerations, fixed-size data structures, explicit validity flags and confidence levels (`UNKNOWN`, `ESTIMATED`, `DOCUMENTED`).

| Data types | Purpose |
| --- | --- |
| `SensorReading`, `SensorSnapshot` | Individual measurements and snapshots of the four monitored parameters. |
| `Threshold`, `ParameterLimits`, `PlantProfile` | Species-specific optimal and critical limits, threshold confidence and daily light requirements. |
| `ParameterHistory`, `DailyLightExposure` | Historical statistics, trends, exposure durations and accumulated daily light in lux-hours. |
| `RiskAssessment` | Individual risk score, severity, deviation, urgency, damage speed, exposure duration, trend and confidence. |
| `PlantStatus` | Global plant state, three individual risk assessments, dominant risk and night indicator. |

## Concurrency and interfaces

```mermaid
flowchart LR
  T[SHT3X task] --> B[I2C mutex]
  L[BH1750 task] --> B
  O[OLED transfer] --> B
  T --> M[Snapshot mutex]
  L --> M
  A[ADC task] --> M
  M --> S[getSnapshot copy]
  S --> E[Main loop]
```

The sensor tasks use priority 1 and stack setting 4096. Main-loop consumers use a copied snapshot; the I2C bus is locked separately. Freshness limits are 1.5 times the sampling period (45 s for temperature, humidity and light; 450 s for soil). Invalid inputs explicitly break history continuity. `HistoryManager` has no internal mutex; the integrated main loop owns evaluation and logging. Evaluators are stateless except history, daily integration, state and alert lifecycle managers. Fixed arrays hold 16 samples per tracked parameter, three interactions, four ranked conditions, seven alerts and 24 hourly records. JSON loading and hardware libraries may allocate memory; the entire firmware is not allocation-free.

See [GPSAM](GPSAM.md), [storage](STORAGE.md) and [logging](DATA_LOGGING.md) for algorithm and interface details. UTC is used for dated records and daily boundaries; monotonic milliseconds govern scheduling and temporal logic.

## Repository structure

```text
.
├── README.md
├── README.es.md
├── docs/                 # Technical guides
└── TErraBuddy/
    ├── data/plants/      # Botanical catalogue
    ├── src/include/      # Public headers and configuration
    ├── src/              # Backend implementations
    ├── test/             # Independent test sketches
    ├── extract_logs.py
    └── TErraBuddy.ino    # Integrated validation firmware
```
