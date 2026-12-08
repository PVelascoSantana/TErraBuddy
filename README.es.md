# TErraBuddy

**Monitorización autónoma de plantas y evaluación del riesgo ambiental sobre ESP32**

[English](README.md) · Español

![C++](https://img.shields.io/badge/C%2B%2B-embedded-00599C) ![ESP32](https://img.shields.io/badge/ESP32-MCU-333333) ![FreeRTOS](https://img.shields.io/badge/FreeRTOS-concurrency-16803C) ![Arduino](https://img.shields.io/badge/Arduino-framework-00878F)

## Descripción general

TErraBuddy es un sistema embebido de monitorización de plantas que interpreta las mediciones ambientales según las necesidades de cada especie. Además de mostrar las lecturas, estima riesgos ambientales, realiza un seguimiento de las desviaciones persistentes y determina qué condiciones requieren atención.

El backend combina adquisición concurrente, un modelo de riesgo configurable, una máquina de estados estable y ciclos de vida independientes de alertas, con persistencia y registro experimental autónomo.

> **Fotografías del prototipo:** pendientes. La interfaz OLED actual es una herramienta de diagnóstico, no la interfaz final.

## Estado del desarrollo

| Área | Estado |
|---|---|
| Backend GPSAM, pasos 1–10 | Implementado y operativo |
| Persistencia NVS e integración lumínica UTC | Pruebas de desarrollo superadas en ESP32 según el informe |
| Ensayo autónomo de 48 horas | En curso; resultados pendientes |
| Suite de pruebas archivada | Pendiente de recompilación contra el firmware actual |
| Frontend final, servidor web y Telegram | Planificados |
| Detección automática de noche | Planificada |

## Características principales

- **Adquisición concurrente:** tres tareas periódicas FreeRTOS, sincronización del bus I2C y acceso seguro a las últimas lecturas.
- **Configuración por especie:** diez perfiles iniciales JSON versionados, cargados desde LittleFS sin modificar la lógica de evaluación.
- **GPSAM:** riesgos individuales y combinados, exposición continua, tendencias históricas e integración lumínica diaria.
- **Lógica de decisión:** prioridades lexicográficas dinámicas, histéresis y gestión independiente de activación, escalamiento, recordatorios y recuperación de alertas.
- **Persistencia:** selección de perfil, registros horarios y checkpoints de luz diaria y alertas, con comprobación de versión e integridad.
- **Validación autónoma:** registros CSV periódicos, eventos, extracción serie y diagnóstico OLED.
- **Doble referencia temporal:** tiempo monotónico para la lógica de control y UTC mediante SNTP para registros fechados y límites diarios.

## Tecnologías

| Tecnología | Función |
|---|---|
| C++ / Arduino / ESP32 | Firmware embebido e integración del hardware |
| FreeRTOS | Adquisición concurrente y sincronización |
| I2C / ADC | Interfaces de sensores digitales y analógicos |
| ArduinoJson / JSON / LittleFS | Perfiles botánicos y sistema de archivos |
| NVS / Preferences | Checkpoints persistentes |
| WiFi / SNTP | Sincronización horaria UTC |
| U8g2 | Diagnóstico OLED |
| Python / PySerial | Preparación de pruebas y extracción de registros |

## Arquitectura del software

```mermaid
flowchart TD
  S[Sensores / FreeRTOS] --> E[Riesgo individual e historial]
  P[Perfil botanico JSON] --> E
  E --> T[Evaluacion temporal]
  T --> C[Riesgos combinados]
  S --> D[Luz diaria UTC]
  P --> D
  D --> DT[Evaluacion temporal diaria]
  C --> Q[Prioridad dinamica]
  DT --> Q
  Q --> M[Estado de la planta]
  C --> A[Alertas independientes]
  DT --> A
  S --> N[Checkpoints NVS]
  D --> N
  A --> N
  M --> L[Registros LittleFS]
  A --> L
  C --> L
  S --> L
  S --> O[Diagnostico OLED]
```

La evaluación lumínica diaria interviene en las prioridades y las alertas por separado de las interacciones instantáneas. El sketch principal coordina los módulos. La evaluación instantánea puede continuar sin WiFi.

[Arquitectura e interfaces detalladas](docs/ARCHITECTURE.md)

## GPSAM

El **Generalized Plant Stress Assessment Model** es una heurística de ingeniería propia del proyecto. Estima riesgos ambientales a partir de umbrales botánicos, persistencia temporal, tendencias e interacciones, y ordena las condiciones para determinar estados y alertas. No es un modelo de estrés fisiológico validado científicamente.

Para las desviaciones admitidas fuera del intervalo óptimo:

$$R=\min\left(100,80\frac{|x-O|}{|C-O|}\right)$$

Aquí $x$ es el valor medido, $O$ el límite óptimo correspondiente y $C$ el crítico. El riesgo es cero dentro del intervalo óptimo, 80 en el límite crítico y se limita a 100.

Por ejemplo, con límites superiores hipotéticos de 25 °C (óptimo) y 35 °C (crítico), una lectura de 30 °C obtiene **40/100**. Estos valores ilustran el modelo, no las necesidades de una especie concreta.

Se conserva la gravedad desconocida sin inventar puntuaciones. La humedad ambiental se monitoriza, pero no se puntúa; el déficit lumínico se evalúa mediante exposición diaria.

[Especificación matemática completa](docs/GPSAM.md)

## Hardware

| Componente | Función | Muestreo |
|---|---|---|
| ESP32 | Controlador | — |
| SHT3X | Temperatura y humedad relativa ambiental | 30 s |
| BH1750 | Iluminancia | 30 s |
| YL-69 | Humedad relativa calibrada del sustrato | 300 s |
| SH1107 OLED | Diagnóstico de hardware 128×128 | ~1 s de refresco |

La calibración del suelo sigue siendo provisional. Su porcentaje es un índice relativo, no contenido volumétrico de agua; una lectura ADC válida no confirma la presencia física de la sonda.

[Conexiones, dependencias y calibración](docs/HARDWARE.md)

## Inicio rápido

1. Instalar Arduino IDE con soporte ESP32, ArduinoJson 7, Adafruit SHT31, BH1750 y U8g2.
2. Abrir `TErraBuddy/TErraBuddy.ino`. Comprobar pines y calibración en [`Config.h`](TErraBuddy/src/include/Config.h), y configurar `PROFILE_OVERRIDE`, `SOIL_READY` y las credenciales WiFi opcionales. El perfil alternativo predeterminado es `boston_fern`.
3. Cargar el catálogo botánico mediante el [procedimiento LittleFS](docs/BOTANICAL_PROFILES.md#uploading-the-catalogue-to-esp32-flash).
4. Compilar y cargar el firmware para la placa ESP32 y configuración de particiones seleccionadas.
5. Abrir el monitor serie a 115200 baudios y comprobar el OLED y el estado del registro.

**Importante:** no publicar credenciales WiFi reales. Exportar los registros antes de cargar una nueva imagen LittleFS. No cargar firmware de pruebas durante un ensayo autónomo.

[Instalación detallada](docs/HARDWARE.md#setup-and-operation) · [Extracción de registros](docs/DATA_LOGGING.md#export-procedure)

## Pruebas y validación

La [suite de pruebas](TErraBuddy/test/README.md) contiene 14 sketches independientes de Arduino para hardware, módulos e integración. Los informes históricos incluyen 18/18 comprobaciones de prioridad, 20/20 de estados y 18/18 de alertas superadas en C++11 de escritorio, además de las pruebas del paso 10 superadas en ESP32. El archivo reorganizado no se ha recompilado por completo contra el firmware actual y no constituye un nuevo informe de ejecución.

Está en curso un ensayo autónomo de 48 horas con un helecho de Boston, con aproximadamente 2.880 registros periódicos esperados. Los resultados están pendientes. El ensayo evalúa el funcionamiento del software y hardware, no la validez científica de GPSAM.

[Procedimiento de pruebas y metodología experimental](docs/VALIDATION.md)

## Metodología de desarrollo

TErraBuddy aplica principios de **desarrollo guiado por especificaciones (SDD)** con desarrollo asistido por IA y un flujo multiagente. Se especifica el comportamiento de cada módulo antes de implementarlo, revisarlo, probarlo y documentarlo de forma incremental.

El desarrollador humano toma las decisiones arquitectónicas y técnicas y colabora en la programación del backend. Cinco agentes especializados asisten en programación, documentación, botánica, investigación y frontend. Todo el directorio `test/`, incluidos sus sketches, script auxiliar y README, se ha generado **íntegramente mediante IA (100 %)**. Esta atribución no se extiende al backend desarrollado de forma colaborativa.

[Flujo de trabajo, responsabilidades y procedencia](docs/DEVELOPMENT.md)

## Documentación

Las guías técnicas se mantienen en inglés para evitar duplicidades.

| Guía | Contenido |
|---|---|
| [Arquitectura](docs/ARCHITECTURE.md) | Módulos, interfaces, concurrencia y flujo de datos |
| [GPSAM](docs/GPSAM.md) | Ecuaciones, interacciones, prioridades, estados y alertas |
| [Hardware](docs/HARDWARE.md) | Conexiones, dependencias, calibración e instalación |
| [Perfiles botánicos](docs/BOTANICAL_PROFILES.md) | Esquema JSON, confianza y carga del catálogo |
| [Persistencia](docs/STORAGE.md) | Formato NVS, CRC32, recuperación y checkpoints |
| [Registro de datos](docs/DATA_LOGGING.md) | Diccionario CSV de 47 campos, comandos y exportación |
| [Validación](docs/VALIDATION.md) | Pruebas, reproducibilidad y resultados experimentales |
| [Desarrollo](docs/DEVELOPMENT.md) | SDD, roles de IA y flujo incremental |

## Estructura del repositorio

```text
.
├── README.md
├── README.es.md
├── docs/                 # Guías técnicas
└── TErraBuddy/
    ├── data/plants/      # Catálogo botánico
    ├── src/include/      # Cabeceras y configuración
    ├── src/              # Implementaciones del backend
    ├── test/             # Sketches independientes de pruebas
    ├── extract_logs.py
    └── TErraBuddy.ino    # Firmware integrado de validación
```

## Hoja de ruta

- [x] Adquisición de sensores y catálogo botánico
- [x] Evaluación GPSAM, historial e interacciones
- [x] Prioridades dinámicas, máquina de estados y alertas
- [x] Persistencia, integración UTC y diagnóstico
- [x] Infraestructura de registro autónomo
- [ ] Completar el ensayo de 48 horas y analizar los registros
- [ ] Recompilar la suite archivada y mejorar la calibración
- [ ] Detección automática de noche
- [ ] Frontend final, servidor web ESP32 e integración Telegram
- [ ] Validación botánica y científica adicional

## Licencia

Pendiente de elección.