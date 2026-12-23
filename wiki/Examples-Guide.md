# Examples Guide

Examples are organized by IDE/framework: `Basic/Basic.ino` is the top-level
quickstart, `arduino/` contains self-contained Arduino IDE sketches,
`platformio/` contains independent PlatformIO projects, and
`espidf/espressif32/` contains native ESP-IDF projects. None contains
production credentials. Check the platform-specific build page for board
settings and limitations.

## Arduino IDE and PlatformIO

Arduino IDE sketches live under `examples/arduino/<target>/<Example>/` and the
`.ino` filename matches its folder. They include their helper headers locally.
PlatformIO projects live under `examples/platformio/<target>/<Example>/`, with
their own `platformio.ini` and `src/main.cpp`; each references the repository
root as a local library dependency. ESP32 PlatformIO environments default to
`esp32s3` and cover the supported ESP32 family chips. Projects with OTA updates
select dual-OTA partitions. Wi-Fi sketches generally require provisioning.

| Example | Demonstrates | Required setup / caveats |
| --- | --- | --- |
| Basic | `Esp32FotaClient` facade and basic `begin()`/`tick()` loop. | Replace placeholder model/key/URL and provision Wi-Fi, API-key auth, signing trust. The built-in CA bundle is selected, but the empty key means verification cannot pass. |
| ManualTrigger | Direct dependency composition and serial `c`/`C` trigger; one check is ticked until terminal state. | Built-in CA bundle; signing trust is read from NVS; Wi-Fi must be connected. No updater decorator/progress callback. |
| CallbacksAndProgress | Example lifecycle/progress functions, `ProgressUpdater`, pre-reboot hook, reboot, and pending-image health confirmation. | Provision signing trust and Wi-Fi. The “callbacks” are ordinary app functions, not core callback API. |
| FailClosedSecurity | Local negative demonstrations for algorithm pin, downgrade, hardware model, and expiry. | No network or flash write. Some checks mirror core behavior and are deliberately example-level demonstrations. |
| PinnedCA_And_NVS | Loads CA, identity, and signing trust from NVS; configures pinned CA before starting. | Provision `fota_tls/root_ca`, `fota_sec` identity and signing values, credentials, Wi-Fi. |
| FullFeatured | NVS Wi-Fi/CA/trust loading, SNTP gate, retry/backoff, progress, lifecycle logging, graceful shutdown, and rollback confirmation. | Provision `fota_net/ssid,password`, `fota_tls/root_ca`, `fota_sec` identity/auth/signing values. Retries and hooks are application policy. |
| Ethernet | ESP32 Arduino W5500 Ethernet transport integration. | Configure the board-specific W5500 wiring and provision valid server/signing trust. |

The PlatformIO source versions are in
`examples/platformio/espressif32/<Example>/src/main.cpp`; IDE sketches are
under `examples/arduino/espressif32/<Example>/<Example>.ino`. Shared
`examples/platformio/espressif32/ExampleSupport.h`
defines server/model/version examples, NVS string/trust/CA readers, a state
name helper, `ProgressUpdater`, and an OTA pending-verification check. It does
not provision data or guarantee it exists. Sketches that use the helper carry
a local copy.

## ESP32 ESP-IDF

Projects use ESP-IDF v6.1.1, per-example CMake wiring, and
`sdkconfig.defaults`; five existing non-Basic examples request a large two-OTA
partition table. The defaults are target-neutral; select a chip with
`idf.py set-target <chip>`. See [the ESP-IDF platform guide](Platform-ESP32-ESPIDF.md).

| Example | Demonstrates | Required setup / caveats |
| --- | --- | --- |
| Basic: `espidf/espressif32/Basic/main/main.cpp` | NVS initialization, adapter composition, bundle selection, and client initialization. | It does not configure Wi-Fi or tick the client. URL, model, identity, and trust are placeholders; provision and add connectivity/update loop for a real deployment. |
| ManualTrigger: `espidf/espressif32/ManualTrigger/main/main.cpp` | NVS provisioning, Wi-Fi/SNTP setup, UART command task and queued manual trigger, client tick loop, reboot, and health confirmation. | Provision identity/signing/Wi-Fi and API credential in NVS; CA or enabled bundle. |
| CallbacksAndProgress: `espidf/espressif32/CallbacksAndProgress/main/main.cpp` | `ProgressUpdater`, state/progress reporting, pre-reboot shutdown, reboot and health validation. | NVS, Wi-Fi, synchronized wall clock and trust required. |
| FailClosedSecurity: `espidf/espressif32/FailClosedSecurity/main/main.cpp` | Offline app-side checks for algorithm pin, downgrade, model and expiry. | No network/NVS/flash; these examples supplement, rather than replace, core validation. |
| PinnedCA_And_NVS: `espidf/espressif32/PinnedCA_And_NVS/main/main.cpp` | Reads root CA, device identity, Wi-Fi, and signing trust from NVS; starts SNTP and runs update. | Provision `fota_sec`, `fota_net`, and `fota_tls` namespaces. |
| FullFeatured: `espidf/espressif32/FullFeatured/main/main.cpp` | Reconnect/backoff, SNTP gating, progress decorator, pending-image confirmation, graceful shutdown, periodic checks and error-dependent retry. | Requires valid NVS provisioning, target partition/rollback configuration, network, and trust. |
| Ethernet: `espidf/espressif32/Ethernet/main/main.cpp` | W5500 Ethernet connectivity with the stock ESP-IDF transport. | Configure the board-specific SPI wiring and provision valid server/signing trust. |
| CustomTransportCellular: `espidf/espressif32/CustomTransportCellular/main/main.cpp` | Example `ITransport` boundary for a UART cellular modem. | A complete implementation must verify TLS and exact response-length handling. |

Shared `examples/espidf/espressif32/ExampleSupport.h`
defines the `Provisioning` fixed-size record, NVS readers, TLS selection,
NVS/Wi-Fi/SNTP lifecycle helpers, state naming, `ProgressUpdater`, and pending
OTA verification check.

## ESP8266 Arduino / PlatformIO

All three projects use `nodemcuv2`, `eagle.flash.4m2m.ld`, and the ESP8266
Arduino framework.

| Example | Demonstrates | Required setup / caveats |
| --- | --- | --- |
| Basic | `Esp8266FotaClient` facade with periodic loop ticks and time-service startup. | All trust/auth strings are empty placeholders; provide RAM-backed C strings, Wi-Fi credentials, valid HTTPS CA and signing key. It calls SNTP but does not wait for synchronization before `begin()`. |
| ManualTrigger | Serial `c` trigger, connectivity/time gates, heap reporting, update lifecycle logging, and eboot reboot. | Provision valid CA/key/credential and synchronize time. Explicitly documents single-slot/no-confirmation limitation. |
| FailClosedSecurity | Offline checks for unsupported RSA, downgrade, expiry, model mismatch, and HTTP response framing behavior. | No network or flash update. Its self-checks exercise helpers and transport policy, not a full live update. |

## Network-agnostic connectivity examples

[ESP-IDF W5500 Ethernet](../examples/espidf/espressif32/Ethernet/README.md)
uses SPI Ethernet and the stock ESP-IDF transport after IP and SNTP are ready.
[ESP32 Arduino W5500 Ethernet](../examples/platformio/espressif32/Ethernet/README.md)
uses Arduino-ESP32 `ETH.h` with the stock FOTA facade.
[Custom cellular transport](../examples/espidf/espressif32/CustomTransportCellular/README.md)
shows the `ITransport` boundary for UART AT-command modems and rejects requests
until verified TLS and exact response-length handling are configured.
Alternatively, establish PPPoS with `esp_modem` and use the stock ESP-IDF
transport over lwIP.

## Build, connect, and safety notes

Build examples from their own directories using the commands in the respective
platform guide. Provision real credentials and trust through a secure
untracked/device process, not by committing secrets. The Basic sketches use
placeholder URLs or empty trust/auth fields and are not production-ready.
Review [Provisioning and HIL](Provisioning-And-HIL-Testing.md) before flashing
a test device. ESP8266 has no rollback-confirmation workflow.
