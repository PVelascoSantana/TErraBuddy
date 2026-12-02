# TerraBuddy

An ESP32-based interactive plant monitor inspired by Tamagotchi. It measures environmental conditions and expresses the plant's needs through OLED animations, a local web dashboard and optional Telegram notifications.

## Project status
Initial architecture and planning. Application code and build commands are not implemented yet.

## Documentation
- [Architecture](docs/ARCHITECTURE.md)
- [REST API](docs/API.md)
- [Frontend design](docs/DESIGN.md)
- [Roadmap](docs/ROADMAP.md)
- [Agent instructions](AGENTS.md)

## Development approach
Develop firmware and browser UI independently against a shared API, using a local mock server for web development. Integrate on ESP32 after validating each module. V3 is the core project milestone; Telegram and autonomous power are V4 extensions.
