# TErraBuddy

[English](#english) | [Español](#español)

## English

### Overview

TErraBuddy is an ESP32-based plant monitoring project designed to evaluate environmental conditions, assess plant health risks and prioritise alerts according to the needs of each plant species.

The project monitors soil moisture, temperature, air humidity and light. Only soil moisture, temperature and light participate in the initial GPSAM risk model.

### Development methodology

TErraBuddy combines **AI-assisted software development**, a **multi-agent workflow** and principles of **Spec-Driven Development (SDD)**.

AI-assisted software development integrates artificial intelligence into the software engineering process while maintaining active human participation in technical decisions and implementation.

Spec-Driven Development establishes requirements, expected behaviour and module responsibilities before implementation, providing a common reference for both the developer and AI agents.

#### Agent roles

| Role | Responsibility |
| --- | --- |
| Human developer | Architecture, technical decisions and collaborative programming. |
| Programming agent | Backend design and implementation in collaboration with the human developer, with an approximately equal contribution. |
| Documentation agent | Source code documentation and README maintenance. |
| Plant expert agent | Plant requirements and biological criteria for monitoring. |
| Research agent | Information gathering and research support. |
| Frontend agent | User interface development. |

#### Development workflow

The development approach is organised around the following stages:

1. Define functional requirements and plant monitoring criteria.
2. Specify the responsibilities and expected behaviour of each software module.
3. Implement the software collaboratively with the programming agent.
4. Review and test the implementation against its specifications.
5. Document the modules and update the project documentation as development progresses.

This approach aims to demonstrate the developer's ability to coordinate specialised AI agents, translate requirements into software specifications and actively participate in software engineering tasks.

### Monitoring approach: GPSAM

The monitoring architecture uses the Generalized Plant Stress Assessment Model (GPSAM) to assess individual environmental risks on a scale from 0 to 100. Combined environmental conditions are evaluated separately, and risks are prioritised according to severity, urgency and persistence.

The instantaneous scoring equation and evaluation rules are documented below. The complete GPSAM model remains under development.

### Software architecture

The following table describes the defined module responsibilities. Implementation details are documented below as development progresses.

| Module | Responsibility |
| --- | --- |
| `SensorManager` | Sensor acquisition, calibration, filtering and validation. |
| `ProfileStore` | Loading and validation of JSON botanical profiles from LittleFS. |
| `HistoryManager` | Circular buffers, historical statistics, trends and continuous exposure durations. |
| `DailyLightTracker` | Daily light integration and consecutive-day tracking (within `HistoryManager` files). |
| `TemporalEvaluator` | Comparison of exposure durations against botanical tolerances. |
| `RiskEvaluator` | GPSAM implementation and individual risk assessment for each parameter (0–100). |

### Core data model: `Types.h`

The backend defines its core data types independently of hardware drivers and Arduino-specific libraries. It uses strongly typed enumerations, fixed-size data structures, explicit validity flags and confidence levels (`UNKNOWN`, `ESTIMATED`, `DOCUMENTED`).

| Data types | Purpose |
| --- | --- |
| `SensorReading`, `SensorSnapshot` | Individual measurements and snapshots of the four monitored parameters. |
| `Threshold`, `ParameterLimits`, `PlantProfile` | Species-specific optimal and critical limits, threshold confidence and daily light requirements. |
| `ParameterHistory`, `DailyLightExposure` | Historical statistics, trends, exposure durations and accumulated daily light in lux-hours. |
| `RiskAssessment` | Individual risk score, severity, deviation, urgency, damage speed, exposure duration, trend and confidence. |
| `PlantStatus` | Global plant state, three individual risk assessments, dominant risk and night indicator. |

### Sensor abstraction and periodic acquisition

`SensorManager` encapsulates hardware access and exposes the latest measurements through `getSnapshot()`. Three independent FreeRTOS tasks perform periodic acquisition using `vTaskDelayUntil()`.

| Sensor | Measurements | Current test period | Planned period (commented out) |
| --- | --- | --- | --- |
| SHT3X | Temperature (°C), relative air humidity (%) | 3 s | 30 s |
| BH1750 | Illuminance (lux) | 3 s | 30 s |
| Analog soil sensor | Calibrated relative moisture (%) | 10 s | 300 s |

- The I2C mutex serialises bus access; the snapshot mutex protects reading and updating the shared snapshot. `getI2CMutex()` exposes the bus mutex for cooperating modules.
- Temperature and air humidity are acquired together and share a timestamp. Timestamps use `millis()` (milliseconds since boot). A snapshot contains the latest reading of each parameter, not necessarily simultaneous measurements.
- Soil moisture is calculated from the average of 16 ADC samples, mapped between the dry and wet calibration values and clamped to 0–100%. This is a relative calibrated index, not volumetric water content.
- Temperature, air humidity and light readings are validated. Soil readings are currently always marked valid.
- `Config.h` centralises GPIO assignments, I2C addresses, sampling periods, soil calibration and FreeRTOS task settings.

A standalone serial test sketch is provided to check readings, acquisition periods, timestamps and concurrent operation. At the end of the sensor acquisition stage, automatic sensor recovery, historical storage, risk assessment and frontend integration remained pending.

### Botanical profile management

`ProfileStore` loads versioned JSON botanical profiles from LittleFS using ArduinoJson 7. The initial catalogue contains ten profiles under `data/plants/`, one file per species. Species can be added without modifying the firmware's profile loading or risk evaluation logic.

#### JSON schema (version 1)

| Field | Description |
| --- | --- |
| `schema_version` | Schema version (currently 1). |
| `id`, `slug` | Numerical identifier and textual identifier matching the filename. Both must be unique across the catalogue. |
| `name`, `scientific_name` | Common and scientific names. |
| `provisional`, `identification_confirmed` | Profile validation and species identification flags. |
| `temperature` | Temperature thresholds (°C). |
| `soil_moisture` | Relative calibrated soil moisture thresholds (%). |
| `light` | Instantaneous illuminance thresholds (lux). |
| `daily_light` | Daily accumulated light exposure thresholds (lux·h). |
| `persistence` | Exposure durations used for alert evaluation. |
| `sources` | Botanical references grouped by environmental parameter. |

Each environmental parameter defines `critical_min`, `optimal_min`, `optimal_max` and `critical_max`. Each threshold consists of a value and a confidence code, for example:

```json
{"critical_min": {"value": 12, "confidence": "M"}}
```

| JSON confidence | Meaning | C++ representation |
| --- | --- | --- |
| `A` | High confidence, documented value | `DOCUMENTED` |
| `M` | Medium confidence, derived value | `ESTIMATED` |
| `B` | Low confidence, experimental estimation | `ESTIMATED` |
| `ND` | Unknown, represented as `null` | `UNKNOWN` |

Persistence durations use the same value/confidence structure. They are expressed in seconds, except `persistence.daily_light.below_optimal_days` and `above_optimal_days`, which are expressed in consecutive days and converted to seconds on loading. Tracking consecutive days is not implemented by the loader itself.

#### Implementation and validation

- `ProfileStore.h` defines the public interface, `ProfileDuration`, `PersistenceLimits` and `BotanicalProfile`. The latter contains a core `PlantProfile`, extended daily light limits, temporal tolerances and botanical metadata.
- `ProfileStore.cpp` mounts LittleFS without automatic formatting and loads the requested profile into RAM through `ProfileStore::load()`, avoiding repeated filesystem reads during evaluation.
- The loader checks schema version, nonzero 16-bit IDs, slug syntax and filename agreement, required metadata, data types, finite numerical values, parameter-specific ranges and nondecreasing ordering of known thresholds. Profile files are limited to 16 KiB. Slugs contain only lowercase ASCII letters, digits and underscores, with a maximum length of 47 characters.
- Known soil moisture thresholds must be between 0 and 100; light and daily light thresholds must be nonnegative. Temperature thresholds must be finite. Known persistence durations must be positive integers, with overflow checks during conversion.
- Unknown numerical thresholds become `NAN`; unknown durations use `seconds = 0` and `known = false`. The output is updated only after the entire profile passes validation.
- The original M/B distinction, `sources` and `identification_confirmed` remain in JSON and are not preserved separately in the loaded C++ profile. Catalogue-wide ID uniqueness is a requirement, not a check performed by the individual profile loader.

#### Uploading the catalogue to ESP32 flash

The JSON catalogue is stored in LittleFS independently of the firmware.

1. Install ArduinoJson 7 using the Arduino IDE Library Manager.
2. Download the [Arduino LittleFS Filesystem Uploader](https://github.com/earlephilhower/arduino-littlefs-upload/releases) `.vsix` extension, place it in `~/.arduinoIDE/plugins/` and restart Arduino IDE.
3. Place the JSON files in the sketch's `data/plants/` directory.
4. Connect the ESP32, select its serial port and close the Serial Monitor.
5. Open the command palette with `Ctrl + Shift + P` and select `Upload LittleFS to Pico/ESP8266/ESP32`.
6. The uploader builds and writes a filesystem image. Reopen the Serial Monitor and reset the ESP32.

The current setup uses 4 MB of flash and a LittleFS partition of approximately 1.375 MiB beginning at `0x290000`. These values are specific to the current partition configuration.

#### Adding a species

Copy an existing profile, assign a unique nonzero ID and slug, rename the file to match the slug, define thresholds, temporal tolerances and references, and preserve unknown values as `null` with confidence `ND`. Upload the filesystem again after adding or modifying JSON files. No changes to the profile loader are required.

#### Validation status

Firmware compilation and LittleFS upload have been reported successful, including the uploader's flash integrity verification. A standalone test sketch is provided to load and validate all ten profiles; its final runtime result has not yet been recorded. Botanical thresholds remain provisional and require experimental validation.

### Instantaneous risk evaluation

`RiskEvaluator` implements the first stage of GPSAM as a stateless, hardware-independent evaluator. It receives a `SensorReading` and species-specific `ParameterLimits`, and returns a `RiskAssessment` without maintaining history or accessing hardware.

For supported deviations outside the optimal interval, the model uses linear interpolation and extrapolation, capped at 100:

$$
R=\min\left(100,\frac{|x-O|}{|C-O|}\cdot80\right)
$$

Where $x$ is the measured value, $O$ is the corresponding optimal boundary, $C$ is the corresponding critical boundary, and $R$ is the risk score. Inside the optimal interval, the score is zero. At a critical boundary it is 80. The score is rounded to the nearest integer after saturation.

| Score | Risk level |
| --- | --- |
| 0–19 | `OPTIMAL` |
| 20–39 | `MILD` |
| 40–59 | `MODERATE` |
| 60–79 | `SEVERE` |
| 80–100 | `CRITICAL` |

- Temperature and soil moisture are evaluated in both deviation directions; instantaneous light is evaluated within or above its optimal interval. Air humidity and instantaneous light deficiency are excluded from numerical evaluation.
- Invalid or non-finite readings, missing optimal boundaries, or missing or inconsistent critical boundaries required for a deviation yield an invalid assessment with level `UNKNOWN`. A known deviation direction may still be retained. Critical boundaries are not required for an in-range reading.
- Confidence is `DOCUMENTED` only when both thresholds used for scoring (or both optimal boundaries for an in-range reading) are documented; otherwise a valid assessment is `ESTIMATED`.
- Consumers must check `valid` before interpreting `score`: an unknown assessment has a zero-initialised numerical field, not a meaningful zero-risk score. `OPTIMAL` as a severity category also includes small nonzero deviations.
- A standalone test sketch loads the Boston fern profile from LittleFS and performs 14 deterministic tests with simulated readings. The test outcome has not been explicitly reported.

This interpolation model is an experimental engineering heuristic, not a validated biological damage model. Temporal persistence, historical trends and cumulative light exposure are implemented in the subsequent stage. Combined risks and dynamic prioritisation remain pending.

### Temporal and historical risk evaluation

GPSAM now distinguishes transient deviations from persistent adverse conditions. Temporal persistence and historical trends remain separate from instantaneous risk scores.

`HistoryManager` maintains a circular buffer of up to 16 valid samples for each of temperature, soil moisture and light. Continuous exposure counters are independent of buffer capacity. `TemporalEvaluator` compares exposure against species-specific tolerances. `DailyLightTracker`, defined in `HistoryManager.h` and implemented in `HistoryManager.cpp`, integrates light exposure across explicitly opened and closed days.

#### Mathematical model

Temporal persistence is dimensionless:

$$P=\frac{t_{\mathrm{exposure}}}{t_{\mathrm{tolerance}}}$$

Both durations are expressed in seconds. When $P<1$ the tolerance has not been reached; $P=1$ indicates it has been reached; $P>1$ indicates it has been exceeded. `attentionDue` is true when $P\geq1$. Unknown tolerances leave persistence unknown; the instantaneous score is not modified. The applicable tolerance is selected using actual threshold boundaries, not rounded scores.

The arithmetic mean, minimum and maximum describe the current historical window:

$$\bar{x}=\frac{1}{N}\sum_{i=1}^{N}x_i$$

Here $N$ is the number of stored valid measurements. The trend uses the oldest and newest samples:

$$T=\frac{x_{\mathrm{last}}-x_{\mathrm{first}}}{(t_{\mathrm{last}}-t_{\mathrm{first}})/3600}$$

With timestamps expressed in seconds, the units are °C/h, percentage points/h or lux/h. The implementation uses millisecond timestamps and a conversion factor of 3,600,000. Positive trends indicate increasing values, negative trends decreasing values; biological significance depends on the thresholds and deviation. A trend requires at least two samples.

Daily light exposure is integrated using the trapezoidal rule:

$$E=\sum_{i=1}^{N}\frac{L_{i-1}+L_i}{2}\frac{t_i-t_{i-1}}{3600}$$

$E$ is measured in lux-hours, $L_i$ in lux, $t_i$ in seconds, and $N$ is the number of integration intervals. The implementation uses milliseconds. Complete days are compared against optimal daily light limits; consecutive deficient or excessive days are tracked and converted to seconds for temporal evaluation. Daily evaluation does not assign a numerical instantaneous risk score.

#### Historical storage and integrity

| Parameter | Planned sampling period | Window with 16 samples |
| --- | --- | --- |
| Temperature | 30 s | 7.5 min |
| Light | 30 s | 7.5 min |
| Soil moisture | 300 s | 75 min |

These windows assume uninterrupted sampling at the planned periods (15 intervals); active test periods differ. Exposure is accumulated only when both endpoints violate the same threshold. Optimal deviations use strict comparisons and critical exposure includes equality. Duplicate or non-forward timestamps are rejected; unsigned timestamp subtraction handles counter rollover within the supported half-range. Invalid readings and excessive gaps reset historical continuity. Unknown thresholds do not contribute to exposure counters.

Daily light validation requires exactly 24 hours of coverage and known, ordered optimal daily thresholds. Incomplete or non-consecutive days break consecutive-day evidence. Day boundaries must be supplied by the caller; clock integration is pending.

#### Validation and limitations

A standalone sketch loads the Boston fern profile and performs 13 deterministic tests with simulated readings and timestamps, covering exposure, tolerance, recovery, trends, duplicates, gaps, rollover, light integration and consecutive deficient days. Results have not been explicitly reported.

History is RAM-only and is lost on restart. The buffer capacity and mathematical models are experimental engineering decisions. Real-time clock integration, live acquisition integration, persistent history, combined risk evaluation and dynamic prioritisation remain pending.

### Repository structure

The repository structure is provided at the end of this document. The responsibilities of `TErraBuddy.ino` are not documented yet.

---

## Español

### Descripción general

TErraBuddy es un proyecto de monitorización de plantas basado en ESP32, diseñado para evaluar las condiciones ambientales, determinar los riesgos para la salud de la planta y priorizar alertas según las necesidades de cada especie.

El proyecto monitoriza la humedad del sustrato, la temperatura, la humedad ambiental y la luz. Solo la humedad del sustrato, la temperatura y la luz participan en el modelo de riesgo GPSAM inicial.

### Metodología de desarrollo

TErraBuddy combina el **desarrollo de software asistido por IA (AI-assisted software development)**, un **flujo de trabajo multiagente** y los principios del **desarrollo guiado por especificaciones (Spec-Driven Development, SDD)**.

El desarrollo asistido por IA integra la inteligencia artificial en el proceso de ingeniería del software, manteniendo la participación activa del desarrollador humano en las decisiones técnicas y la implementación.

El desarrollo guiado por especificaciones establece los requisitos, el comportamiento esperado y las responsabilidades de los módulos antes de su implementación, proporcionando una referencia común para el desarrollador y los agentes de IA.

#### Roles de los agentes

| Rol | Responsabilidad |
| --- | --- |
| Desarrollador humano | Arquitectura, decisiones técnicas y programación colaborativa. |
| Agente de programación | Diseño e implementación del backend en colaboración con el desarrollador humano, con una contribución aproximadamente equitativa. |
| Agente de documentación | Documentación del código fuente y mantenimiento del README. |
| Agente experto en plantas | Requisitos de las plantas y criterios biológicos de monitorización. |
| Agente de investigación | Búsqueda de información y apoyo a la investigación. |
| Agente de frontend | Desarrollo de la interfaz de usuario. |

#### Flujo de desarrollo

El enfoque de desarrollo se organiza en las siguientes etapas:

1. Definir los requisitos funcionales y los criterios de monitorización.
2. Especificar las responsabilidades y el comportamiento esperado de cada módulo.
3. Implementar el software de forma colaborativa con el agente de programación.
4. Revisar y probar la implementación respecto a sus especificaciones.
5. Documentar los módulos y actualizar la documentación conforme avance el desarrollo.

Este enfoque pretende demostrar la capacidad del desarrollador para coordinar agentes de IA especializados, traducir requisitos en especificaciones de software y participar activamente en las tareas de ingeniería del software.

### Enfoque de monitorización: GPSAM

La arquitectura de monitorización utiliza el Generalized Plant Stress Assessment Model (GPSAM), o modelo generalizado de evaluación del estrés vegetal, para evaluar los riesgos ambientales individuales en una escala de 0 a 100. Las condiciones ambientales combinadas se evalúan por separado y los riesgos se priorizan según su gravedad, urgencia y persistencia.

La ecuación de puntuación instantánea y sus reglas de evaluación se documentan más adelante. El modelo GPSAM completo sigue en desarrollo.

### Arquitectura del software

La siguiente tabla describe las responsabilidades definidas para cada módulo. Los detalles de implementación se documentan a continuación conforme avanza el desarrollo.

| Módulo | Responsabilidad |
| --- | --- |
| `SensorManager` | Lectura, calibración, filtrado y validación de sensores. |
| `ProfileStore` | Carga y validación de perfiles botánicos JSON desde LittleFS. |
| `HistoryManager` | Buffers circulares, estadísticas históricas, tendencias y tiempos de exposición continua. |
| `DailyLightTracker` | Integración lumínica diaria y seguimiento de días consecutivos (en los archivos de `HistoryManager`). |
| `TemporalEvaluator` | Comparación de tiempos de exposición con las tolerancias botánicas. |
| `RiskEvaluator` | Implementación del GPSAM y cálculo del riesgo individual de cada parámetro (0–100). |

### Modelo de datos central: `Types.h`

El backend define sus tipos de datos centrales de forma independiente de los controladores de hardware y las bibliotecas específicas de Arduino. Utiliza enumeraciones fuertemente tipadas, estructuras de tamaño fijo, indicadores explícitos de validez y niveles de confianza (`UNKNOWN`, `ESTIMATED`, `DOCUMENTED`).

| Tipos de datos | Finalidad |
| --- | --- |
| `SensorReading`, `SensorSnapshot` | Mediciones individuales y conjuntos de lecturas de los cuatro parámetros monitorizados. |
| `Threshold`, `ParameterLimits`, `PlantProfile` | Límites óptimos y críticos por especie, confianza de los umbrales y necesidades diarias de luz. |
| `ParameterHistory`, `DailyLightExposure` | Estadísticas históricas, tendencias, tiempos de exposición y luz diaria acumulada en lux-hora. |
| `RiskAssessment` | Puntuación de riesgo individual, gravedad, desviación, urgencia, velocidad de daño, tiempo de exposición, tendencia y confianza. |
| `PlantStatus` | Estado global de la planta, tres evaluaciones de riesgo individuales, riesgo dominante e indicador nocturno. |

### Abstracción de sensores y adquisición periódica

`SensorManager` encapsula el acceso al hardware y proporciona las últimas mediciones mediante `getSnapshot()`. Tres tareas independientes de FreeRTOS realizan la adquisición periódica mediante `vTaskDelayUntil()`.

| Sensor | Mediciones | Periodo actual de pruebas | Periodo previsto (comentado) |
| --- | --- | --- | --- |
| SHT3X | Temperatura (°C), humedad relativa ambiental (%) | 3 s | 30 s |
| BH1750 | Iluminancia (lux) | 3 s | 30 s |
| Sensor analógico de suelo | Humedad relativa calibrada (%) | 10 s | 300 s |

- Un mutex serializa el acceso al bus I2C y otro protege las lecturas y actualizaciones del conjunto de mediciones. `getI2CMutex()` permite compartir el mutex del bus con otros módulos que respeten este mecanismo.
- La temperatura y la humedad ambiental se adquieren conjuntamente y comparten marca temporal. Las marcas temporales utilizan `millis()` (milisegundos desde el arranque). El conjunto contiene la última lectura de cada parámetro, no necesariamente simultánea.
- La humedad del sustrato se calcula promediando 16 muestras del ADC, convirtiendo el resultado según los valores de calibración seco y húmedo y limitándolo al intervalo 0–100 %. Es un índice relativo calibrado, no contenido volumétrico de agua.
- Se validan las lecturas de temperatura, humedad ambiental y luz. Las lecturas del suelo se marcan siempre como válidas en esta versión.
- `Config.h` centraliza los pines GPIO, direcciones I2C, periodos de muestreo, calibración del suelo y configuración de las tareas FreeRTOS.

Se dispone de un sketch independiente de pruebas por puerto serie para comprobar las lecturas, los periodos de adquisición, las marcas temporales y el funcionamiento concurrente. La recuperación automática de sensores, el almacenamiento histórico, la evaluación de riesgos y la integración del frontend siguen pendientes en esta fase.

### Gestión de perfiles botánicos

`ProfileStore` carga perfiles botánicos JSON versionados desde LittleFS mediante ArduinoJson 7. El catálogo inicial contiene diez perfiles en `data/plants/`, con un archivo por especie. Se pueden añadir especies sin modificar la lógica de carga de perfiles ni de evaluación de riesgos del firmware.

#### Esquema JSON (versión 1)

| Campo | Descripción |
| --- | --- |
| `schema_version` | Versión del esquema (actualmente 1). |
| `id`, `slug` | Identificador numérico y textual coincidente con el nombre del archivo. Ambos deben ser únicos en el catálogo. |
| `name`, `scientific_name` | Nombre común y científico. |
| `provisional`, `identification_confirmed` | Indicadores de validación del perfil y confirmación de la especie. |
| `temperature` | Umbrales de temperatura (°C). |
| `soil_moisture` | Umbrales de humedad relativa calibrada del sustrato (%). |
| `light` | Umbrales instantáneos de iluminancia (lux). |
| `daily_light` | Umbrales de exposición diaria acumulada a la luz (lux·h). |
| `persistence` | Duraciones de exposición utilizadas para evaluar alertas. |
| `sources` | Referencias botánicas agrupadas por parámetro ambiental. |

Cada parámetro ambiental define `critical_min`, `optimal_min`, `optimal_max` y `critical_max`. Cada umbral contiene un valor y un código de confianza, por ejemplo:

```json
{"critical_min": {"value": 12, "confidence": "M"}}
```

| Confianza JSON | Significado | Representación en C++ |
| --- | --- | --- |
| `A` | Confianza alta, valor documentado | `DOCUMENTED` |
| `M` | Confianza media, valor derivado | `ESTIMATED` |
| `B` | Confianza baja, estimación experimental | `ESTIMATED` |
| `ND` | Desconocido, representado como `null` | `UNKNOWN` |

Las duraciones de persistencia utilizan la misma estructura de valor y confianza. Se expresan en segundos, excepto `persistence.daily_light.below_optimal_days` y `above_optimal_days`, expresadas en días consecutivos y convertidas a segundos durante la carga. El cargador no implementa por sí mismo el seguimiento de días consecutivos.

#### Implementación y validación

- `ProfileStore.h` define la interfaz pública, `ProfileDuration`, `PersistenceLimits` y `BotanicalProfile`. Esta última contiene un `PlantProfile`, límites ampliados de luz diaria, tolerancias temporales y metadatos botánicos.
- `ProfileStore.cpp` monta LittleFS sin formateo automático y carga el perfil solicitado en RAM mediante `ProfileStore::load()`, evitando accesos repetidos al sistema de archivos durante la evaluación.
- El cargador comprueba la versión del esquema, los identificadores de 16 bits distintos de cero, la sintaxis del slug y su coincidencia con el nombre del archivo, los metadatos obligatorios, los tipos de datos, los valores numéricos finitos, los rangos específicos y el orden no decreciente de los umbrales conocidos. Los archivos tienen un límite de 16 KiB. Los slugs admiten letras ASCII minúsculas, dígitos y guiones bajos, con un máximo de 47 caracteres.
- Los umbrales conocidos de humedad del sustrato deben estar entre 0 y 100; los de luz y luz diaria deben ser no negativos. Los de temperatura deben ser finitos. Las duraciones conocidas deben ser enteros positivos, con comprobación de desbordamiento durante la conversión.
- Los umbrales numéricos desconocidos se representan como `NAN`; las duraciones desconocidas utilizan `seconds = 0` y `known = false`. El perfil de salida solo se actualiza tras superar toda la validación.
- La distinción original entre M y B, `sources` e `identification_confirmed` permanecen en el JSON y no se conservan de forma diferenciada en el perfil C++ cargado. La unicidad de identificadores en todo el catálogo es un requisito, no una comprobación realizada por el cargador individual.

#### Carga del catálogo en la memoria flash del ESP32

El catálogo JSON se almacena en LittleFS independientemente del firmware.

1. Instalar ArduinoJson 7 mediante el gestor de bibliotecas de Arduino IDE.
2. Descargar la extensión `.vsix` de [Arduino LittleFS Filesystem Uploader](https://github.com/earlephilhower/arduino-littlefs-upload/releases), colocarla en `~/.arduinoIDE/plugins/` y reiniciar Arduino IDE.
3. Colocar los JSON en el directorio `data/plants/` del sketch.
4. Conectar el ESP32, seleccionar su puerto serie y cerrar el monitor serie.
5. Abrir la paleta de comandos con `Ctrl + Shift + P` y seleccionar `Upload LittleFS to Pico/ESP8266/ESP32`.
6. La herramienta genera y escribe una imagen del sistema de archivos. Volver a abrir el monitor serie y reiniciar el ESP32.

La configuración actual utiliza 4 MB de flash y una partición LittleFS de aproximadamente 1,375 MiB que comienza en `0x290000`. Estos valores dependen de la configuración de particiones actual.

#### Añadir una especie

Copiar un perfil existente, asignar un ID distinto de cero y un slug únicos, renombrar el archivo para que coincida con el slug, definir los umbrales, las tolerancias temporales y las referencias, y conservar los valores desconocidos como `null` con confianza `ND`. Volver a cargar el sistema de archivos tras añadir o modificar los JSON. No se requieren cambios en el cargador de perfiles.

#### Estado de validación

Se ha comunicado que la compilación del firmware y la carga de LittleFS se han completado correctamente, incluida la verificación de integridad realizada por la herramienta de carga. Se dispone de un sketch independiente para cargar y validar los diez perfiles; su resultado final en ejecución todavía no se ha registrado. Los umbrales botánicos son provisionales y requieren validación experimental.

### Evaluación instantánea de riesgos

`RiskEvaluator` implementa la primera etapa de GPSAM como un evaluador sin estado e independiente del hardware. Recibe una estructura `SensorReading` y los límites `ParameterLimits` de la especie, y devuelve un `RiskAssessment` sin mantener un historial ni acceder al hardware.

Para las desviaciones admitidas fuera del intervalo óptimo, el modelo utiliza interpolación y extrapolación lineales, con un máximo de 100:

$$
R=\min\left(100,\frac{|x-O|}{|C-O|}\cdot80\right)
$$

Donde $x$ es el valor medido, $O$ es el límite óptimo correspondiente, $C$ es el límite crítico correspondiente y $R$ es la puntuación de riesgo. Dentro del intervalo óptimo, la puntuación es cero. En el límite crítico es 80. La puntuación se redondea al entero más próximo tras aplicar el límite máximo.

| Puntuación | Nivel de riesgo |
| --- | --- |
| 0–19 | `OPTIMAL` (óptimo) |
| 20–39 | `MILD` (leve) |
| 40–59 | `MODERATE` (moderado) |
| 60–79 | `SEVERE` (grave) |
| 80–100 | `CRITICAL` (crítico) |

- La temperatura y la humedad del sustrato se evalúan en ambas direcciones; la luz instantánea se evalúa dentro o por encima del intervalo óptimo. La humedad ambiental y el déficit instantáneo de luz quedan excluidos de la evaluación numérica.
- Las lecturas inválidas o no finitas, los límites óptimos desconocidos y los límites críticos desconocidos o incoherentes necesarios para evaluar una desviación producen una evaluación inválida de nivel `UNKNOWN`. Se puede conservar la dirección de desviación conocida. Las lecturas dentro del intervalo óptimo no requieren límites críticos.
- La confianza es `DOCUMENTED` únicamente cuando los dos umbrales utilizados para calcular el riesgo (o ambos límites óptimos para una lectura dentro del intervalo) están documentados; en caso contrario, una evaluación válida es `ESTIMATED`.
- Los módulos consumidores deben comprobar `valid` antes de interpretar `score`: una evaluación desconocida contiene un campo numérico inicializado a cero, no una puntuación de riesgo válida. La categoría de gravedad `OPTIMAL` también incluye pequeñas desviaciones con puntuación distinta de cero.
- Un sketch de pruebas independiente carga el perfil del helecho de Boston desde LittleFS y realiza 14 pruebas deterministas con mediciones simuladas. El resultado de las pruebas no se ha comunicado explícitamente.

Este modelo de interpolación es una heurística experimental de ingeniería, no un modelo validado de daño biológico. La persistencia temporal, las tendencias históricas y la exposición acumulada a la luz se implementan en la etapa siguiente. Los riesgos combinados y la priorización dinámica siguen pendientes.

### Evaluación temporal e histórica de riesgos

GPSAM distingue ahora desviaciones transitorias de condiciones adversas persistentes. La persistencia temporal y las tendencias históricas se mantienen separadas de las puntuaciones instantáneas.

`HistoryManager` mantiene un buffer circular de hasta 16 muestras válidas para cada parámetro: temperatura, humedad del sustrato y luz. Los contadores de exposición continua son independientes de la capacidad del buffer. `TemporalEvaluator` compara la exposición con las tolerancias de cada especie. `DailyLightTracker`, definido en `HistoryManager.h` e implementado en `HistoryManager.cpp`, integra la luz durante días abiertos y cerrados explícitamente.

#### Modelo matemático

La persistencia temporal es adimensional:

$$P=\frac{t_{\mathrm{exposure}}}{t_{\mathrm{tolerance}}}$$

Ambas duraciones se expresan en segundos. Si $P<1$ no se alcanza la tolerancia; $P=1$ indica que se ha alcanzado; $P>1$ indica que se ha superado. `attentionDue` se activa cuando $P\geq1$. Las tolerancias desconocidas dejan la persistencia indeterminada; la puntuación instantánea no se modifica. La tolerancia aplicable se selecciona según los umbrales reales, no según la puntuación redondeada.

La media aritmética, el mínimo y el máximo describen la ventana histórica actual:

$$\bar{x}=\frac{1}{N}\sum_{i=1}^{N}x_i$$

$N$ es el número de muestras válidas almacenadas. La tendencia utiliza las muestras más antigua y más reciente:

$$T=\frac{x_{\mathrm{last}}-x_{\mathrm{first}}}{(t_{\mathrm{last}}-t_{\mathrm{first}})/3600}$$

Con marcas temporales en segundos, las unidades son °C/h, puntos porcentuales/h o lux/h. La implementación utiliza milisegundos y un factor de conversión de 3.600.000. Una tendencia positiva indica aumento y una negativa descenso; su significado biológico depende de los umbrales y la desviación. Se necesitan al menos dos muestras.

La exposición lumínica diaria se integra mediante la regla del trapecio:

$$E=\sum_{i=1}^{N}\frac{L_{i-1}+L_i}{2}\frac{t_i-t_{i-1}}{3600}$$

$E$ se expresa en lux-hora, $L_i$ en lux, $t_i$ en segundos y $N$ es el número de intervalos de integración. La implementación utiliza milisegundos. Los días completos se comparan con los límites óptimos diarios; se contabilizan los días consecutivos de déficit o exceso y se convierten en segundos para la evaluación temporal. La evaluación diaria no asigna una puntuación numérica de riesgo instantáneo.

#### Almacenamiento histórico e integridad

| Parámetro | Periodo de muestreo previsto | Ventana con 16 muestras |
| --- | --- | --- |
| Temperatura | 30 s | 7,5 min |
| Luz | 30 s | 7,5 min |
| Humedad del sustrato | 300 s | 75 min |

Estas ventanas presuponen muestreo continuo con los periodos previstos (15 intervalos); los periodos activos de pruebas son distintos. La exposición se acumula solo cuando ambos extremos del intervalo incumplen el mismo umbral. Las desviaciones óptimas utilizan comparaciones estrictas y la exposición crítica incluye la igualdad. Se rechazan marcas temporales duplicadas o no ascendentes; la resta sin signo permite gestionar el desbordamiento del contador dentro del semirrango admitido. Las lecturas inválidas y los intervalos excesivos interrumpen la continuidad histórica. Los umbrales desconocidos no contribuyen a los contadores.

La validación de luz diaria exige exactamente 24 horas de cobertura y límites óptimos diarios conocidos y ordenados. Los días incompletos o no consecutivos interrumpen la evidencia de persistencia. El llamante debe proporcionar los límites diarios; la integración del reloj está pendiente.

#### Validación y limitaciones

Un sketch independiente carga el perfil del helecho de Boston y realiza 13 pruebas deterministas con lecturas y marcas temporales simuladas: exposición, tolerancia, recuperación, tendencias, duplicados, intervalos excesivos, desbordamiento, integración lumínica y días consecutivos de déficit. No se han comunicado explícitamente los resultados.

El historial reside en RAM y se pierde al reiniciar. La capacidad del buffer y los modelos matemáticos son decisiones experimentales de ingeniería. Quedan pendientes la integración del reloj en tiempo real, la adquisición de sensores en directo, la persistencia del historial, la evaluación de riesgos combinados y la priorización dinámica.

### Estructura del repositorio

Las responsabilidades de `TErraBuddy.ino` están pendientes de documentación.

```text
.
├── data/
│   └── plants/  # JSON profiles
├── src/
│   ├── HistoryManager.cpp
│   ├── include/
│   │   ├── Config.h
│   │   ├── HistoryManager.h
│   │   ├── ProfileStore.h
│   │   ├── RiskEvaluator.h
│   │   ├── SensorManager.h
│   │   ├── TemporalEvaluator.h
│   │   └── Types.h
│   ├── ProfileStore.cpp
│   ├── RiskEvaluator.cpp
│   ├── SensorManager.cpp
│   └── TemporalEvaluator.cpp
└── TErraBuddy.ino
```