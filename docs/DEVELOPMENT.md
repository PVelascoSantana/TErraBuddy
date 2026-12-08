# Development methodology

[Project README](../README.md) · [Documentation index](../README.md#documentation)

TErraBuddy combines **AI-assisted software development**, a **multi-agent workflow** and principles of **Spec-Driven Development (SDD)**.

AI-assisted software development integrates artificial intelligence into the software engineering process while maintaining active human participation in technical decisions and implementation.

Spec-Driven Development establishes requirements, expected behaviour and module responsibilities before implementation, providing a common reference for both the developer and AI agents.

### Agent roles

| Role | Responsibility |
| --- | --- |
| Human developer | Architecture, technical decisions and collaborative programming. |
| Programming agent | Backend design and implementation in collaboration with the human developer. Test creation, review and integration verification. |
| Documentation agent | Source code documentation and README maintenance. |
| Plant expert agent | Plant requirements and biological monitoring criteria; contributes to GPSAM specification collaboratively. |
| Research agent | Information gathering and research support. |
| Frontend agent | User interface and Telegram bot development. |

### Development workflow

The development approach is organised around the following stages:

1. Define functional requirements and plant monitoring criteria.
2. Specify the responsibilities and expected behaviour of each software module.
3. Implement the software collaboratively with the programming agent.
4. Review and test the implementation against its specifications.
5. Document the modules and update the project documentation as development progresses.

### AI-generated testing infrastructure

The entire [`TErraBuddy/test/`](../TErraBuddy/test/) directory, including all test sketches, the [`prepare_test.py`](../TErraBuddy/test/prepare_test.py) helper and its dedicated README, was generated entirely by AI by the programming agent.

## Collaborative specification and incremental delivery

GPSAM is specified through botanical research, software design and human technical decisions. The developer retains responsibility for architecture and technical choices; the programming agent assists implementation (described by the developer as roughly shared effort, not a measured code attribution). The documentation agent maintains code comments and repository guides. The frontend agent is assigned UI and Telegram work; these remain planned. Test generation is explicitly 100% AI, unlike the collaborative backend. No quantitative AI attribution is claimed for other files.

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

Each increment specifies interfaces, rules and expected behaviour; implementation is reviewed against those specifications and tested before integration. Keep test outcomes and assumptions separate from implementation status. Update the relevant technical guide when interfaces or constants change, and keep the bilingual landing pages aligned. See [validation](VALIDATION.md) for test provenance and [GPSAM](GPSAM.md) for mathematical specifications.

## Roadmap

Backend stages 1–10 implemented; autonomous validation ongoing. Analyse logs, refine calibration and provisional parameters, verify archived tests against current firmware, implement automatic nighttime detection, final frontend, ESP32 web server and Telegram delivery. Scientific validation remains separate from the preliminary trial.
