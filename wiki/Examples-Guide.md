# Examples Guide

There are 18 example directories: eight ESP32 ESP-IDF projects, seven ESP32
Arduino/PlatformIO projects, and three ESP8266 Arduino/PlatformIO sketches.
Each is illustrative; none contains production credentials. Check the
platform-specific build page for board settings and limitations.

## ESP32 Arduino / PlatformIO

All seven ESP32 Arduino projects default to `esp32s3` and provide environments
for the supported ESP32 family chips. Most select a local dual-OTA partition
table. The checked-in Wi-Fi sketches generally call `WiFi.begin()` without
provisioning credentials.

| Example | Demonstrates | Required setup / caveats |
| --- | --- | --- |
| `examples/espressif32/arduino/Basic/main.cpp` | `Esp32FotaClient` facade and basic `begin()`/`tick()` loop. | Replace placeholder model/key/URL and provision Wi-Fi, API-key auth, signing trust. This facade selects the built-in CA bundle but the empty key means verification cannot pass. |
| `examples/espressif32/arduino/ManualTrigger/main.cpp` | Direct dependency composition and serial `c`/`C` trigger; one check is ticked until terminal state. | Built-in CA bundle; signing trust is read from NVS; Wi-Fi must be connected. No updater decorator/progress callback. |
| `examples/espressif32/arduino/CallbacksAndProgress/main.cpp` | Example lifecycle/progress functions, `ProgressUpdater`, pre-reboot hook, reboot, and pending-image health confirmation. | Provision signing trust and Wi-Fi. The “callbacks” are ordinary app functions, not core callback API. |
| `examples/espressif32/arduino/FailClosedSecurity/main.cpp` | Local negative demonstrations for algorithm pin, downgrade, hardware model, and expiry. | No network or flash write. Some checks mirror core behavior and are deliberately example-level demonstrations. |
| `examples/espressif32/arduino/PinnedCA_And_NVS/main.cpp` | Loads CA, identity, and signing trust from NVS; configures pinned CA before starting. | Provision `fota_tls/root_ca`, `fota_sec` identity and signing values, credentials, Wi-Fi. |
| `examples/espressif32/arduino/FullFeatured/main.cpp` | NVS Wi-Fi/CA/trust loading, SNTP gate, retry/backoff, progress, lifecycle logging, graceful shutdown, and rollback confirmation. | Provision `fota_net/ssid,password`, `fota_tls/root_ca`, `fota_sec` identity/auth/signing values. Retries and hooks are application policy. |

Shared `examples/espressif32/arduino/ExampleSupport.h`
defines server/model/version examples, NVS string/trust/CA readers, a state
name helper, `ProgressUpdater`, and an OTA pending-verification check. It does
not provision data or guarantee it exists.

## ESP32 ESP-IDF

Projects use ESP-IDF v6.1.1, per-example CMake wiring, and
`sdkconfig.defaults`; five existing non-Basic examples request a large two-OTA
partition table. The defaults are target-neutral; select a chip with
`idf.py set-target <chip>`. See [the ESP-IDF platform guide](Platform-ESP32-ESPIDF.md).

| Example | Demonstrates | Required setup / caveats |
| --- | --- | --- |
| `examples/espressif32/espidf/Basic/main/main.cpp` | NVS initialization, adapter composition, bundle selection, and client initialization. | It does not configure Wi-Fi or tick the client. URL, model, identity, and trust are placeholders; provision and add connectivity/update loop for a real deployment. |
| `examples/espressif32/espidf/ManualTrigger/main/main.cpp` | NVS provisioning, Wi-Fi/SNTP setup, UART command task and queued manual trigger, client tick loop, reboot, and health confirmation. | Provision identity/signing/Wi-Fi and API credential in NVS; CA or enabled bundle. |
| `examples/espressif32/espidf/CallbacksAndProgress/main/main.cpp` | `ProgressUpdater`, state/progress reporting, pre-reboot shutdown, reboot and health validation. | NVS, Wi-Fi, synchronized wall clock and trust required. |
| `examples/espressif32/espidf/FailClosedSecurity/main/main.cpp` | Offline app-side checks for algorithm pin, downgrade, model and expiry. | No network/NVS/flash; these examples supplement, rather than replace, core validation. |
| `examples/espressif32/espidf/PinnedCA_And_NVS/main/main.cpp` | Reads root CA, device identity, Wi-Fi, and signing trust from NVS; starts SNTP and runs update. | Provision `fota_sec`, `fota_net`, and `fota_tls` namespaces. |
| `examples/espressif32/espidf/FullFeatured/main/main.cpp` | Reconnect/backoff, SNTP gating, progress decorator, pending-image confirmation, graceful shutdown, periodic checks and error-dependent retry. | Requires valid NVS provisioning, target partition/rollback configuration, network, and trust. |

Shared `examples/espressif32/espidf/ExampleSupport.h`
defines the `Provisioning` fixed-size record, NVS readers, TLS selection,
NVS/Wi-Fi/SNTP lifecycle helpers, state naming, `ProgressUpdater`, and pending
OTA verification check.

## ESP8266 Arduino / PlatformIO

All three projects use `nodemcuv2`, `eagle.flash.4m2m.ld`, and the ESP8266
Arduino framework.

| Example | Demonstrates | Required setup / caveats |
| --- | --- | --- |
| `examples/espressif8266/arduino/Basic/main.cpp` | `Esp8266FotaClient` facade with periodic loop ticks and time-service startup. | All trust/auth strings are empty placeholders; provide RAM-backed C strings, Wi-Fi credentials, valid HTTPS CA and signing key. It calls SNTP but does not wait for synchronization before `begin()`. |
| `examples/espressif8266/arduino/ManualTrigger/main.cpp` | Serial `c` trigger, connectivity/time gates, heap reporting, update lifecycle logging, and eboot reboot. | Provision valid CA/key/credential and synchronize time. Explicitly documents single-slot/no-confirmation limitation. |
| `examples/espressif8266/arduino/FailClosedSecurity/main.cpp` | Offline checks for unsupported RSA, downgrade, expiry, model mismatch, and HTTP response framing behavior. | No network or flash update. Its self-checks exercise helpers and transport policy, not a full live update. |

## Network-agnostic connectivity examples

[ESP-IDF W5500 Ethernet](../examples/espressif32/espidf/Ethernet/README.md)
uses SPI Ethernet and the stock ESP-IDF transport after IP and SNTP are ready.
[ESP32 Arduino W5500 Ethernet](../examples/espressif32/arduino/Ethernet/README.md)
uses Arduino-ESP32 `ETH.h` with the stock FOTA facade.
[Custom cellular transport](../examples/espressif32/espidf/CustomTransportCellular/README.md)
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
