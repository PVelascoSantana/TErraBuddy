# Read-only ESP32 deployment procedure

**Status:** implementation and compilation complete; physical deployment is NOT authorised by this document. The developer must explicitly approve firmware upload and, separately, any filesystem replacement. No dedicated asset updater is implemented.

## 1. Confirm the target and preserve the validated configuration

The installed toolchain was inspected and the following target compiled successfully:

| Setting | Value |
|---|---|
| Boards package | **esp32 by Espressif Systems, 4.0.0** (`esp32:esp32`) |
| Board | **ESP32 Dev Module** (`esp32:esp32:esp32`) |
| CPU | 240 MHz |
| Flash size | 4 MB |
| Flash mode / frequency | DIO / 40 MHz |
| Partition scheme | **Default 4MB with spiffs (1.2MB APP/1.5MB SPIFFS)** |
| PSRAM | Disabled |
| Erase All Flash Before Sketch Upload | **Disabled** |
| Serial monitor | 115200 baud |
| Upload speed | 115200 recommended for first controlled upload; not a runtime setting |

The board/FQBN is a verified **compilation target**, not a remotely detected physical-board identity. Confirm the actual board marking, flash size and previous IDE configuration before approval. Do not select the separately installed **Arduino ESP32 Boards** package or change partitions to make a build fit.

The installed `default.csv` is:

| Partition | Offset | Size |
|---|---:|---:|
| NVS | `0x9000` | `0x5000` (20 KiB) |
| OTA metadata | `0xe000` | `0x2000` |
| app0 | `0x10000` | `0x140000` (1,310,720 bytes) |
| app1 | `0x150000` | `0x140000` |
| `spiffs` (used by LittleFS) | `0x290000` | `0x160000` (1,441,792 bytes) |
| coredump | `0x3f0000` | `0x10000` |

The IDE menu/partition label says SPIFFS, but the firmware mounts **LittleFS**. Do not format it as SPIFFS.

## 2. Required libraries

Installed versions used by the successful build:

| Library | Version |
|---|---|
| ArduinoJson | 7.4.3 |
| Adafruit SHT31 Library | 2.2.2 |
| Adafruit BusIO | 1.17.4 |
| BH1750 | 1.3.0 |
| U8g2 | 2.36.19 |

WiFi, Wire, LittleFS, Preferences, FreeRTOS and `esp_http_server` come with Arduino-ESP32. No AsyncTCP, external web framework or Telegram library is required. The installed ESP-IDF headers report 6.1.1. Arduino CLI bundled with the IDE is 1.6.0; the LittleFS extension installed locally is 1.6.4.

## 3. Configure the isolated local network

1. Copy `TErraBuddy/src/include/LocalSecrets.example.h` to `LocalSecrets.h` in the same directory.
2. Set `TERRABUDDY_WIFI_SSID` and `TERRABUDDY_WIFI_PASSWORD` to the presentation network credentials.
3. Keep `LocalSecrets.h` private. It is ignored by Git; do not copy credentials into `.ino`, logs or public build reports.
4. Leave `PROFILE_OVERRIDE = "boston_fern"`, sensor periods and calibration unchanged. Confirm the soil probe is connected: a disconnected probe can produce a valid 0% relative reading and a real critical GPSAM assessment.
5. Connect the presentation computer to the same trusted isolated network. Disable client isolation if it prevents peer-to-peer LAN access. Do not use port forwarding or expose the device publicly.

Without credentials, acquisition and GPSAM still operate but no network web service becomes reachable. UTC availability still follows the existing SNTP behaviour. A local network without internet may leave daily-light evaluation unavailable after boot; that must be shown as unavailable, not healthy.

## 4. Compile without deploying

In Arduino IDE, open `TErraBuddy/TErraBuddy.ino`, apply the settings above and click **Verify**. This does not require opening a serial monitor or uploading anything.

Equivalent command used in this environment, from the repository root:

```bash
/opt/arduino-ide/resources/app/lib/backend/resources/arduino-cli compile \
  --config-file /home/pedrovs/.arduinoIDE/arduino-cli.yaml \
  --fqbn esp32:esp32:esp32:FlashSize=4M,PartitionScheme=default,PSRAM=disabled,FlashMode=dio,FlashFreq=40,CPUFreq=240,EraseFlash=none \
  --build-path /tmp/opencode/terrabuddy-readonly \
  TErraBuddy
```

Paths to the bundled CLI and user configuration are installation-specific. Check compile output against [EMBEDDED_VALIDATION.md](EMBEDDED_VALIDATION.md); available application space is 1,310,720 bytes. Re-run `python3 frontend/tools/measure_assets.py` after web changes and keep the web payload below 128 KiB.

Do not flash a merged full-flash binary as a shortcut: it may overwrite areas that the normal sketch upload preserves.

## 5. Final experimental-data preservation gate

The 50.09-hour experiment was completed and exported, as confirmed by the developer. Before a physical update:

1. Confirm the archive includes `monitoring.csv` and `events.txt`, with complete extraction framing/byte counts, and has an independent backup outside the deployment staging directory.
2. Decide whether newer records written since that export must also be retained. If so, approve and perform a **final** serial extraction with the existing `TErraBuddy/extract_logs.py`, using the actual port. Opening serial may reset the board; extraction stops logging. Do not issue `LOG_CLEAR`.
3. Record the current partition configuration and inventory all files that must survive, including profiles and any other filesystem content. The existing extractor exports the two logs, not a complete filesystem/NVS backup.
4. Keep the source archive unchanged. Compare SHA-256 digests of staged copies with the independent archive. Do not treat a successful compile as a verified backup.
5. Stop before any upload if the board configuration, backup completeness or filesystem inventory is uncertain.

## 6. Prepare a complete LittleFS image offline

**A LittleFS image upload replaces the entire filesystem partition. A backup on the computer does not automatically preserve device-side files.** The repository's `data/` contains web assets and profiles, not the current device logs.

Use the existing IDE extension with a separate deployment copy:

1. Create a separate staging sketch folder named `TErraBuddy`, containing the current `.ino`, `src/` and `data/`. Keep this outside the source/archive directories.
2. Its `data/` must contain:
   - `/plants/`: the exact unchanged ten profile JSON files;
   - `/www/`: the eight current web files, including `assets/logoTEbuddy.svg`;
   - `/logs/monitoring.csv` and `/logs/events.txt`: byte-identical copies from the approved final export;
   - any other inventoried device filesystem files that must survive.
3. Do not include `validation48h/`, plots, screenshots, fixtures, tests, secrets or development dependencies in the filesystem image.
4. Confirm the staged profile bytes match the deployed profile. Even whitespace edits alter the current profile hash and invalidate its checkpoint.
5. Open the **staging** sketch in Arduino IDE with the same board/partition settings. In the command palette (`Ctrl+Shift+P`), choose **Build LittleFS image in sketch directory**. This command builds locally; it is distinct from Upload.
6. Verify that the extension selects size `0x160000` and the correct LittleFS tool. Stop if it proposes another partition/offset, formatting or an unexpected file inventory.
7. List/extract the generated image offline and compare the extracted file hashes with the staged files, especially both logs and all profiles. Retain at least the existing logger's 64 KiB free-space guard, plus filesystem overhead/headroom.

The installed `mklittlefs` supports offline extraction. For a known image, a typical verification command is:

```bash
mklittlefs -b 4096 -p 256 -s 1441792 -u /path/to/empty-verification-directory /path/to/staged-image.bin
```

Use the installed tool's full path if not on `PATH`. Do not guess the image filename: use the path printed by the extension. The automated test in this increment built and extracted a **temporary** image with all web/profile files and copies of the supplied logs, verifying 20 files and unchanged source logs. It did not upload an image or establish the complete live-device filesystem inventory.

## 7. Approved physical operations — human execution only

Proceed only after explicit approval of the staged firmware and complete image:

1. Connect the confirmed board and select its actual port. Close any process using that port. Keep **Erase All Flash Before Sketch Upload: Disabled**.
2. Upload the current firmware using the normal Arduino IDE **Upload** action. Do not change partitions, erase NVS or format LittleFS.
3. Open Serial Monitor at 115200 and verify profile loading, existing checkpoint restoration/new-checkpoint explanation, sensor acquisition, diagnostics and logger status. A missing `/www` only affects web assets; monitoring should continue.
4. Close Serial Monitor. Confirm once more that the **staging sketch with preserved logs** is active, and that no newly generated records require another export. Obtain/confirm the separate filesystem-replacement approval.
5. Select **Upload LittleFS to Pico/ESP8266/ESP32** from the command palette. Confirm target offset `0x290000`, size `0x160000` and the staged file inventory. This is the destructive partition-write step; it must never be run against the web/profile-only source `data/` by mistake.
6. Reopen Serial Monitor; reset only if required by the uploader. Confirm the logger resumes, preserved file sizes do not shrink, and `LOG_INFO` reports sensible capacity and health. New BOOT/PROFILE events and samples may append to the preserved logs.
7. Retain the original archive and prior firmware/image. If a filesystem write is interrupted, do not enable automatic formatting. Stop and restore an approved complete image; confirm profile bytes before interpreting checkpoints.

Normal sketch upload with the same partition layout and erase disabled is expected to preserve NVS and LittleFS. Filesystem upload intentionally replaces LittleFS; preserving its records depends on complete staging. These behaviours still require verification on the actual board/tool combination.

## 8. Checkpoint compatibility

`StorageManager.cpp/.h`, checkpoint magic/version, 624-byte layout, CRC, profile hash and namespace are unchanged. No preference namespace or migration is introduced. With the same profile bytes and preserved NVS, the existing loader can restore compatible daily/hourly/alert data.

Reboot retains the original semantics: partial daily integration is not restored, alert notice timing restarts, and state/history initialise as before. An absent, corrupt or incompatible checkpoint still causes the existing clean initialisation; this integration does not reinterpret or silently migrate it. `generation: 1` is an API placeholder for the fixed context, not a persisted new-generation key.

The CSV remains the original 47-column format. A `PROFILE_CONTEXT` boot event adds slug/hash/fixed-context information without modifying old records or CSV columns. Profile switching and v2 logs remain deferred.

## 9. Discover the address and verify real data

After WiFi connects, Serial Monitor prints:

```text
WEB_READY http://192.168.x.y/ source=DEVICE read_only=1
```

Open that exact IPv4 URL on the same LAN. Custom DNS names, mDNS, access-point provisioning and HTTPS are not implemented. If needed, use the router's DHCP client list to locate the address.

Verify:

- `/api/v1/device` contains `mode: "DEVICE"`, firmware `frontend-readonly-v1`, board/core versions and resource counters.
- `/api/v1/monitoring` contains `source: "DEVICE"`, changing sequence/uptime/sample ages, the real profile hash and actual measurements.
- The web connection label says **Conectado**, the simulated-data picker is absent, and Settings says **ESP32 · datos reales**.
- `/api/v1/display` reports **DIAGNOSTIC**, `selection_supported: false`. The existing physical diagnostic screen remains active; browser previews do not change it.
- `?scenario=thirsty` does not simulate data on the ESP32. `/dev/scenarios` is not served in production.

## 10. Hardware acceptance checklist (not yet executed)

- [ ] Confirm board, actual flash size, partition offsets and the preserved archive/image inventory.
- [ ] Confirm startup and NVS recovery with unchanged profile bytes; no unintended NVS erase or filesystem format.
- [ ] Compare all four API readings, validity and ages with serial/OLED diagnostics.
- [ ] Compare instantaneous/adjusted risks, persistence, trends, state/pending state and alerts with the backend/records.
- [ ] Confirm humidity remains neutral and low instantaneous light never becomes a browser-created deficiency.
- [ ] Confirm missing history, missing UTC and invalid/stale sensors have distinct explanations; valid soil zero is retained.
- [ ] Verify file hashes/record preservation after deployment and new logging without schema mixing.
- [ ] Exercise all three GET routes, asset MIME types, missing files, arbitrary paths and rejected write methods.
- [ ] Open two browsers, reload repeatedly and simulate a slow/disconnected client; verify acquisition cadence, logger writes and OLED diagnostics continue.
- [ ] Interrupt/reconnect WiFi and browser access; verify sequence/boot handling, clear **Sin conexión**, retained alerts and no mock fallback.
- [ ] Observe `/api/v1/device` free/minimum heap, largest block and HTTP stack minimum under repeated loads. Investigate decreasing memory or inadequate stack margin before acceptance.
- [ ] Verify stale-publication failure handling, including the existing blocking serial-dump behaviour when explicitly exercised in maintenance.
- [ ] Verify static assets with no internet/CDN access and the projector layouts at both target resolutions.
- [ ] Verify that the application resumes after an approved restart and that the preserved records remain recoverable.

Do not proceed to runtime profile switching, persistent preferences or emotional OLED integration until this checklist has been reviewed and the read-only increment accepted on hardware.
