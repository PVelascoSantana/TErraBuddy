# Development methodology

[Project README](../README.md) · [Architecture](ARCHITECTURE.md) · [Documentation index](../README.md#documentation)

TErraBuddy combines **AI-assisted software development**, a **multi-agent workflow** and principles of **Spec-Driven Development (SDD)**.

AI-assisted software development integrates artificial intelligence into the software engineering process while maintaining active human participation in technical decisions, implementation and validation.

Spec-Driven Development establishes requirements, expected behaviour and module responsibilities before implementation, providing a common reference for the developers and AI agents. Specifications guide implementation and review rather than relying exclusively on prompts that request code without defining its intended behaviour.

## Roles and responsibilities

| Role | Responsibility |
|---|---|
| Human developer | System architecture, technical decisions, module specifications, collaborative backend programming, integration and physical hardware validation. |
| Human collaborator | Development of the physical OLED animations and visual expressions. TErraBuddy 3D printed case|
| Programming agent | Backend design and implementation in collaboration with the developer, test generation, debugging and integration support. |
| Documentation agent | Source code documentation, technical guides and bilingual README maintenance. |
| Plant expert agent | Research into species-specific requirements, botanical profiles and environmental monitoring criteria; contributes to the GPSAM specification. |
| Research agent | Information gathering, source review and experimental analysis support. |
| Frontend agent | Design and implementation of the local web interface, integration with the embedded API and frontend validation. |

These roles represent specialised responsibilities within the development workflow. The human developer coordinates their contributions and retains responsibility for technical decisions and acceptance of the resulting software.

## Development tools and AI models

[OpenCode](https://opencode.ai/) was used as an AI-assisted coding environment for repository-level implementation, debugging, refactoring and test execution. ChatGPT supported specification writing, architecture discussions, botanical research, documentation and implementation review.

Models used:

| Model / configuration | Typical use |
|---|---|
| Astra | Complex technical problems, architectural reasoning and implementation tasks requiring deeper analysis. |
| Sol — Medium reasoning effort | Routine implementation, integration, debugging and changes spanning multiple files. |
| Sol — Low reasoning effort | Focused edits, formatting and well-defined changes requiring less extensive reasoning. |


## Development workflow

```mermaid
flowchart TD
    A[Functional requirements and research] --> B[Human-led architecture and specifications]
    B --> C[Collaborative implementation]
    C --> D[AI-generated tests]
    D --> E[Implementation and test review]
    E --> F{Meets specifications?}
    F -->|No| C
    F -->|Yes| G[Integration and hardware validation]
    G --> H{Accepted?}
    H -->|No| B
    H -->|Yes| I[Documentation and version control]
```

The development process follows an iterative sequence:

1. Define functional requirements, hardware constraints and plant monitoring criteria.
2. Specify module responsibilities, interfaces, expected behaviour and acceptance criteria.
3. Implement the functionality collaboratively with the relevant agent.
4. Generate tests and review both the implementation and its verification against the specifications.
5. Integrate the changes, execute the relevant tests and validate hardware-dependent behaviour on the ESP32.
6. Update the documentation and integrate accepted changes into the repository.

Specifications are refined when implementation or experimental evidence reveals limitations. Passing automated tests is treated as evidence of specific verified behaviour, rather than proof of complete correctness.

## Collaborative specification and incremental delivery

GPSAM was developed through botanical research, software design and human technical decisions. Its backend was implemented collaboratively, with active human participation in defining the model, designing interfaces, writing and reviewing code, and validating the integrated system.

The initial backend was organised into ten increments:

| Stage | Specification / deliverable |
|---|---|
| 1 | Hardware-independent types and validity/confidence representation |
| 2 | Concurrent sensor acquisition and central configuration |
| 3 | Versioned botanical profile loading |
| 4 | Instantaneous risk scoring |
| 5 | History, temporal persistence and daily light |
| 6 | Combined environmental risk |
| 7 | Dynamic priorities |
| 8 | State machine and hysteresis |
| 9 | Independent alert lifecycles |
| 10 | NVS persistence, UTC integration and integrated validation infrastructure |

Subsequent increments extended the integrated backend with experimental logging, automatic nighttime detection, the embedded HTTP server, the local web interface, runtime species selection, custom botanical profiles, WiFi provisioning and device settings.

Development specifications are retained in [`specs/`](../specs/) as references for the incremental workflow. The current [architecture](ARCHITECTURE.md) and [GPSAM specification](GPSAM.md) describe the integrated design; historical specifications may describe earlier implementation decisions.

## AI-generated testing infrastructure

**All tests in TErraBuddy were generated entirely by AI (100%) and subsequently reviewed.** This includes the test source code and supporting test infrastructure in [`test/`](../test/), including the preparation helper and associated test documentation.

| Test category | Scope |
|---|---|
| [`test/gpsam/`](../test/gpsam/) | Incremental GPSAM module and integration sketches. |
| [`test/hardware/`](../test/hardware/) | Sensor, calibration, I2C and display checks on physical hardware. |
| [`test/backend/`](../test/backend/) | Host-based firmware tests, monitoring contracts, context transitions, persistence and experimental logging. |
| [`test/frontend/`](../test/frontend/) | Mock server, browser, accessibility and frontend integration tests. |
| [`test/wifi/`](../test/wifi/) | WiFi provisioning, form validation and simulated network behaviour. |

Test generation and test review are distinct activities. The AI agents generated the tests, while the development workflow included reviewing their assertions, checking their relevance to the specifications, executing them and investigating failures. The developer also validated the integrated firmware on physical hardware.

The 100% attribution refers specifically to test generation. It does not imply that the tests were accepted without review, that every test has been executed on physical hardware, or that the entire production codebase was generated by AI. No quantitative AI attribution is claimed for the remaining project files.

## Experimental validation

The development process also included an autonomous experiment lasting approximately 50 hours on an ESP32 monitoring a Boston fern. Experimental records were analysed to assess acquisition stability, risk calculations, temporal persistence, daily light integration and state transitions under the observed conditions.

Automated tests complement the experiment by exercising deterministic scenarios and edge cases that did not naturally occur during continuous monitoring. Physical hardware checks provide additional evidence of integration behaviour.

These activities address software correctness, mathematical consistency and hardware operation. They do not establish the biological validity of GPSAM or its provisional botanical thresholds and interaction coefficients.

See the [validation report](VALIDATION.md) for experimental results, test procedures and limitations.

## Documentation and traceability

The repository maintains technical guides, development specifications and bilingual project documentation. Source code uses English comments and Doxygen-style documentation for interfaces and implementation details.

The project's use of AI is explicitly disclosed to distinguish collaborative software engineering, AI-generated testing and human technical responsibility.

See the [project README](../README.md), [software architecture](ARCHITECTURE.md) and [documentation index](../README.md#documentation) for the current system and its supporting guides.