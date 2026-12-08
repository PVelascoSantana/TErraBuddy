# Experimental data logging

[Project README](../README.md) · [Documentation index](../README.md#documentation)

[`DataLogger`](../TErraBuddy/src/DataLogger.cpp) is accessed only from the main loop, after LittleFS is mounted. `/logs/monitoring.csv` (1024 KiB) and `/logs/events.txt` (96 KiB) are append-only until explicitly cleared; at least 64 KiB of free filesystem space is reserved by the write guard. Each write is flushed and closed; this reduces but does not eliminate power-loss risk. Limits and write failures block the affected stream; existing records are not rotated. `active()` means enabled and ready, not necessarily writable. Logging starts immediately on the first running loop and then every 60 s. Events include boot, profile, health changes, completed days, alerts, state transitions and selected errors.

| Serial command | Effect |
| --- | --- |
| `LOG_INFO` | Reports enabled status, file sizes, filesystem usage and blocked flags. |
| `LOG_DUMP` | Stops logging and exports both files with framing markers. |
| `LOG_STOP` | Stops logging. |
| `LOG_START` | Reinitialises logging and clears blocked flags; does not erase files. |
| `LOG_CLEAR` | Deletes both logs and, on success, starts logging again with a new CSV header. |

### CSV schema (47 fields)

The following dictionary defines the column order. `boot` is a hexadecimal random boot identifier; `utc_s=0` means unavailable. Validity mask bits 0–3 correspond to temperature, humidity, soil and light. Ages are milliseconds; invalid readings use `nan`, unknown risk scores and absent dominant fields use `-1`. The `t_`, `s_`, `l_` groups contain instantaneous/adjusted scores, exposure seconds, persistence ratio, trend per hour and attention flag. Interactions bits 0–2 denote dehydration, heat/light stress and root stress. State and dominant fields use C++ enum ordinals; `alert_bits` is the packed checkpoint, not a seven-bit mask. UTC day fields are days since Unix epoch; `completed_valid` denotes availability of the previous valid day, not merely the stored checkpoint flag. Unknown persistence, trends and unavailable light integrals may be `nan`; unavailable consecutive-day counts are zero.

| # | Field | Meaning / unit |
|---:|---|---|
| 1 | `boot` | Random hexadecimal boot identifier |
| 2 | `uptime_ms` | Milliseconds since boot |
| 3 | `utc_s` | Unix epoch seconds; 0 unavailable |
| 4 | `temp_c` | Temperature °C; nan if invalid |
| 5 | `rh_pct` | Relative air humidity %; nan if invalid |
| 6 | `soil_pct` | Calibrated soil index %; nan if invalid |
| 7 | `light_lux` | Illuminance lux; nan if invalid |
| 8 | `valid_mask` | Bits 0–3: temperature, humidity, soil, light |
| 9 | `temp_age_ms` | Age of latest reading in milliseconds; interpret with validity mask |
| 10 | `rh_age_ms` | Age of latest reading in milliseconds; interpret with validity mask |
| 11 | `soil_age_ms` | Age of latest reading in milliseconds; interpret with validity mask |
| 12 | `light_age_ms` | Age of latest reading in milliseconds; interpret with validity mask |
| 13 | `t_risk` | Instantaneous score 0–100; -1 unknown |
| 14 | `t_adjusted` | Interaction-adjusted score 0–100; -1 unknown |
| 15 | `t_exposure_s` | Continuous exposure in seconds |
| 16 | `t_persistence` | Exposure/tolerance ratio; nan unknown |
| 17 | `t_trend_h` | Historical trend (°C/h); nan unknown |
| 18 | `t_due` | Attention due flag 0/1 |
| 19 | `s_risk` | Instantaneous score 0–100; -1 unknown |
| 20 | `s_adjusted` | Interaction-adjusted score 0–100; -1 unknown |
| 21 | `s_exposure_s` | Continuous exposure in seconds |
| 22 | `s_persistence` | Exposure/tolerance ratio; nan unknown |
| 23 | `s_trend_h` | Historical trend (percentage points/h); nan unknown |
| 24 | `s_due` | Attention due flag 0/1 |
| 25 | `l_risk` | Instantaneous score 0–100; -1 unknown |
| 26 | `l_adjusted` | Interaction-adjusted score 0–100; -1 unknown |
| 27 | `l_exposure_s` | Continuous exposure in seconds |
| 28 | `l_persistence` | Exposure/tolerance ratio; nan unknown |
| 29 | `l_trend_h` | Historical trend (lux/h); nan unknown |
| 30 | `l_due` | Attention due flag 0/1 |
| 31 | `interactions` | Bits 0–2: dehydration, heat/light stress, root stress |
| 32 | `dominant_type` | SensorType ordinal; -1 absent |
| 33 | `dominant_source` | PrioritySource ordinal; -1 absent |
| 34 | `dominant_deviation` | Deviation ordinal; -1 absent |
| 35 | `state` | Consolidated PlantState ordinal |
| 36 | `pending_state` | Pending state or current state ordinal |
| 37 | `transition_pending` | Boolean 0/1 |
| 38 | `coverage` | Adequate data coverage, 0/1 |
| 39 | `alert_bits` | Packed seven four-bit alert checkpoint values |
| 40 | `utc_day` | Current UTC day ordinal; 0 without UTC |
| 41 | `partial_lux_h` | Current accumulated lux·h; nan without UTC |
| 42 | `covered_s` | Current valid integration coverage in seconds; 0 without UTC |
| 43 | `completed_day` | Stored completed UTC day ordinal; 0 absent |
| 44 | `completed_valid` | Previous valid UTC day available, 0/1 |
| 45 | `completed_lux_h` | Previous valid day lux·h; nan unavailable |
| 46 | `low_days` | Consecutive deficient days; 0 if unavailable |
| 47 | `high_days` | Consecutive excessive days; 0 if unavailable |

## Enum mappings

The development definitions use zero-based ordinals in declaration order:

| Enum | Ordinals in order |
|---|---|
| `SensorType` | TEMPERATURE, AIR_HUMIDITY, SOIL_MOISTURE, LIGHT |
| `Deviation` | BELOW, NONE, ABOVE, UNKNOWN |
| `PrioritySource` | INSTANTANEOUS, DAILY_LIGHT |
| `PlantState` | HAPPY, THIRSTY, OVERWATERED, HOT, COLD, LOW_LIGHT, EXCESS_LIGHT, SLEEPING, UNKNOWN |
| `AlertCondition` | COLD, HOT, DRY_SOIL, WET_SOIL, EXCESS_LIGHT, DAILY_LOW_LIGHT, DAILY_EXCESS_LIGHT |
| `AlertEventType` | OPENED, ESCALATED, REMINDER, RESOLVED |

Confirm the core enum declarations against the exact firmware revision before analysing logs. Alert checkpoint encoding is described in [storage](STORAGE.md).

## Export procedure

From `TErraBuddy/`, with the serial monitor closed:

```bash
python -m pip install pyserial
python extract_logs.py /dev/ttyUSB0 --out validation48h
```

The extractor uses 115200 baud, stops logging, obtains file sizes and reads exact byte counts between framing markers. It refuses to overwrite output files, retains `.part` on incomplete transfer and checks the final marker. Device logs are not erased. Opening serial may reset the board; logging remains stopped after export until restarted or rebooted. `LOG_CLEAR` is destructive and restarts recording on success. Export before uploading LittleFS. The CSV row buffer is 640 bytes; an overlong row fails instead of being recorded. Storage guards and flush/close reduce but do not eliminate loss on interruption.

## Diagnostic OLED

[`DiagnosticDisplay`](../TErraBuddy/src/DiagnosticDisplay.cpp) uses U8g2 with `U8G2_SH1107_SEEED_128X128_F_HW_I2C`, rotation `U8G2_R0` and address `0x3C` (shifted for U8g2). It displays four sensor readings, WiFi, UTC, LittleFS, NVS, logger health and uptime. Sensor statuses are `OK`, `WAIT`, `ERR`, `STALE`, `OFF`; freshness is limited to 1.5 times the sampling period. Buffer rendering occurs outside the shared I2C mutex; transfer uses a 100 ms lock timeout. The ADC asterisk warns that a valid reading does not establish physical probe presence. NVS status reflects initialisation, not every save result. The interface is temporary, not the final frontend.
