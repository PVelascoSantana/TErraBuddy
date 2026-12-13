# TErraBuddy

Monitorización autónoma de plantas y evaluación de riesgos ambientales sobre ESP32

[English](README.md) · Español

![C++](https://img.shields.io/badge/C%2B%2B-embedded-00599C) ![ESP32](https://img.shields.io/badge/ESP32-MCU-333333) ![FreeRTOS](https://img.shields.io/badge/FreeRTOS-concurrency-16803C) ![Arduino](https://img.shields.io/badge/Arduino-framework-00878F) [![License: GPL-3.0](https://img.shields.io/badge/License-GPL--3.0-blue.svg)](LICENSE)

## Descripción general

TErraBuddy es un sistema embebido de monitorización de plantas inspirado en los Tamagotchi y desarrollado sobre ESP32. Interpreta las mediciones ambientales según las necesidades de cada especie y comunica qué condiciones requieren atención mediante una interfaz web local e interactiva.

En lugar de limitarse a mostrar los valores de los sensores, TErraBuddy evalúa los riesgos ambientales, realiza un seguimiento de las desviaciones persistentes y considera las interacciones entre parámetros ambientales. Su motor de decisión se basa en **GPSAM (Generalized Plant Stress Assessment Model)**, un modelo heurístico propio desarrollado para este proyecto.

Desarrollado como proyecto académico en la Universidad de Granada, TErraBuddy combina sistemas embebidos, conocimiento botánico y una interfaz cercana para facilitar el cuidado cotidiano de las plantas.

<p align="center">
  <img src="docs/assets/UI_pics/frontend_readme_main.png" alt="TErraBuddy dashboard principal" width="49%" />
  <img src="docs/assets/UI_pics/frontend_readme_main.png" alt="Prototipo académico de TErraBuddy en la planta" width="49%" />
</p>


## Características principales

- **Monitorización en tiempo real:** temperatura, humedad relativa del aire, humedad relativa del suelo y luminosidad, adquiridas concurrentemente mediante tareas FreeRTOS.
- **Catálogo botánico:** diez perfiles de especies predefinidos y un perfil personalizado configurable, con selección de especie en tiempo de ejecución.
- **GPSAM:** riesgos ambientales individuales y combinados, exposición continua, tendencias históricas e integración diaria de luz.
- **Lógica de decisión:** prioridades dinámicas, nueve estados de la planta, histéresis, detección nocturna automática y alertas ambientales independientes.
- **Interfaz web local:** mediciones en directo, catálogo de especies, personalización del nombre, vista previa de expresiones, recomendaciones de cuidado y ajustes del dispositivo.
- **Configuración WiFi:** configuración inicial de la red mediante un punto de acceso temporal, sin necesidad de credenciales en el código fuente.
- **Almacenamiento persistente:** puntos de restauración de la monitorización asociados al perfil en NVS, con comprobaciones de integridad. La selección de especie y la personalización son temporales durante la sesión.
- **Registro experimental:** registros CSV bajo demanda, eventos, contextos y extracción de datos por puerto serie para investigación y validación.

## Arquitectura software

El firmware está implementado en C++ mediante Arduino-ESP32 y FreeRTOS. Las tareas independientes de adquisición alimentan el backend modular de GPSAM, que publica instantáneas coherentes de monitorización para el servidor HTTP embebido y la pantalla local. Los perfiles botánicos y los recursos web se almacenan en LittleFS, mientras que NVS conserva los puntos de restauración compatibles y los ajustes del dispositivo. El frontend está desarrollado con HTML, CSS y JavaScript y se sirve directamente desde el ESP32 a través de la red local, sin necesidad de un servidor de aplicaciones externo. El registro experimental funciona de manera independiente de la monitorización habitual.

[Arquitectura detallada, interfaces de los módulos y flujo de datos](docs/ARCHITECTURE.md)

## GPSAM

El **Generalized Plant Stress Assessment Model** es un modelo heurístico de ingeniería propio del proyecto. Estima los riesgos ambientales mediante umbrales botánicos, persistencia temporal, tendencias e interacciones, y establece prioridades para determinar los estados de la planta y las alertas. No es un modelo fisiológico de estrés validado científicamente.

Para desviaciones evaluables fuera del intervalo óptimo:

$$R=\min\left(100,80\frac{|x-O|}{|C-O|}\right)$$

Donde $x$ es el valor medido, O el límite óptimo correspondiente y C el límite crítico. El riesgo es cero dentro del intervalo óptimo, alcanza 80 en el límite crítico y está limitado a 100.

Por ejemplo, con límites superiores hipotéticos de 25 °C (óptimo) y 35 °C (crítico), una medición de 30 °C obtiene una puntuación de **40/100**. Estos valores ilustran el modelo y no corresponden a una especie concreta.

La gravedad desconocida se conserva como tal en lugar de asignar una puntuación sin fundamento. La humedad ambiental se monitoriza, pero no se puntúa; la falta de luz se evalúa mediante la exposición diaria.

[Especificación matemática completa](docs/GPSAM.md)

## Hardware

| Componente | Función |
|---|---|
| ESP32 | Controlador |
| SHT3X | Temperatura y humedad relativa del aire |
| BH1750 | Luminosidad |
| YL-69 | Humedad relativa calibrada del suelo |
| OLED SH1107 | Pantalla local de 128×128 |

La calibración del suelo sigue siendo provisional. Su porcentaje es un índice relativo, no una medida del contenido volumétrico de agua, y la validez de la lectura ADC no permite determinar si la sonda está conectada (recomendable calibrar el suelo).

## Instalación rápida

1. Instalar Arduino IDE con el paquete de placas **esp32 by Espressif Systems**, ArduinoJson 7, Adafruit SHT31, BH1750 y U8g2.
2. Montar el hardware y comprobar la asignación de pines GPIO y la calibración del suelo en [`Config.h`](TErraBuddy/src/include/Config.h).
3. Abrir [`TErraBuddy/TErraBuddy.ino`](TErraBuddy/TErraBuddy.ino) y seleccionar la placa y el esquema de particiones adecuados. La configuración probada utiliza ESP32 Dev Module, 4 MB de flash y el esquema de particiones predeterminado de 4 MB.
4. Compilar y cargar el firmware, y después cargar el directorio [`data/`](TErraBuddy/data/) completo como imagen **LittleFS**, incluidos los perfiles botánicos y los recursos web precompilados. Seguir la [guía de despliegue](docs/DEPLOYMENT.md).
5. En el primer arranque, conectarse a la red WiFi `TErraBuddy-Setup` con la contraseña temporal mostrada por el dispositivo. Abrir `http://192.168.4.1` y configurar la red WiFi local.
6. Conectar el navegador a la misma red local y abrir la dirección IP del dispositivo, mostrada en la pantalla OLED o en el monitor serie (115200 baudios). Seleccionar la especie y configurar la zona horaria en la interfaz web.

El repositorio incluye el frontend precompilado, por lo que no es necesario instalar Node.js para una instalación normal. Para modificar y recompilar la interfaz, consultar la [guía de desarrollo frontend](frontend/README.md).

**Importante:** utilizar una red local de confianza. Exportar los registros experimentales antes de sustituir la imagen LittleFS, ya que su carga reemplaza el contenido del sistema de archivos.

## Pruebas y validación

TErraBuddy incluye pruebas automatizadas ejecutables en el ordenador para el firmware, la API de gestión, el registro de datos, la configuración WiFi y la interfaz web, junto con sketches de Arduino para comprobar el hardware y validar incrementalmente GPSAM. Las pruebas de navegador cubren la navegación, la gestión de especies, la integración con la API de producción y la accesibilidad.

Se realizó un experimento autónomo de aproximadamente **50 horas** con un helecho de Boston (*Nephrolepis exaltata*), durante el cual se obtuvieron **2.958 registros de monitorización**. Los datos permitieron analizar la cadencia de muestreo, el comportamiento de los sensores, los cálculos de riesgo, la persistencia temporal, la integración diaria de luz y las transiciones de estado. El experimento aporta evidencia funcional y matemática del funcionamiento del sistema en las condiciones observadas, pero no constituye una validación biológica de GPSAM.

| Recurso | Contenido |
|---|---|
| [Suite de pruebas](test/README.md) | Organización, requisitos e instrucciones de ejecución |
| [Validación y resultados experimentales](docs/VALIDATION.md) | Validación del hardware y software, experimento de 50 horas, resultados y limitaciones |
| [Registro de datos](docs/DATA_LOGGING.md) | Formatos de registro experimental, comandos y extracción de datos |

## Metodología de desarrollo

TErraBuddy sigue los principios de **Spec-Driven Development (SDD)** mediante un flujo de trabajo multiagente asistido por IA.

Defino la arquitectura del sistema, los requisitos técnicos y las especificaciones de los módulos, participo activamente en la implementación del backend y reviso y valido el software resultante sobre hardware físico.

Cinco agentes especializados colaboran en programación, documentación, conocimiento botánico, investigación y desarrollo frontend.

La infraestructura de pruebas se ha desarrollado con asistencia de IA; la suite original de pruebas de Arduino, incluidos sus sketches, script auxiliar y README, fue generada **al 100 % por IA**.

[Flujo de desarrollo y contribuciones de la IA](docs/DEVELOPMENT.md)

## Documentación

| Guía | Contenido |
|---|---|
| [Arquitectura](docs/ARCHITECTURE.md) | Módulos, interfaces, concurrencia, almacenamiento y flujo de datos |
| [GPSAM](docs/GPSAM.md) | Ecuaciones, interacciones, prioridades, estados y alertas |
| [Perfiles botánicos](docs/BOTANICAL_PROFILES.md) | Esquema JSON, niveles de confianza y catálogo de especies |
| [Despliegue](docs/DEPLOYMENT.md) | Configuración del hardware, carga del firmware, LittleFS y WiFi |
| [Registro de datos](docs/DATA_LOGGING.md) | Registros experimentales, comandos y exportación |
| [Validación](docs/VALIDATION.md) | Metodología de pruebas, reproducibilidad y resultados experimentales |
| [Desarrollo](docs/DEVELOPMENT.md) | SDD, roles de IA y flujo de trabajo incremental |
| [Frontend](frontend/README.md) | Interfaz web, herramientas de desarrollo y proceso de compilación |
| [Frontend](frontend/README.md) | Interfaz web, herramientas de desarrollo y proceso de compilación |

## Licencia

TErraBuddy se distribuye bajo la [GNU General Public License v3.0](LICENSE).
