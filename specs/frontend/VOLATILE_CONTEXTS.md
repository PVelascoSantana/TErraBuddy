# Volatile catalogue, custom profiles and personalisation

This approved scope supersedes earlier persistence/profile-switch assumptions. Physical OLED rendering and WiFi provisioning are outside this increment; preserve their current implementation and screens.

## Runtime contract

- Boot always loads `boston_fern`; ignore the legacy saved-selection key.
- Built-in selection, the one active custom definition, plant name and pack are RAM-only. Reboot restores the default name/profile and Kawaii.
- Built-in thresholds come from the ten unchanged `/plants/*.json` files. Custom definitions use the existing schema, are provisional/user-defined and are never written to `/plants` or NVS.
- `GET /profiles` returns ten summaries and active context identity. `GET /profiles/{slug}` returns schema-v1 detail; `/profiles/custom` exists only while a custom profile is active.
- `PUT /active-profile`, `POST /custom-profiles` and `PATCH /preferences` require exact same-origin checks, bounded JSON and expected boot/generation/revision. They do not require a bearer token in the explicitly trusted private-network prototype. Accepted commands return `202`; completion is obtained from `GET /operations/{request_id}` only after the backend owner has applied and published the change.
- One command slot and one retained operation result. Busy submissions are rejected, not accumulated. A repeated request ID is not a second operation. After an ambiguous response, reconcile operation/snapshot state rather than automatically replaying a mutation.
- Selecting an unchanged definition is a no-op unless `new_context: true` was explicitly requested. Personalisation never resets GPSAM.

## Custom input

Two workflows: `base_slug` names a built-in profile, or is null for manual creation. `overrides` supplies names and threshold/tolerance values, not confidence claims. Derived profiles retain omitted/unchanged parameters and their original confidence. Modified known values receive `B`; unknown values receive `ND` and null. Manual creation must explicitly supply all threshold/tolerance values or null; no botanical defaults are fabricated. Scientific name may be empty.

ESP32 validation reuses the built-in profile decoder, with strict critical/optimal separation for custom profiles, finite/range/order checks and positive integer duration/overflow checks. Complete validation precedes command admission; the owner rechecks optimistic concurrency before application.

## Hot reset and checkpoint policy

At an evaluation boundary, validate the revision again, invalidate only `terrabuddy/checkpoint` and verify deletion. Reject switching when invalidation cannot be confirmed. From that point, suspend checkpoint writes for the rest of the boot, even if a subsequent log-metadata write fails. No WiFi key or unrelated namespace is erased.

Persist bounded **log metadata**, then replace the profile; clear history, daily accumulation/completed evidence, state/pending transitions, alerts and RAM hourly/checkpoint context. Increment generation, clear cached risk/priority outputs and publish a fresh UNKNOWN context. Only readings acquired strictly after activation may enter the new evaluation/history/light integration. Missing-history and critical-condition decisions remain those of the existing GPSAM rules. No artificial RESOLVED events, restart or sensor-task recreation.

On reboot after any switch, the old checkpoint is absent, so Boston fern starts with fresh evidence. New checkpoints may again be written for the boot-default context. This prevents A → B → A resurrection without introducing a persistent profile library or checkpoint migration.

## Record integrity

- Keep `monitoring.csv` untouched. New rows use `monitoring_v2.csv`, with schema version, generation, slug and profile hash before the original columns (including boot ID).
- Before any rows for a context, append its complete canonical thresholds/tolerances, confidence and identity to `/logs/contexts.jsonl`. This is an experimental audit record, not a selectable persistent profile library. Custom thresholds remain interpretable after RAM loss.
- CSV v1 + v2 share the existing 1,024 KiB allowance; events + context metadata share the existing 96 KiB allowance. Retain the 64 KiB filesystem reserve. Never rotate or delete old records automatically.
- Failed/partial metadata writes block new context activation and recording for an unidentified context. A trailing incomplete metadata line is detected on startup and requires explicit maintenance; no silent truncation.
- A storage/logging failure can reject a switch while the previous in-RAM monitoring context continues. Report the failure; do not claim the requested profile was applied.

## Local access

The developer explicitly permits unauthenticated configuration **only on the trusted, isolated local network**. There is no `OWNER_CODE` command or `POST /session` route. All writes still require the exact station-IP Origin and Host, accepted methods/paths and bounded bodies; commands are revision-checked and applied at evaluation boundaries. No wildcard CORS, exposed filesystem roots or public network exposure. This prototype does not provide encrypted transport or defend against other trusted-network participants.

## Acceptance boundary

Verify all ten profiles, both custom workflows, invalid input, no-op/forced reset, A → B → A, custom replacement, checkpoint deletion failure/reboot, logging bounds/metadata round-trip, authorisation/conflicts and personalisation/preview isolation. Measure the baseline and final firmware against 1,310,720 bytes and web files against 128 KiB. No automatic upload or new deployment staging directories.
