# Experimental data logging

[Project README](../README.md) · [GPSAM](GPSAM.md) · [Experimental validation](VALIDATION.md) · [Documentation index](../README.md#documentation)

[`DataLogger`](../TErraBuddy/src/DataLogger.cpp) is an optional research tool intended for developers and users who want to conduct monitoring experiments, analyse environmental measurements or evaluate GPSAM behaviour over time.

**Experimental logging is disabled by default, including after a reboot.** Sensor acquisition, GPSAM, alerts, the web interface and operational NVS checkpoints do not require experimental logs. No logging configuration is necessary for everyday use.

## Recording an experiment

Connect the ESP32 via USB and open the Arduino Serial Monitor at 115200 baud with newline termination. Send `LOG_START` to enable recording and check the response with `LOG_INFO`. The firmware records the latest monitoring snapshot approximately every 60 seconds and records relevant operational and environmental events independently.

| Serial command | Effect |
|---|---|
| `LOG_START` | Enables recording and registers the active botanical context without erasing previous records. |
| `LOG_STOP` | Stops recording while preserving files. |
| `LOG_INFO` | Reports logging status, file sizes, filesystem usage and blocked streams. |
| `LOG_V2_INFO` | Reports current-format file sizes. |
| `LOG_V2_DUMP` | Stops recording and exports current CSV, context metadata and events. |
| `LOG_DUMP` | Stops recording and exports legacy CSV and events. |
| `LOG_CLEAR` | Deletes all experimental log files and leaves recording disabled on success. |

To start a clean experiment, export any existing records before issuing `LOG_CLEAR`, then send `LOG_START`. The device can subsequently operate autonomously without a connected computer.

## Recorded files

Logs are stored in LittleFS under `/logs/`.

| File | Contents |
|---|---|
| `monitoring_v2.csv` | Current monitoring format: 51 fields, including botanical context identifiers. |
| `contexts.jsonl` | Botanical profile definitions associated with boot identifiers, context generations and profile hashes. |
| `events.txt` | Operational events, state transitions, alerts and completed daily light assessments. |
| `monitoring.csv` | Legacy 47-field format used in the original 50-hour experiment; retained for compatibility. |

The current CSV adds `schema_version`, `context_generation`, `profile_slug` and `profile_hash` before the original 47 fields. Context metadata allows measurements to be interpreted against the profile active when they were recorded, including custom profiles. Legacy records are not rewritten into the current format.

### CSV field groups

| Fields | Meaning |
|---|---|
| Context identifiers, `boot`, `uptime_ms`, `utc_s` | Profile identity and time references. |
| `temp_c`, `rh_pct`, `soil_pct`, `light_lux` | Environmental measurements. |
| `valid_mask`, `*_age_ms` | Measurement validity and age. |
| `t_*`, `s_*`, `l_*` | Temperature, soil and light risks, adjusted scores, exposure, persistence, trends and attention flags. |
| `interactions`, `dominant_*` | Active interactions and dominant condition. |
| `state`, `pending_state`, `transition_pending`, `coverage`, `alert_bits` | State machine, coverage and packed alert checkpoint. |
| `utc_day`, `partial_lux_h`, `covered_s`, `completed_*`, `low_days`, `high_days` | Daily light integration and consecutive-day evidence. |

Unknown scores use `-1`, unavailable measurements or numerical quantities may use `nan`, and `utc_s=0` indicates unavailable UTC. Validity mask bits 0–3 represent temperature, air humidity, soil moisture and light. The CSV header and the enum declarations in the corresponding firmware revision are authoritative for analysis. See [GPSAM](GPSAM.md) for the calculation rules.

## Storage limits

| Resource | Configured limit |
|---|---:|
| Legacy and current CSV combined | 1 MiB |
| Events and context metadata combined | 96 KiB |
| Filesystem free-space guard | 64 KiB |

Files are append-only until explicitly cleared. Recording is blocked when applicable limits or write failures occur; existing records are not automatically rotated. Actual available space depends on the installed web assets, botanical profiles and filesystem overhead. Flushing and closing files reduces, but does not eliminate, interruption-related data loss.

## Export procedure

Stop recording and export before replacing the LittleFS image. The serial protocol provides `LOG_V2_DUMP` for current-format records and `LOG_DUMP` for legacy records, with explicit framing markers. Neither command deletes files.

The repository also provides [`tools/extract_logs.py`](../tools/extract_logs.py). Close the Serial Monitor before using it. Install PySerial if needed and check the script's supported arguments and formats:

```bash
python -m pip install pyserial
python tools/extract_logs.py --help
```

For the original legacy extractor, the invocation from the repository root is:

```bash
python tools/extract_logs.py /dev/ttyUSB0 --out experiment
```

Replace the port with the actual device port. For current-format experiments, ensure the export includes `monitoring_v2.csv`, `contexts.jsonl` and `events.txt`; use the current-format serial commands if the extractor only supports legacy records. Opening the serial port may reset the ESP32. Recording remains disabled after export or reboot until explicitly restarted.

See [experimental validation](VALIDATION.md) for an example of a prolonged monitoring experiment.