# Development methodology

[Project README](../README.md) · [Architecture](ARCHITECTURE.md) · [Documentation index](../README.md#documentation)

TErraBuddy combines **AI-assisted software development**, a **multi-agent workflow** and principles of **Spec-Driven Development (SDD)**.

AI-assisted software development integrates artificial intelligence into the software engineering process while maintaining active human participation in technical decisions, implementation and validation.

Spec-Driven Development establishes requirements, expected behaviour and module responsibilities before implementation, providing a common reference for the developers and AI agents. Specifications guide implementation and review rather than relying exclusively on prompts that request code without defining its intended behaviour.

## Roles and responsibilities

| Role | Responsibility |
|---|---|
| Human developer (me) | System architecture, technical decisions, module specifications, collaborative backend programming, integration and physical hardware validation. |
| Human collaborator | Development of the physical OLED animations and visual expressions. TErraBuddy 3D printed case|
| Programming agent | Backend design and implementation in collaboration with me, test generation, debugging and integration support. |
| Documentation agent | Source code documentation, technical guides and bilingual README maintenance. |
| Plant expert agent | Research into species-specific requirements, botanical profiles and environmental monitoring criteria; contributes to the GPSAM specification. |
| Research agent | Information gathering, source review and experimental analysis support. |
| Frontend agent | Design and implementation of the local web interface, integration with the embedded API and frontend validation. |

## Development tools and AI models

[OpenCode](https://opencode.ai/) was used as an AI-assisted coding environment for repository-level implementation, debugging, refactoring and test execution. ChatGPT supported specification writing, architecture discussions, botanical research, documentation and implementation review.

Models used:

| Modeln | Use |
|---|---|
| Astra | Complex technical problems, architectural reasoning and implementation tasks requiring deeper analysis. |
| Sol — Medium | Routine implementation, integration, debugging and changes spanning multiple files. |
| Sol — Low  | Focused edits, formatting and well-defined changes requiring less extensive reasoning. |


## Development workflow

The (ideal) development process follows an iterative sequence:

1. Define functional requirements, hardware constraints and plant monitoring criteria.
2. Specify module responsibilities, interfaces, expected behaviour and acceptance criteria.
3. Implement the functionality collaboratively with the relevant agent.
4. Generate tests and review both the implementation and its verification against the specifications.
5. Integrate the changes, execute the relevant tests and validate hardware-dependent behaviour on the ESP32.
6. Update the documentation and integrate accepted changes into the repository.

Specifications are refined when implementation or experimental evidence reveals limitations. Passing automated tests is treated as evidence of specific verified behaviour, rather than proof of complete correctness.

## AI-generated testing infrastructure

**All tests in TErraBuddy were generated entirely by AI (100%) and subsequently reviewed.** This includes the test source code and supporting test infrastructure in [`test/`](../test/), including the preparation helper and associated test documentation.

| Test category | Scope |
|---|---|
| [`test/gpsam/`](../test/gpsam/) | Incremental GPSAM module and integration sketches. |
| [`test/hardware/`](../test/hardware/) | Sensor, calibration, I2C and display checks on physical hardware. |
| [`test/backend/`](../test/backend/) | Host-based firmware tests, monitoring contracts, context transitions, persistence and experimental logging. |
| [`test/frontend/`](../test/frontend/) | Mock server, browser, accessibility and frontend integration tests. |
| [`test/wifi/`](../test/wifi/) | WiFi provisioning, form validation and simulated network behaviour. |

Test generation and test review are distinct activities. The AI agents generated the tests, while the development workflow included reviewing their assertions, checking their relevance to the specifications, executing them and investigating failures.

## Experimental validation

The development process also included an autonomous experiment lasting approximately 50 hours on an ESP32 monitoring a Boston fern. Experimental records were analysed to assess acquisition stability, risk calculations, temporal persistence, daily light integration and state transitions under the observed conditions.

Automated tests complement the experiment by exercising deterministic scenarios and edge cases that did not naturally occur during continuous monitoring. Physical hardware checks provide additional evidence of integration behaviour.

These activities address software correctness, mathematical consistency and hardware operation. They do not establish the biological validity of GPSAM or its provisional botanical thresholds and interaction coefficients.

See the [validation report](VALIDATION.md) for experimental results, test procedures and limitations.

## Documentation and traceability

The repository maintains technical guides, development specifications and bilingual project documentation. Source code uses English comments and Doxygen-style documentation for interfaces and implementation details.

The project's use of AI is explicitly disclosed to distinguish collaborative software engineering, AI-generated testing and human technical responsibility.

See the [project README](../README.md), [software architecture](ARCHITECTURE.md) and [documentation index](../README.md#documentation) for the current system and its supporting guides.