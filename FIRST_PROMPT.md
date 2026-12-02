# First OpenCode prompt

Read AGENTS.md, README.md and all files in docs/ before doing anything. This repository is nearly empty and contains the initial architecture for TerraBuddy.

Work in Plan mode first. Inspect the repository and identify conflicts or missing decisions in the documentation, particularly the ESP32 board configuration, sensor validity, state priorities, API contracts and parallel development boundaries. Treat the documented stack as the proposed baseline, not a reason to add unnecessary dependencies.

Prepare a concrete implementation plan for foundation tasks F01–F04 only. Specify files to create, responsibilities, dependencies, tests, acceptance criteria and which tasks can run in separate worktrees. The mock server should serve the frontend and provide deterministic scenarios for happy, thirsty, hot, cold, sleeping, unknown, multiple alerts and sensor failures. Keep all simulated values clearly separate from production data. Define how the canonical frontend assets will eventually be copied into LittleFS.

The goal is to enable independent firmware and frontend sessions immediately after the foundation is agreed and implemented. Do not implement the complete application, choose unverified botanical thresholds, install dependencies, flash hardware, commit or push changes. Do not modify files yet. Present your plan and flag decisions requiring my approval. After approval we will implement one task at a time.
