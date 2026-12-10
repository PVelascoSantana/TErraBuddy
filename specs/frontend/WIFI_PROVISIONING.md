# WiFi provisioning — temporary access point

## Scope and status

Increment following the successful first physical read-only web deployment. This
specification supersedes the compile-time credential setup and "no provisioning"
limitations in the earlier frontend documents. Existing monitoring, API contract,
profiles, GPSAM, checkpoint schema, LittleFS assets and log formats are unchanged.
The physical OLED remains diagnostic-only apart from the temporary network screen.
The firmware identifier is now `frontend-wifi-v1`.

Implementation and deterministic host tests are complete. Arduino-ESP32 target
compilation and physical acceptance are pending. Do not treat host mocks as a
measurement of radio, flash, timing, stack or heap behaviour.

## Requirements

| ID | Behaviour |
|---|---|
| WIFI-01 | First boot without a valid saved record starts a protected temporary AP (`TErraBuddy-Setup`, `192.168.4.1`). A fresh random 12-hex-character AP password is shown on the OLED and local serial console. |
| WIFI-02 | The AP serves a simple Spanish HTML form with SSID and password. Manual navigation to `http://192.168.4.1/` is required; no captive DNS or OS popup is implemented. |
| WIFI-03 | A candidate is tested using AP+STA, with a 25 s connection/DHCP deadline. Failure returns to the form without intentionally replacing the saved record. |
| WIFI-04 | Save only after association to the requested SSID and a nonzero STA IP. Verify the record by reading it back. Show the assigned IP, keep the portal for 15 s, then disable AP and serve the existing web on STA. |
| WIFI-05 | On reboot with saved credentials, try STA directly. On a lost connection try reconnecting for up to 25 s, then open setup again. After falling back, the user may re-enter credentials or reboot to retry the saved record. |
| WIFI-06 | `WIFI_RESET` on the existing newline-terminated serial console removes only the provisioning key and returns to setup. No NVS-wide clear, checkpoint erase or filesystem write. |
| WIFI-07 | Use the existing diagnostic OLED object and I2C mutex. Show connection status during setup and the router-assigned IP for 15 s after entering normal STA operation, then resume diagnostics. |
| WIFI-08 | SNTP starts on normal STA connection. The future Telegram worker uses that same station connection; Telegram itself is not added. |
| WIFI-09 | Normal monitoring API remains read-only. No WiFi credential endpoint on the router LAN. No permanent AP, public exposure, NAT, routing, Bluetooth, mobile app or WiFi scan. |

## Implementation

`WifiProvisioner` (not `NetworkManager`, which is already an Arduino core class)
owns the network state machine. `WifiForm` implements a bounded URL-encoded
parser. The portal uses native `esp_http_server` with its own 8 KiB task stack
and a one-element FreeRTOS request queue. Only the backend owner loop changes
radio mode or writes NVS. A 512-byte body limit, exact fields, a per-portal nonce,
Host/origin checks, local destination-address validation,
and bounded socket timeouts protect the temporary form. IPv4-mapped IPv6 sockets
are supported. Hardware hotfix: the target reports ENODEV (19) when HTTPD
tries SO_BINDTODEVICE on the AP. The listener now uses the default interface
configuration; requests to the STA address are rejected even with a spoofed
Host header. This is application-layer destination filtering, not interface-level
isolation. Use the trusted local network assumed by the prototype. The regular WebApi server is stopped before starting the portal,
and the portal is stopped before starting normal WebApi; they are not intended
to run concurrently. The HTML is embedded in flash, not in LittleFS.

The version-1 provisioning record (98 bytes) is stored under NVS namespace
`tb_wifi`, key `credentials`. It is independent of `terrabuddy` GPSAM storage.
The WiFi driver is configured for volatile settings before starting the radio.
The old `LocalSecrets.h` and `WebConfig.h` are no longer used by the sketch;
leave them untracked/unused or remove the private header after successful testing.
Never add a real credential file to Git.

The owner loop polls connection progress rather than blocking for association
or DHCP. HTTP start/stop and radio/NVS operations are synchronous at transitions;
particularly `httpd_stop()` can wait for an in-flight handler. Sensor tasks
continue independently, but timing/latency of the evaluation loop at transitions
must still be measured on hardware. The existing serial log dump remains blocking.

The old heap metric used a different capabilities filter than the free/minimum
heap values. Both publication paths now call `ESP.getMaxAllocHeap()` to use the
Arduino internal-heap accessor. Recheck actual values on device; a host test
cannot establish that the previously observed 4 MB value is fixed.

## Installation and physical acceptance

Apply only the supplied files to the existing `feature/frontend` checkout; do not
replace the whole `src/` directory. Keep the existing ESP32 Dev Module / Espressif
4.0.0 / 4 MB / default partition / PSRAM disabled configuration and disable full
flash erase. Verify and upload the sketch normally. No LittleFS upload or new
external library is required for this increment. Preserve independent log backups.

1. Open Serial Monitor at 115200 baud. On first startup, read `WIFI_SETUP` or the OLED.
2. Join `TErraBuddy-Setup` with the displayed temporary password. Stay connected
   even if the operating system reports no internet. Open `http://192.168.4.1/`.
3. Submit the SSID and password of a 2.4 GHz WPA2-Personal network. The form
   accepts 1–32 SSID bytes and 8–63 printable ASCII password bytes, including
   URL-encoded special characters. No enterprise, open or raw 64-hex PSK networks
   are supported by this increment. WPA3-only operation has not been tested.
4. First verify a wrong password: the portal remains available and offers retry.
5. Enter correct credentials; read `WIFI_SAVED` / `WIFI_CONNECTED` or the OLED.
   The AP is scheduled to close about 15 seconds after saving. Rejoin the router
   network and open the assigned IPv4 URL after `WEB_READY` appears.
6. Check all three monitoring GET routes, live values, logs and UTC. Verify the
   new firmware identifier and report application size, internal heap and HTTP
   stack minimum from `/api/v1/device`.
7. Power-cycle: saved WiFi should connect without the setup AP. Verify checkpoints
   and prior logs survive. Disconnect/reconnect the router briefly, then test a
   longer outage and fallback; re-enter correct credentials if needed.
8. Send `WIFI_RESET` (newline) through Serial Monitor to reset only WiFi, then
   provision again. Verify old logs and GPSAM storage remain intact.

The AP may briefly change radio channel during AP+STA testing. If a browser loses
its connection, reconnect to the setup AP while available, or use the OLED/serial
IP after success. An upstream subnet overlapping `192.168.4.0/24` can interfere
with the temporary portal; use the OLED/serial after AP shutdown. A successful
WiFi/DHCP connection does not prove internet connectivity; Telegram/SNTP require
working internet access. This is a local academic prototype: HTTP has no TLS and
NVS encryption is not enabled by this change. The temporary AP is protected, but
credentials may be accessible with physical flash access; `WIFI_RESET` is a
logical key deletion, not a forensic secure erase. Do not publish console captures
containing the temporary AP key or use the prototype on an untrusted public LAN.

## Executed tests

From the repository root:

```sh
python3 -B -m unittest discover -s frontend/tests -p 'test_wifi_provisioning.py' -v
```

Optional form parser sanitizers:

```sh
WIFI_SANITIZERS=1 python3 -B -m unittest discover -s frontend/tests -p 'test_wifi_provisioning.py' -v
```

Host verification: 33 deterministic network checks using fake WiFi, NVS,
FreeRTOS queue and HTTP APIs; 28 parser checks and 20,000 deterministic random
bodies with AddressSanitizer/UndefinedBehaviorSanitizer, no reported findings.
Tests cover valid submission, malformed forms, IP/Host/origin checks, wrong
credentials, persistence failure, saved credentials, retry, fallback, AP shutdown,
and selective reset. The stubs do not implement real concurrency or validate
exact ESP-IDF signatures. Tests are separate from the archived firmware tests.

Remaining: compile with the actual Espressif toolchain, measure firmware size
against the 1,310,720-byte app slot, verify AP listener startup, destination filtering and browser
behaviour, check radio transitions/stack/heap/UTC/logging on physical hardware.
No automatic firmware upload or filesystem modification has been performed.

## SDK references

- Arduino-ESP32 WiFi API: https://docs.espressif.com/projects/arduino-esp32/en/latest/libraries/wifi.html
- ESP-IDF 6.1 HTTP server (interface binding, lifecycle): https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/protocols/esp_http_server.html
- ESP-IDF ESP-NETIF: https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/network/esp_netif_programming.html

## Hardware hotfix

First physical test: AP creation succeeded, but HTTPD interface binding failed
with ENODEV (19). The hotfix removes that socket-binding requirement, preserves
all request guards, and adds a host stub that rejects non-null `if_name` and a
POST rejection test for the STA destination. The host checks do not establish
physical HTTPD operation. Recompile and upload firmware only; LittleFS is unchanged.
