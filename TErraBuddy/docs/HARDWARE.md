# Hardware and setup

[Project README](../README.md) · [Documentation index](../README.md#documentation)

## Components and wiring

| Component | Interface | GPIO | Address |
|---|---|---|---|
| ESP32 | Controller | — | — |
| SHT3X | I2C | SDA 21, SCL 22 | `0x44` |
| BH1750 | I2C | SDA 21, SCL 22 | `0x23` |
| SH1107 OLED (128×128) | I2C | SDA 21, SCL 22 | `0x3C` |
| YL-69 | ADC1 | GPIO 34 | — |

I2C is configured at 100 kHz in the supplied acquisition implementation. Use a common ground and ensure supply and signal levels are compatible with the exact ESP32 and sensor breakout boards. Exact supply voltages, current consumption, pull-ups and board variants are pending confirmation; do not assume 5 V signal compatibility.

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

## Soil calibration

10-bit ADC; dry reference 1023, wet reference 365. The conversion is `clamp(100 * (1023 - raw) / (1023 - 365), 0, 100)` using the mean of 16 readings. Calibrate in the actual substrate at dry and wet reference conditions. This relative index is not volumetric water content. Resistive probes are susceptible to corrosion; valid ADC readings do not establish physical presence. Calibration is provisional.

## Diagnostic OLED

[`DiagnosticDisplay`](../TErraBuddy/src/DiagnosticDisplay.cpp) uses U8g2 with `U8G2_SH1107_SEEED_128X128_F_HW_I2C`, rotation `U8G2_R0` and address `0x3C` (shifted for U8g2). It displays four sensor readings, WiFi, UTC, LittleFS, NVS, logger health and uptime. Sensor statuses are `OK`, `WAIT`, `ERR`, `STALE`, `OFF`; freshness is limited to 1.5 times the sampling period. Buffer rendering occurs outside the shared I2C mutex; transfer uses a 100 ms lock timeout. The ADC asterisk warns that a valid reading does not establish physical probe presence. NVS status reflects initialisation, not every save result. The interface is temporary, not the final frontend.

## Setup and operation

Arduino IDE with ESP32 board support; ArduinoJson 7, Adafruit SHT31, BH1750 and U8g2 libraries; ESP32 core facilities Wire, FreeRTOS, LittleFS, Preferences, WiFi and SNTP. Python 3 and PySerial are required for host extraction (`python -m pip install pyserial`, preferably in a virtual environment).

1. Configure the ESP32 board/partition and upload the botanical LittleFS image as described in the [catalogue upload instructions](BOTANICAL_PROFILES.md#uploading-the-catalogue-to-esp32-flash). **Export existing logs before uploading a new filesystem image.**
2. Configure `PROFILE_OVERRIDE` (empty uses stored selection; default fallback `boston_fern`), `SOIL_READY`, and optional WiFi credentials in the sketch. Do not commit real credentials to GitHub. Connect and calibrate the probe before enabling it.
3. Upload the firmware, open serial at 115200 baud and verify diagnostic status. For a new experiment only, issue `LOG_CLEAR` (destructive). Power the board independently if desired.
4. After the experiment, close the serial monitor and run `python extract_logs.py /dev/ttyUSB0 --out validation48h`.

The extractor stops logging, obtains file sizes and reads exact byte counts between framing markers. It refuses to overwrite output files, retains `.part` on incomplete transfer and does not erase device logs. Opening serial may reset the board; logging remains stopped after export until restarted or rebooted.

## Diagnostic procedure

Use the I2C scanner to check addresses, the soil calibration sketch to inspect raw ADC values and the joint sensor/OLED sketch for initial hardware checks. See [test procedure](VALIDATION.md). Do not flash during an ongoing experiment. Verify freshness, UTC availability, filesystem and NVS initialisation and logging status on the OLED and serial monitor. Exact library versions other than ArduinoJson major version 7, ESP32 core version, board variant and electrical specifications remain pending.
