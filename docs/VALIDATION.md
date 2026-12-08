# Testing and experimental validation

[Project README](../README.md) · [Documentation index](../README.md#documentation)

A 48-hour autonomous trial with the Boston fern reference plant, powered by a USB charger, has been initiated. Initial diagnostics, UTC availability and cleared logs were reported. Approximately 2,880 periodic records are expected, subject to uptime, scheduling and storage limits.

| Verification | Reported result |
| --- | --- |
| Priority management | 18/18 desktop C++11 tests passed |
| State machine | 20/20 desktop C++11 tests passed |
| Alerts | 18/18 desktop C++11 tests passed |
| Persistence and UTC light | All tests reportedly passed on ESP32; individual results not supplied |
| 48-hour autonomous trial | Results pending; no monitoring files analysed |

**Current limitations:** botanical thresholds, soil calibration (ADC dry/wet references 1023/365. Not common to all soils), GPSAM coefficients and timing rules remain provisional. Physical ADC probe disconnection cannot be reliably detected; air humidity is monitored but excluded from risk scoring. Automatic night detection, final frontend and notification delivery remain pending. A 48-hour trial cannot establish three consecutive complete deficient days or scientifically validate physiological stress. Software tests do not constitute biological validation.

### Test suite

The [test directory](../TErraBuddy/test/README.md) contains 14 independent Arduino sketches covering hardware diagnostics, Steps 1–10 and integration of Steps 1–5. Each sketch must be compiled separately.

| Sketch | Scope |
| --- | --- |
| [`Hardware_AllSensorsOLED`](../TErraBuddy/test/Hardware_AllSensorsOLED/Hardware_AllSensorsOLED.ino) | Joint sensor and OLED diagnostics |
| [`Hardware_I2CScanner`](../TErraBuddy/test/Hardware_I2CScanner/Hardware_I2CScanner.ino) | I2C bus discovery |
| [`Hardware_SoilCalibration`](../TErraBuddy/test/Hardware_SoilCalibration/Hardware_SoilCalibration.ino) | Raw 10-bit ADC calibration |
| [`Step01_Types`](../TErraBuddy/test/Step01_Types/Step01_Types.ino) | Data model |
| [`Step02_Sensors`](../TErraBuddy/test/Step02_Sensors/Step02_Sensors.ino) | FreeRTOS acquisition |
| [`Step03_ProfileStore`](../TErraBuddy/test/Step03_ProfileStore/Step03_ProfileStore.ino) | JSON profile loading |
| [`Step04_InstantRisk`](../TErraBuddy/test/Step04_InstantRisk/Step04_InstantRisk.ino) | 14 instantaneous risk checks |
| [`Step05_Temporal`](../TErraBuddy/test/Step05_Temporal/Step05_Temporal.ino) | 13 historical and temporal checks |
| [`Integration_01_05`](../TErraBuddy/test/Integration_01_05/Integration_01_05.ino) | 17 integration checks and live monitoring |
| [`Step06_CombinedRisk`](../TErraBuddy/test/Step06_CombinedRisk/Step06_CombinedRisk.ino) | 12 combined risk checks |
| [`Step07_Priority`](../TErraBuddy/test/Step07_Priority/Step07_Priority.ino) | 18 priority checks |
| [`Step08_State`](../TErraBuddy/test/Step08_State/Step08_State.ino) | 20 state machine checks |
| [`Step09_Alerts`](../TErraBuddy/test/Step09_Alerts/Step09_Alerts.ino) | 18 alert checks |
| [`Step10_Storage`](../TErraBuddy/test/Step10_Storage/Step10_Storage.ino) | 15 persistence and UTC light checks |

#### Running tests

From the firmware directory ([`TErraBuddy/`](../TErraBuddy/)):

```bash
python test/prepare_test.py Step07_Priority
```

The helper copies [`src/`](../TErraBuddy/src/) and [`data/`](../TErraBuddy/data/) into a temporary sketch directory and adjusts local include paths without changing the production sketch. Open the printed `.ino` path in Arduino IDE, select the ESP32 board, compile and upload. Use the existing firmware libraries and a serial monitor at 115200 baud. Profile-based tests require botanical files already uploaded to LittleFS. Step 10 uses the `tb_test` NVS namespace.

**Do not upload test firmware or a LittleFS image during the 48-hour experiment.** Firmware upload interrupts monitoring and filesystem upload may erase experimental logs. Restore the production firmware after testing.

The suite combines original and AI-reconstructed tests. Counts describe included checks, not newly confirmed passes. Compilation of the complete suite against the current firmware has not been reverified.

## Archive provenance and reproducibility

Steps 3 and 5–10 were extracted from original implementation archives, with include paths adapted and the known Step 7 ST alias corrected. Steps 1, 2, 4, integration 1–5 and three hardware utilities were reconstructed from earlier conversations. The archived suite is not a new execution report. Arduino IDE compiles a sketch's own `src/`, not the parent project's `src/`; use the preparation helper rather than opening the archived sketch directly. All test files and the test README/helper were generated entirely by AI. Historical integration 1–5 reported 17/17 passes; this is not a fresh run of the archived suite. Counts for Steps 4–6 describe test cases, not independently verified passes.

## Experiment methodology and evaluation criteria

The autonomous 48-hour Boston fern trial uses the integrated sketch and USB charger. Acquisition periods are 30 s for temperature, humidity and light, 300 s for soil; logging is every 60 s and diagnostics approximately every second. Review record counts, boot changes, uptime monotonicity, UTC availability, freshness, gaps, persistence continuity, historical trends, full-day coverage, interactions, priority decisions, state transitions, alert lifecycles, storage events and recording failures. Compare observed behaviour with specifications rather than inferring physiological stress. The expected count of approximately 2,880 is not an observed result. Three complete consecutive deficient days cannot be tested within 48 hours. No experimental logs have been analysed.

## Experimental results

Pending — awaiting monitoring.csv and events.txt.

### Environmental measurement graphs
Pending.

### GPSAM risk evolution
Pending.

### State transitions
Pending.

### Alert analysis
Pending.

### System stability
Pending.

### Identified defects
Pending analysis; existing design limitations are listed above.

### Conclusions
Pending.
