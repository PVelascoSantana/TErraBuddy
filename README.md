# TErraBuddy

[English](#english) | [Español](#español)

## English

### Overview

TErraBuddy is an ESP32-based plant monitoring project designed to evaluate environmental conditions, assess plant health risks and prioritise alerts according to the needs of each plant species.

The project monitors soil moisture, temperature and light. Its monitoring architecture follows a GPSAM approach.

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

The monitoring architecture uses GPSAM to assess individual environmental risks on a scale from 0 to 100. Combined environmental conditions are evaluated separately, and risks are prioritised according to severity, urgency and persistence.

The formal definition of GPSAM, scoring equations, thresholds and evaluation rules are not documented yet.

### Software architecture

The following table describes the defined module responsibilities. Implementation details and completion status are not documented yet.

| Module | Responsibility |
| --- | --- |
| `SensorManager` | Sensor acquisition, calibration, filtering and validation. |
| `PlantProfile` | Definition of optimal and critical limits and tolerances for each plant species. |
| `HistoryManager` | Measurement history, trends, exposure durations and accumulated light. |
| `RiskEvaluator` | GPSAM implementation and individual risk assessment for each parameter (0–100). |
| `CombinedRiskEvaluator` | Evaluation of interactions between environmental conditions. |
| `PriorityManager` | Prioritisation of conditions according to severity, urgency and persistence. |
| `StateManager` | Determination and stabilisation of the overall plant state. |
| `AlertManager` | Active alert management, recovery and prevention of repetitive notifications. |
| `TimeManager` | Time, interval and daily cycle management. |
| `StorageManager` | Persistence of profiles, configuration and required historical information. |

### Repository structure

The repository structure is provided at the end of this document. Detailed responsibilities of `Config.h`, `Types.h` and the Arduino sketches are not documented yet.

---

## Español

### Descripción general

TErraBuddy es un proyecto de monitorización de plantas basado en ESP32, diseñado para evaluar las condiciones ambientales, determinar los riesgos para la salud de la planta y priorizar alertas según las necesidades de cada especie.

El proyecto monitoriza la humedad del sustrato, la temperatura y la luz. Su arquitectura de monitorización sigue un enfoque GPSAM.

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

La arquitectura de monitorización utiliza GPSAM para evaluar los riesgos ambientales individuales en una escala de 0 a 100. Las condiciones ambientales combinadas se evalúan por separado y los riesgos se priorizan según su gravedad, urgencia y persistencia.

La definición formal de GPSAM, las ecuaciones de puntuación, los umbrales y las reglas de evaluación están pendientes de documentación.

### Arquitectura del software

La siguiente tabla describe las responsabilidades definidas para cada módulo. Los detalles de implementación y el grado de finalización están pendientes de documentación.

| Módulo | Responsabilidad |
| --- | --- |
| `SensorManager` | Lectura, calibración, filtrado y validación de sensores. |
| `PlantProfile` | Definición de límites óptimos, críticos y tolerancias de cada especie. |
| `HistoryManager` | Registro de mediciones, tendencias, tiempos de exposición y luz acumulada. |
| `RiskEvaluator` | Implementación del GPSAM y cálculo del riesgo individual de cada parámetro (0–100). |
| `CombinedRiskEvaluator` | Evaluación de las interacciones entre condiciones ambientales. |
| `PriorityManager` | Ordenación de las condiciones según gravedad, urgencia y persistencia. |
| `StateManager` | Determinación y estabilización del estado global de la planta. |
| `AlertManager` | Gestión de alertas activas, recuperación y prevención de notificaciones repetitivas. |
| `TimeManager` | Gestión del tiempo, los intervalos y los ciclos diarios. |
| `StorageManager` | Persistencia de perfiles, configuración e información histórica necesaria. |

### Estructura del repositorio

Las responsabilidades detalladas de `Config.h`, `Types.h` y los sketches de Arduino están pendientes de documentación.

```text
.
├── pruebas/
│   └── V1.ino
└── TErraBuddy/
    ├── AlertManager.cpp
    ├── AlertManager.h
    ├── CombinedRiskEvaluator.cpp
    ├── CombinedRiskEvaluator.h
    ├── Config.h
    ├── HistoryManager.cpp
    ├── HistoryManager.h
    ├── PlantProfile.cpp
    ├── PlantProfile.h
    ├── PriorityManager.cpp
    ├── PriorityManager.h
    ├── RiskEvaluator.cpp
    ├── RiskEvaluator.h
    ├── SensorManager.cpp
    ├── SensorManager.h
    ├── StateManager.cpp
    ├── StateManager.h
    ├── StorageManager.cpp
    ├── StorageManager.h
    ├── TErraBuddy.ino
    ├── TimeManager.cpp
    ├── TimeManager.h
    └── Types.h
```
