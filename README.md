# TErraBuddy

**Autonomous plant monitoring and environmental risk assessment on ESP32**

English · [Español](README.es.md)

![C++](https://img.shields.io/badge/C%2B%2B-embedded-00599C) ![ESP32](https://img.shields.io/badge/ESP32-MCU-333333) ![FreeRTOS](https://img.shields.io/badge/FreeRTOS-concurrency-16803C) ![Arduino](https://img.shields.io/badge/Arduino-framework-00878F)

## Overview

TErraBuddy is an embedded plant monitoring system that interprets environmental measurements according to species-specific requirements. Rather than simply displaying sensor values, it estimates environmental risk, tracks persistent deviations and determines which conditions require attention.

The backend combines concurrent acquisition, a configurable risk model, a stable plant state machine and independent alert lifecycles, with persistent checkpoints and autonomous experimental logging.

> **Prototype photographs:** pending. The current OLED interface is a diagnostic tool, not the final user interface.

## Development status

| Area | Status |
|---|---|
| GPSAM backend, Steps 1–10 | Implemented and operational |
| NVS persistence and UTC light integration | Development tests reported successful on ESP32 |
| Autonomous 48-hour trial | In progress; results pending |
| Archived test suite | Recompilation against current firmware pending |
| Final frontend, web server and Telegram | Planned |
| Automatic nighttime detection | Planned |

## Main features

- **Concurrent acquisition:** three periodic FreeRTOS tasks, shared I2C bus synchronisation and thread-safe snapshots.
- **Species-specific configuration:** ten initial versioned JSON profiles, loaded from LittleFS without changing the evaluation logic.
- **GPSAM:** individual and combined environmental risks, continuous exposure, historical trends and daily light integration.
- **Decision logic:** dynamic lexicographic priorities, state hysteresis and independent alert activation, escalation, reminders and recovery.
- **Persistent storage:** profile selection, hourly records, daily light and alert checkpoints protected by schema and integrity checks.
- **Autonomous validation:** periodic CSV records, event logs, serial extraction and OLED diagnostics.
- **Dual time references:** monotonic timing for control logic and SNTP-derived UTC for dated records and daily boundaries.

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

## Software architecture

```mermaid
flowchart TD
  S[Sensors / FreeRTOS] --> E[Individual risk and history]
  P[JSON botanical profile] --> E
  E --> T[Temporal assessment]
  T --> C[Combined risks]
  S --> D[UTC daily light]
  P --> D
  D --> DT[Daily temporal assessment]
  C --> Q[Dynamic priority]
  DT --> Q
  Q --> M[Plant state]
  C --> A[Independent alerts]
  DT --> A
  S --> N[NVS checkpoints]
  D --> N
  A --> N
  M --> L[LittleFS logs]
  A --> L
  C --> L
  S --> L
  S --> O[OLED diagnostics]
```

Daily light assessments enter priorities and alerts separately from instantaneous interactions. The main sketch coordinates all modules. Instantaneous evaluation can continue without WiFi.

[Detailed architecture and interfaces](docs/ARCHITECTURE.md)

## GPSAM

The **Generalized Plant Stress Assessment Model** is a project-specific engineering heuristic. It estimates environmental risks using botanical thresholds, temporal persistence, trends and interactions, then ranks conditions to determine plant states and alerts. It is not a scientifically validated physiological stress model.

For supported deviations outside the optimal interval:

$$R=\min\left(100,80\frac{|x-O|}{|C-O|}\right)$$

Here $x$ is the measured value, $O$ the corresponding optimal boundary and $C$ the critical boundary. The risk is zero within the optimal interval, 80 at the critical boundary and capped at 100.

For example, with hypothetical upper limits of 25 °C (optimal) and 35 °C (critical), a measurement of 30 °C gives a score of **40/100**. These values illustrate the model, not a particular species.

Unknown severity is preserved rather than replaced with a fabricated score. Air humidity is monitored but not scored; light deficiency is assessed through daily exposure.

[Full mathematical specification](docs/GPSAM.md)

## Hardware

| Component | Purpose | Sampling |
|---|---|---|
| ESP32 | Controller | — |
| SHT3X | Temperature and relative air humidity | 30 s |
| BH1750 | Illuminance | 30 s |
| YL-69 | Relative calibrated soil moisture | 300 s |
| SH1107 OLED | 128×128 hardware diagnostics | ~1 s refresh |

Soil calibration remains provisional. Its percentage is a relative index, not volumetric water content, and ADC validity cannot establish probe presence.

[Wiring, dependencies and calibration](docs/HARDWARE.md)

## Quick start

1. Install Arduino IDE with ESP32 board support, ArduinoJson 7, Adafruit SHT31, BH1750 and U8g2.
2. Open `TErraBuddy/TErraBuddy.ino`. Check GPIO assignments and calibration in [`Config.h`](TErraBuddy/src/include/Config.h), and configure `PROFILE_OVERRIDE`, `SOIL_READY` and optional WiFi credentials. The fallback profile is `boston_fern`.
3. Upload the botanical catalogue using the [LittleFS procedure](docs/BOTANICAL_PROFILES.md#uploading-the-catalogue-to-esp32-flash).
4. Compile and upload the firmware for the selected ESP32 board and partition configuration.
5. Open serial at 115200 baud and verify the OLED and log status.

**Important:** never commit real WiFi credentials. Export existing logs before uploading a new LittleFS image. Do not flash test firmware during an autonomous trial.

[Detailed setup](docs/HARDWARE.md#setup-and-operation) · [Log extraction](docs/DATA_LOGGING.md#export-procedure)

## Testing and validation

The [test suite](TErraBuddy/test/README.md) contains 14 independent Arduino sketches for hardware, individual modules and integration. Historical development reports include 18/18 priority checks, 20/20 state checks and 18/18 alert checks on desktop C++11, plus successful Step 10 tests on ESP32. The reorganised archive has not been fully recompiled against the current firmware; it is not a new execution report.

A 48-hour autonomous trial with a Boston fern is underway, targeting approximately 2,880 periodic records. Results are pending. This trial assesses software and hardware operation, not scientific validation of GPSAM.

[Testing procedure and experimental methodology](docs/VALIDATION.md)

## Development methodology

TErraBuddy applies **Spec-Driven Development (SDD)** principles with AI-assisted, multi-agent development. Module behaviour is specified before implementation, then reviewed, tested and documented incrementally.

The human developer makes architectural and technical decisions and collaborates on backend programming. Five specialised agents assist with programming, documentation, botanical expertise, research and frontend development. The entire `test/` directory, including its sketches, helper and README, was generated **100% by AI**. This attribution does not extend to the collaboratively developed backend.

[Workflow, responsibilities and provenance](docs/DEVELOPMENT.md)

## Documentation

| Guide | Contents |
|---|---|
| [Architecture](docs/ARCHITECTURE.md) | Modules, interfaces, concurrency and data flow |
| [GPSAM](docs/GPSAM.md) | Equations, interactions, priorities, states and alerts |
| [Hardware](docs/HARDWARE.md) | Wiring, dependencies, calibration and setup |
| [Botanical profiles](docs/BOTANICAL_PROFILES.md) | JSON schema, confidence and catalogue upload |
| [Storage](docs/STORAGE.md) | NVS layout, CRC32, recovery and checkpoints |
| [Data logging](docs/DATA_LOGGING.md) | 47-field CSV dictionary, commands and export |
| [Validation](docs/VALIDATION.md) | Tests, reproducibility and experiment results |
| [Development](docs/DEVELOPMENT.md) | SDD, AI roles and incremental workflow |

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

## Roadmap

- [x] Sensor acquisition and botanical catalogue
- [x] GPSAM risk evaluation, history and interactions
- [x] Dynamic priorities, state machine and alerts
- [x] Persistent storage, UTC integration and diagnostics
- [x] Autonomous logging infrastructure
- [ ] Complete the 48-hour experiment and analyse logs
- [ ] Recompile the archived test suite and refine calibration
- [ ] Automatic nighttime detection
- [ ] Final frontend, ESP32 web server and Telegram integration
- [ ] Further botanical and scientific validation

## Licence

Pending selection.