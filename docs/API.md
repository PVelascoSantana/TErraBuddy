# REST API contract — initial proposal

Version 1, same-origin HTTP, JSON UTF-8. Both development mock and ESP32 implement the same paths and response shapes. Relative URLs in the frontend. All example readings are simulated, not care recommendations.

## Endpoints
| Method | Path | Version | Purpose |
|---|---|---|---|
| GET | /api/status | V2 | Latest evaluated snapshot |
| GET | /api/species | V3 | Species catalog (array) |
| GET | /api/species/{id} | V3 | Single species profile |
| GET | /api/config | V3 | Current non-secret configuration |
| PUT | /api/config | V3 | Replace validated non-secret configuration |
| GET | /api/animations | V3 | Available animation variants (array) |

## GET /api/status
```json
{
  "name": "Mi helecho",
  "speciesId": null,
  "state": "thirsty",
  "sensors": {
    "soilMoisture": 18,
    "temperature": 21.5,
    "airHumidity": 58,
    "light": 2400
  },
  "sensorStatus": {
    "soilMoisture": "ok",
    "temperature": "ok",
    "airHumidity": "ok",
    "light": "ok"
  },
  "alerts": ["low_soil_moisture"],
  "sampleAgeMs": 800
}
```
Units: soilMoisture = relative calibrated 0–100%; temperature = °C; airHumidity = relative 0–100%; light = lux. Invalid or unavailable values are null, with status `unavailable`, `invalid`, `stale` or `uncalibrated` as appropriate (`ok` otherwise). `sampleAgeMs` is snapshot age, null before first sample; stale threshold must be configurable/documented. Allowed states: happy, thirsty, hot, cold, sleeping, unknown. Alert codes: low_soil_moisture, high_soil_moisture, low_temperature, high_temperature, low_light, high_light, low_air_humidity, high_air_humidity, sensor_unavailable. No alerts for unvalidated thresholds. Frontend maps codes to localized text, never computes plant state.

## Species profile (list entries and individual response)
```json
{
  "id": "example-fern",
  "commonName": "Helecho (ejemplo)",
  "scientificName": null,
  "description": "Perfil pendiente de identificación y validación.",
  "image": null,
  "sources": [],
  "requirements": {
    "soilMoisture": {"min": null, "max": null},
    "temperature": {"min": null, "max": null},
    "airHumidity": {"min": null, "max": null},
    "light": {"min": null, "max": null}
  }
}
```
Null bounds mean not established. Source citations and calibration assumptions are required for real thresholds. Unknown IDs return 404.

## Configuration
GET and successful PUT return the same shape. PUT replaces all fields; reject invalid or incomplete payloads atomically. Effective thresholds inherit the selected species bounds unless a non-null override is present; if neither exists, skip that bound.
```json
{
  "name": "Mi helecho",
  "speciesId": null,
  "animationVariant": "default",
  "thresholdOverrides": {
    "soilMoisture": {"min": null, "max": null},
    "temperature": {"min": null, "max": null},
    "airHumidity": {"min": null, "max": null},
    "light": {"min": null, "max": null}
  }
}
```
Validate name length (1–40 characters), known species/variant, finite numbers, percentage bounds, nonnegative lux and min ≤ max for effective ranges. WiFi and Telegram credential provisioning are separate, deliberately deferred interfaces.

## Animations
Array of objects such as `[{"id":"default","name":"Clásica"}]`. Each variant supports the complete state set or falls back to default.

## Errors and frontend behavior
Error shape: `{"error":{"code":"invalid_config","message":"Invalid configuration"}}`. Use 400 malformed/invalid payload, 404 unknown resource, 503 temporarily unavailable, 500 unexpected failure. No credentials in errors. Use `Cache-Control: no-store` for dynamic responses. Poll every 5 seconds initially, prevent overlapping requests, show loading/error/stale UI and retry. A disconnected browser must not show simulated readings as real. Mock-only controls (if implemented) must never be shipped in production firmware.
