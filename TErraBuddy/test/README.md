# TErrabuddy — Test sketches

Place this `test/` directory next to `TErraBuddy.ino`, `src/` and `data/`.
Each subdirectory contains a separate Arduino sketch; never combine them into one sketch.

| Sketch | Scope |
|---|---|
| Hardware_AllSensorsOLED | Initial joint hardware test, with corrected SEEED full-buffer constructor |
| Hardware_I2CScanner | I2C bus discovery |
| Hardware_SoilCalibration | Raw 10-bit ADC calibration |
| Step01_Types | Data model |
| Step02_Sensors | FreeRTOS acquisition |
| Step03_ProfileStore | JSON profile loading |
| Step04_InstantRisk | 14 instantaneous risk checks |
| Step05_Temporal | 13 historical and temporal checks |
| Integration_01_05 | 17 integration checks and live monitoring |
| Step06_CombinedRisk | 12 combined risk checks |
| Step07_Priority | 18 priority checks |
| Step08_State | 20 state machine checks |
| Step09_Alerts | 18 alert checks |
| Step10_Storage | 15 persistence and UTC light checks |

## Running a test (optional)

Arduino IDE compiles a sketch's own `src/` recursively, not the parent project's `src/`.
The archived includes reference `../../src/include/` for the repository layout, but opening the archived sketch directly is not sufficient for linking the production modules.
From the firmware root, run:

```bash
python test/prepare_test.py Step07_Priority
```

Open the printed temporary `.ino` path in Arduino IDE, choose the ESP32 board and compile/upload. The helper copies `src/` and `data/` into a temporary sketch directory and adjusts local include paths. The original production sketch is untouched. Alternatively, temporarily replace the root sketch content with a selected test and change `../../src/include/` to `src/include/`.

Use the existing ESP32 libraries and serial monitor at 115200 baud. Profile-based tests require the botanical files already uploaded to LittleFS. Step 10 uses the `tb_test` NVS namespace. **Do not upload any test firmware or LittleFS image during the 48-hour experiment**: firmware upload interrupts monitoring and filesystem upload may destroy logs. After testing, restore the production firmware.

## Provenance

Steps 3 and 5–10 are extracted from the original implementation archives, with include paths adapted and the known Step 7 `ST` parameter alias corrected. Steps 1, 2, 4, integration 1–5 and the three hardware utilities are reconstructed from the earlier conversation (formatting condensed, final OLED constructor applied). This archive is not a new test execution report. Compilation against the current local firmware and installed Arduino core has not been verified. No production source code or WiFi credentials are included.
