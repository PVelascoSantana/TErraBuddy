# TErraBuddy frontend

[Project README](../README.md) · [Architecture](../docs/ARCHITECTURE.md) · [Deployment](../docs/DEPLOYMENT.md) · [Validation](VALIDATION.md)

Lightweight, responsive web interface built with HTML, CSS and JavaScript and served directly from the ESP32 through LittleFS. It displays GPSAM assessments, sensor readings, plant expressions and alerts, and supports species selection, custom profiles and device configuration.

![TErraBuddy monitoring dashboard](../docs/assets/UI_pics/frontend_readme_main.png)

## Local development

From the `frontend/` directory, with Node.js and Python installed:

```bash
npm ci
npm run build
python3 tools/mock_server.py
```

Open [http://127.0.0.1:8000](http://127.0.0.1:8000). The mock server simulates monitoring scenarios (no real data)

## Structure

| Directory | Contents |
|---|---|
| `src/` | HTML, CSS, JavaScript and SVG assets |
| `fixtures/` | Simulated monitoring data and scenarios |
| `tools/` | Build, mock server and asset utilities |
| `package.json` | Development dependencies and npm scripts |
| `package-lock.json` | Locked dependency versions for reproducible builds |
| `../test/frontend/` | Frontend tests |

## Build and test

```bash
npm run build
npm test
```

The build generates minified assets in `../TErraBuddy/data/www/`, with a web payload budget of 192 KiB. Edit the source files in `src/`, not the generated assets.

See the [deployment guide](../docs/DEPLOYMENT.md) to install the application on the ESP32 and the [validation report](VALIDATION.md) for test results.