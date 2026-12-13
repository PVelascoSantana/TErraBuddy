# Deployment and installation

[Project README](../README.md) · [Architecture](ARCHITECTURE.md) · [Documentation index](../README.md#documentation)

This guide describes how to install TErraBuddy on an ESP32, upload its botanical catalogue and web interface, configure WiFi and verify the installation. It also covers updates to an existing device without unintentionally losing monitoring data or experimental records.

## 1. Hardware and toolchain

Connect the sensors and OLED according to the GPIO assignments and I2C addresses in [`Config.h`](../TErraBuddy/src/include/Config.h) (or change Config.h according to your hardware directions). Check the soil probe calibration and configuration before starting monitoring (recommendation: do a soil calibration with dry and wet soil and change the config values according to it). Disconnected probe generates a 0% soil moisture value.

Install Arduino IDE and the **esp32 by Espressif Systems** boards package. The following configuration is the reference compilation target used during development:

| Setting | Value |
|---|---|
| Boards package | esp32 by Espressif Systems, 4.0.0 (`esp32:esp32`) |
| Board | ESP32 Dev Module (`esp32:esp32:esp32`) |
| CPU frequency | 240 MHz |
| Flash size | 4 MB |
| Flash mode / frequency | DIO / 40 MHz |
| Partition scheme | Default 4MB with spiffs (1.2MB APP/1.5MB SPIFFS) |
| PSRAM | Disabled |
| Erase All Flash Before Sketch Upload | Disabled |
| Serial monitor | 115200 baud |
| Upload speed | 115200 recommended |

Confirm that the physical board and its flash capacity match this configuration.

The animated OLED uses the shared I2C bus at 400 kHz, configured in `Config.h`.

### Flash layout

| Partition | Offset | Size |
|---|---:|---:|
| NVS | `0x9000` | `0x5000` (20 KiB) |
| OTA metadata | `0xe000` | `0x2000` |
| app0 | `0x10000` | `0x140000` (1,310,720 bytes) |
| app1 | `0x150000` | `0x140000` |
| `spiffs` (used by LittleFS) | `0x290000` | `0x160000` (1,441,792 bytes) |
| coredump | `0x3f0000` | `0x10000` |

The partition label refers to SPIFFS for historical reasons; TErraBuddy uses **LittleFS**. Do not upload a SPIFFS image or change the partition layout simply to make a build fit.

## 2. Required libraries

Install the following libraries through the Arduino IDE Library Manager. Versions are those used in the development process.

| Library | Reference version |
|---|---|
| ArduinoJson | 7.4.3 |
| Adafruit SHT31 Library | 2.2.2 |
| Adafruit BusIO | 1.17.4 |
| BH1750 | 1.3.0 |
| U8g2 | 2.36.19 |

WiFi, Wire, LittleFS, Preferences, FreeRTOS and `esp_http_server` are supplied by Arduino-ESP32. No external web framework is required.

For filesystem installation, download the [Arduino LittleFS Filesystem Uploader](https://github.com/earlephilhower/arduino-littlefs-upload/releases). Place its `.vsix` extension in `~/.arduinoIDE/plugins/` (you may need to create the directory) and restart the IDE. Version 1.6.4 was used during development.

## 3. Prepare the firmware and filesystem

Clone the repository. The inner `TErraBuddy/` directory is the Arduino sketch:

```text
TErraBuddy/
├── TErraBuddy.ino
├── src/
│   └── include/
└── data/
    ├── plants/    # Botanical catalogue
    └── www/       # Production web interface
```

Open `TErraBuddy/TErraBuddy.ino` in Arduino IDE. Verify the hardware settings in `Config.h`. The default botanical profile is `boston_fern`; species and plant name can be changed through the web interface after installation. WiFi credentials are configured on the device, not in source files.

### Frontend assets

The repository includes prebuilt production assets in `TErraBuddy/data/www/`. For a normal installation, Node.js, npm, the mock server and the test suite are not required.

If the editable frontend has been modified, rebuild it from the repository root:

```bash
cd frontend
npm ci
npm run build
```

The build minifies the frontend and writes the production files to `TErraBuddy/data/www/`. Do not upload `frontend/src/`, `node_modules/`, screenshots, fixtures or development tools to LittleFS.

The current web budget is 192 KiB (196,608 bytes). From the repository root, the following command reports the asset sizes and nominal filesystem budget:

```bash
python3 frontend/tools/measure_assets.py
```

The web budget is not the total LittleFS capacity. Botanical profiles, optional experimental logs, filesystem metadata and free-space headroom must also fit. See [data logging](DATA_LOGGING.md) for logging limits and [botanical profiles](BOTANICAL_PROFILES.md) for catalogue maintenance.

## 4. First installation

For an existing device with data to preserve, read [Updating an existing installation](#7-updating-an-existing-installation) before uploading either component.

1. Connect the ESP32 via USB and select the correct board, partition scheme and serial port.
2. Open the production sketch and click **Verify**. Check that the compiled application fits within 1,310,720 bytes.
3. Close the Serial Monitor and any other process using the selected port.
4. Open the command palette with `Ctrl+Shift+P` and select **Upload LittleFS to Pico/ESP8266/ESP32**. Confirm that the uploader uses the sketch's `data/` directory and the expected filesystem partition (`0x290000`, size `0x160000`).
5. Upload the firmware using the normal Arduino IDE **Upload** action, keeping full-flash erase disabled.
6. Open the Serial Monitor at 115200 baud and restart the board if required. Check filesystem mounting, profile loading, sensor acquisition and display initialisation.

Firmware upload and filesystem upload are separate operations. Both are required for a first installation; the compiled sketch does not contain the botanical JSON files or the web interface.

## 5. WiFi provisioning and first access

On a device without usable saved network credentials, TErraBuddy starts a temporary protected setup access point.

1. Locate the `TErraBuddy-Setup` network and obtain its generated password from the OLED or Serial Monitor.
2. Connect a phone or computer to that access point and open `http://192.168.4.1/` in a browser.
3. Enter the SSID and password of the intended WiFi network and submit the form.
4. The device attempts to connect and stores credentials in NVS after successful connection. The temporary setup access point is then stopped.
5. Reconnect the phone or computer to the same local network and open the device's assigned IP address, shown on the OLED and in the serial output.

<p align="center">
  <img src="assets/UI_pics/WiFi_conectar.png" alt="WiFi config page" width="20%" />
  <img src="assets/UI_pics/OLED_IP.jpeg" alt="OLED showing IP" width="14%" />
</p>

The interface is intended for trusted local networks. It uses local HTTP, without application-level user authentication or HTTPS. Do not expose it directly to the Internet

Sensor acquisition and instantaneous GPSAM evaluation can continue without network access. A valid UTC clock is required for daily-light integration and automatic nighttime detection; a network without access to the configured time service may leave those results unavailable after boot.

## 6. Configure and verify the device

Once connected, open the monitoring dashboard and check that actual sensor readings are displayed. Use the "Especies", "Personalizar" and "Ajustes" sections to configure the plant species, name (if desired) and local time. Time is used for the night detection. You may change the WiFi network in "Ajustes" if desired.

Changing species starts a new monitoring process. WiFi credentials and timezone are persistent.

![Ajustes](/docs/assets/UI_pics/ajustes.png)

### Verify real device data

Open the following URLs using the actual local IP address of the ESP32:

| Endpoint | Expected result |
|---|---|
| `/api/v1/device` | `mode: "DEVICE"`, connection status, capabilities and resource counters. |
| `/api/v1/monitoring` | `source: "DEVICE"`, live measurements, sequence, sample ages, assessments, state and alerts. |
| `/api/v1/profiles` | Ten built-in profiles and the active monitoring context. |
| `/api/v1/preferences` | Current plant name and context identity. |
| `/api/v1/settings` | Device timezone, clock, network and operation status. |
| `/api/v1/display` | Physical display status and capabilities. |

The production interface does not use mock scenarios as a fallback. `/dev/scenarios` is a development-server route, not a production endpoint. See [architecture](ARCHITECTURE.md) for the management API and monitoring pipeline.

Initially, some readings or assessments may be unavailable. A full valid UTC day is required for daily-light assessment; restarting or changing profiles may therefore leave the plant in `UNKNOWN` while sufficient evidence is collected. An eligible adverse condition can still be displayed during this period.

After the temporary WiFi screens, the OLED displays the consolidated GPSAM state. `/api/v1/display` reports `COMPANION` mode; check that the physical expression matches the dashboard.

## 7. Updating an existing installation

**Uploading a LittleFS image replaces the entire filesystem partition.** A firmware-only update and a filesystem update have different preservation requirements.

| Update | Required operation |
|---|---|
| Firmware source changes only | Compile and upload firmware. |
| Botanical JSON or frontend changes only, with unchanged firmware interfaces | Upload a compatible LittleFS image. |
| Changes to both firmware and assets or their contract | Upload both matching components. |

Normal firmware upload with unchanged partitions and full-flash erase disabled is expected to preserve NVS and LittleFS. A merged full-flash image, full erase or partition change may destroy stored data. Confirm the settings before updating.

### Preserve experimental records

Experimental logging is optional and disabled by default after startup. If records must survive an update:

1. Stop logging and export the required files using [`tools/extract_logs.py`](../tools/extract_logs.py), following the [data logging guide](DATA_LOGGING.md). Opening a serial connection may reset the board.
2. Verify the exported records and keep an independent backup outside the deployment directory. Do not issue `LOG_CLEAR` if records are still required.
3. Inventory the filesystem content that must survive. Depending on the firmware and previous experiments, logs can include `monitoring.csv`, `monitoring_v2.csv`, `events.txt` and `contexts.jsonl`. Preserve the files that actually exist and are needed, including context metadata for v2 records.
4. Decide whether to retain logs only on the computer or also restore them to the ESP32. An external backup does not automatically restore device-side records.

The serial log export is not a full filesystem or NVS backup. The completed 50-hour experiment is historical evidence and does not need to be installed on a new device.

### Prepare a preserved filesystem image (optional)

When device-side records must be retained, create a separate staging sketch directory named `TErraBuddy` containing the matching `.ino`, `src/` and `data/` directories. Add verified copies of the logs and any other required filesystem files to their original relative paths under `data/`. Keep original archives unchanged.

Open the staging sketch in Arduino IDE and select **Build LittleFS image in sketch directory**. Verify the generated image size, expected partition configuration and file inventory before uploading. With the appropriate `mklittlefs` version and geometry, offline extraction can be performed using:

```bash
mklittlefs -b 4096 -p 256 -s 1441792 \
  -u /path/to/empty-verification-directory /path/to/staged-image.bin
```

Use the image path reported by the uploader and compare extracted files with the staging copies using SHA-256 or equivalent checks. Allow for filesystem overhead and retain the configured 64 KiB logger free-space guard. The nominal maximum logging limits are not guaranteed to fit together with all installed assets.

Upload only the intended staging image and verify preserved records afterwards. Logging must be explicitly started again when required. Never enable automatic formatting as a recovery shortcut if the filesystem contains valuable data.

### Checkpoint compatibility

NVS checkpoints are checked for schema/version, integrity and profile compatibility. Changing the bytes of a botanical JSON profile, even through whitespace edits, changes its fingerprint and may invalidate the corresponding checkpoint. Incompatible or unavailable checkpoints result in clean initialisation rather than migration of unrelated monitoring data.

Runtime context changes invalidate incompatible history and prevent temporary contexts from overwriting the default profile checkpoint. Partial daily integration is not restored after reboot; alert timing and historical acquisition restart according to the firmware's recovery rules.

Factory reset is a separate device settings operation that resets network configuration, device settings and monitoring checkpoints before rebooting; it does not replace the LittleFS catalogue or web assets and is not a log-clearing command.

## 8. Installation acceptance checklist

Use this checklist for each new installation or significant update. It is a procedure, not a report of test results.

- [ ] Correct board, flash capacity, partition layout and library configuration.
- [ ] Firmware compilation and LittleFS upload completed successfully.
- [ ] Botanical catalogue loads and all connected sensors provide plausible readings.
- [ ] OLED and serial output operate correctly.
- [ ] OLED animations match the dashboard state during normal monitoring.
- [ ] WiFi provisioning succeeds and the local web interface opens.
- [ ] Dashboard shows real measurements and distinct unavailable/stale states where applicable.
- [ ] Species selection, custom profile creation and plant naming behave as expected.
- [ ] Timezone configuration and UTC availability are correct.
- [ ] Monitoring continues when the browser disconnects; no mock data replaces real data.
- [ ] Reboot restores saved network settings and compatible checkpoints while resetting volatile preferences.
- [ ] Device resources remain adequate during repeated requests; filesystem headroom is sufficient.
- [ ] If experimental logging is needed, start, export and stop it and verify preserved records after any update.

## 9. Troubleshooting

| Symptom | Checks |
|---|---|
| Compilation fails | Verify the selected Espressif boards package, reference libraries and application partition capacity. |
| Profile cannot be loaded | Check LittleFS upload, partition layout and `/plants/` contents. |
| Dashboard does not load | Verify `/www/` assets, assigned IP address and client access on the same LAN. |
| Device cannot connect to WiFi | Check credentials, network availability and the temporary provisioning access point. Use serial/OLED diagnostics. |
| Soil moisture remains at 0% | Check probe wiring, supply, ADC configuration and calibration before interpreting it as drought. |
| Daily light or nighttime status is unavailable | Check UTC synchronisation, timezone and measurement continuity; daily assessment requires complete valid coverage. |
| Previously saved history is unavailable | Check checkpoint compatibility, profile fingerprint and whether a context change or reset occurred. |
| Logs stop growing | Check whether logging is enabled, filesystem capacity and logger status (`LOG_INFO`). Export records before clearing them. |

Do not change flash partitions, erase NVS or format LittleFS as a first troubleshooting step. Preserve data first and identify the cause.