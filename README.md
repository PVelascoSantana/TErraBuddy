# TErraBuddy

Autonomous plant monitoring and environmental risk assessment on ESP32

English · [Español](README.es.md)

![C++](https://img.shields.io/badge/C%2B%2B-embedded-00599C) ![ESP32](https://img.shields.io/badge/ESP32-MCU-333333) ![FreeRTOS](https://img.shields.io/badge/FreeRTOS-concurrency-16803C) ![Arduino](https://img.shields.io/badge/Arduino-framework-00878F) [![License: GPL-3.0](https://img.shields.io/badge/License-GPL--3.0-blue.svg)](LICENSE)

## Overview

TErraBuddy is a Tamagotchi-inspired embedded plant monitoring system built around the ESP32. It interprets environmental measurements according to the needs of each plant species and communicates which conditions require attention through an interactive local web interface.

Rather than simply displaying sensor readings, TErraBuddy evaluates environmental risks, tracks persistent deviations and considers interactions between environmental parameters. Its decision-making engine is powered by **GPSAM (Generalized Plant Stress Assessment Model)**, a custom heuristic developed for this project.

Developed as an academic project at the University of Granada, TErraBuddy combines embedded systems, botanical knowledge and an approachable interface to make everyday plant care more informative and engaging.

<p align="center">
  <img src="docs/assets/UI_pics/frontend_readme_main.png" alt="TErraBuddy monitoring dashboard" width="49%" />
  <img src="docs/assets/UI_pics/frontend_readme_main.png" alt="Assembled TErraBuddy academic prototype in the plant" width="49%" />
</p>

## Main features

- **Real-time monitoring:** temperature, relative air humidity, relative soil moisture and illuminance, acquired concurrently through FreeRTOS tasks.
- **Botanical catalogue:** ten built-in species profiles and a configurable custom profile, with runtime species selection.
- **GPSAM:** individual and combined environmental risks, continuous exposure, historical trends and daily light integration.
- **Decision logic:** dynamic priorities, nine plant states, state hysteresis, automatic nighttime detection and independent environmental alerts.
- **Local web interface:** live measurements, species catalogue, plant name personalisation, expression previews, care guidance and device settings.
- **WiFi provisioning:** initial network configuration through a temporary access point, with no hard-coded credentials required.
- **Persistent storage:** profile-aware monitoring checkpoints in NVS, with integrity checks. Runtime species selection and plant personalisation are session-only.
- **Experimental logging:** on-demand CSV records, event and context logs, and serial data extraction for research and validation.

## Software architecture

The firmware is implemented in C++ using the Arduino-ESP32 framework and FreeRTOS. Independent sensor acquisition tasks feed the modular GPSAM backend, which publishes coherent monitoring snapshots to the embedded HTTP server and local display. Botanical profiles and web assets are stored in LittleFS, while NVS retains compatible monitoring checkpoints and device settings. The frontend is built with HTML, CSS and JavaScript and runs directly from the ESP32 over the local network, without an external application server. Experimental logging operates independently of the ordinary monitoring workflow.

[Detailed architecture, module interfaces and data flow](docs/ARCHITECTURE.md)

## GPSAM

The **Generalized Plant Stress Assessment Model** is a project-specific engineering heuristic. It estimates environmental risks using botanical thresholds, temporal persistence, trends and interactions, then ranks conditions to determine plant states and alerts. It is not a scientifically validated physiological stress model.

For supported deviations outside the optimal interval:

$$R=\min\left(100,80\frac{|x-O|}{|C-O|}\right)$$

Here $x$ is the measured value, O the corresponding optimal boundary and C the critical boundary. The risk is zero within the optimal interval, 80 at the critical boundary and capped at 100.

For example, with hypothetical upper limits of 25 °C (optimal) and 35 °C (critical), a measurement of 30 °C gives a score of **40/100**. These values illustrate the model, not a particular species.

Unknown severity is preserved rather than replaced with a fabricated score. Air humidity is monitored but not scored; light deficiency is assessed through daily exposure.

[Full mathematical specification](docs/GPSAM.md)

## Hardware

| Component | Purpose |
|---|---|
| ESP32 | Controller |
| SHT3X | Temperature and relative air humidity |
| BH1750 | Illuminance |
| YL-69 | Relative calibrated soil moisture |
| SH1107 OLED | 128×128 local display |

Soil calibration remains provisional. Its percentage is a relative index, not volumetric water content, and ADC validity cannot establish probe presence (soil calibration is recommended).

## Quick start

1. Install Arduino IDE with the **esp32 by Espressif Systems** board package, ArduinoJson 7, Adafruit SHT31, BH1750 and U8g2.
2. Assemble the hardware and check the GPIO assignments and soil calibration in [`Config.h`](TErraBuddy/src/include/Config.h).
3. Open [`TErraBuddy/TErraBuddy.ino`](TErraBuddy/TErraBuddy.ino) and select the appropriate board and partition scheme. The tested configuration uses ESP32 Dev Module, 4 MB flash and the default 4 MB partition scheme.
4. Compile and upload the firmware, then upload the complete [`data/`](TErraBuddy/data/) directory as a **LittleFS** image, including the botanical profiles and prebuilt web assets. Follow the [deployment guide](docs/DEPLOYMENT.md).
5. On first startup, connect to the `TErraBuddy-Setup` WiFi network using the temporary password shown by the device. Open `http://192.168.4.1` and configure your local WiFi network.
6. Connect your browser to the same local network and open the device IP address displayed on the OLED or serial monitor (115200 baud). Select your plant species and configure the local time zone in the web interface.

The repository includes the prebuilt frontend, so Node.js is not required for normal installation. See the [frontend development guide](frontend/README.md) to modify and rebuild the interface.

**Important:** use a trusted local network. Export any experimental logs before replacing the LittleFS image, as uploading it replaces the filesystem contents.

## Testing and validation

TErraBuddy includes automated host-based tests for the firmware, management API, logging, WiFi provisioning and web interface, together with Arduino sketches for hardware checks and incremental GPSAM validation. Browser tests cover navigation, species management, production API integration and accessibility.

An autonomous experiment with a Boston fern (*Nephrolepis exaltata*) ran for approximately **50 hours**, collecting **2,958 monitoring records**. The resulting data were used to analyse sampling cadence, sensor behaviour, risk calculations, temporal persistence, daily light integration and state transitions. The experiment provides functional and mathematical evidence of the system's operation under the observed conditions; it does not establish biological validity for GPSAM.

| Resource | Contents |
|---|---|
| [Test suite](test/README.md) | Test organisation, requirements and execution instructions |
| [Validation and experimental results](docs/VALIDATION.md) | Hardware and software validation, 50-hour experiment, results and limitations |
| [Data logging](docs/DATA_LOGGING.md) | Experimental record formats, logging commands and data extraction |

## Development methodology

TErraBuddy follows **Spec-Driven Development (SDD)** principles through an AI-assisted, multi-agent workflow.

I define the system architecture, technical requirements and module specifications, actively participate in backend implementation, and review and validate the resulting software on physical hardware.

Five specialised agents assist with programming, documentation, botanical expertise, research and frontend development.

The testing infrastructure was developed with AI assistance; the original Arduino test suite, including its sketches, helper and README, was generated **100% by AI**.

[Development workflow and AI contributions](docs/DEVELOPMENT.md)

## Documentation

| Guide | Contents |
|---|---|
| [Architecture](docs/ARCHITECTURE.md) | Modules, interfaces, concurrency, storage and data flow |
| [GPSAM](docs/GPSAM.md) | Equations, interactions, priorities, states and alerts |
| [Botanical profiles](docs/BOTANICAL_PROFILES.md) | JSON schema, confidence levels and species catalogue |
| [Deployment](docs/DEPLOYMENT.md) | Hardware configuration, firmware upload, LittleFS and WiFi setup |
| [Data logging](docs/DATA_LOGGING.md) | Experimental records, commands and export |
| [Validation](docs/VALIDATION.md) | Test methodology, reproducibility and experimental results |
| [Development](docs/DEVELOPMENT.md) | SDD, AI roles and incremental workflow |
| [Frontend](frontend/README.md) | Web interface, development tools and build process |
| [Frontend](frontend/README.md) | Web interface, development tools and build process |

## License

TErraBuddy is distributed under the [GNU General Public License v3.0](LICENSE).
