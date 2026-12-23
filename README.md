# FOTA Client SDK

A platform-agnostic, zero-third-party-dependency firmware-over-the-air (FOTA)
SDK. Its portable C++14 core uses eight injected hardware-abstraction
interfaces and fails closed on invalid update metadata or failed verification:
it supports `ECDSA_P256` signature verification, verified TLS trust anchors,
numeric `major.minor.patch` SemVer downgrade protection, exact
`hardware_model` matching, and manifest expiry checks.

The adapters use native platform SDK APIs. Hardware execution and HIL testing
are separate from compilation; **HIL verification is pending** for every
platform listed below.

## Supported Platforms

| Platform / framework | Native update, TLS, and crypto | Build verification | HIL |
| --- | --- | --- | --- |
| ESP32 family / ESP-IDF v6.1.1 | A/B OTA app partitions (`ota_0`/`ota_1`); `app_update` rollback confirmation when `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE` is enabled; mbedTLS/PSA crypto; HTTPS requires a configured PEM CA or enabled `esp_crt_bundle`. | ESP32-S3 component and Basic example are documented as build-verified. Other ESP-IDF examples and chip targets are not individually verified. | Pending |
| ESP32 family / Arduino via PlatformIO | Dual OTA partitions and native OTA APIs; `Preferences` NVS; native mbedTLS and HTTPS with a pinned CA or built-in CA bundle. | ESP32-S3 Basic configuration is build-recorded; other example configurations are present. | Pending |
| ESP8266 / Arduino via PlatformIO | BearSSL TLS and crypto; the `Update`/`eboot` flow stages a single-slot update in free flash, not an A/B partition scheme. No NVS or rollback confirmation; compact RAM is a constraint. | NodeMCU v2 Basic configuration is build-recorded; other example configurations are present. | Pending |

The ESP32 adapters are shared across supported Wi-Fi targets in the ESP32
family, including ESP32, S2, C3, C5, and C6: select the corresponding SDK
build target and set `hardware_model` to the exact device model expected by
the update manifest. Only the ESP32-S3 configuration is build-verified here;
other chip targets are not thereby hardware- or build-verified.

## Architecture

```text
App / Example
     |
     v
FotaClient Core (portable policy and update state machine)
     |
     v
8 HAL Interfaces: ITransport, IUpdater, IStorage, ICrypto,
                  IDevice, ISystem, IClock, ILogger
     ^
     | implemented by
Platform Adapters:
  platforms/espressif32/espidf/
  platforms/espressif32/arduino/
  platforms/espressif8266/arduino/
```

Core and interfaces are platform-independent. Applications compose a
`FotaClient` with explicit adapter instances; platform hardware is not accessed
through global singletons.

## Example Suites

All paths below are relative to `examples/`. The table distinguishes
examples present in the repository from the builds verified for each suite.

| Platform / framework | Examples | Build status |
| --- | --- | --- |
| Arduino IDE | `Basic/Basic.ino`, `arduino/espressif32/*/*.ino`, `arduino/espressif8266/*/*.ino` | Each sketch is named after its containing folder and carries any required helper header locally. |
| ESP32 / PlatformIO | `platformio/espressif32/{Basic,CallbacksAndProgress,Ethernet,FailClosedSecurity,FullFeatured,ManualTrigger,PinnedCA_And_NVS}/` | Each project has its own `platformio.ini` and `src/main.cpp`; projects reference this checkout as a local library dependency. |
| ESP8266 / PlatformIO | `platformio/espressif8266/{Basic,FailClosedSecurity,ManualTrigger}/` | Each project has its own `platformio.ini` and `src/main.cpp`; projects reference this checkout as a local library dependency. |
| ESP32 / ESP-IDF | `espidf/espressif32/{Basic,CallbacksAndProgress,CustomTransportCellular,Ethernet,FailClosedSecurity,FullFeatured,ManualTrigger,PinnedCA_And_NVS}/` | `Basic` is documented as built with ESP-IDF v6.1.1 for ESP32-S3. The other projects are present but not individually build-verified. |

These are example applications, not a claim of device-level validation.
Provision the device credentials, server URL, TLS trust anchor, and signing
trust appropriate for your deployment before using an example for updates.

## Quick Start

Run commands from the repository root. Host tests use CMake and CTest:

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

ESP-IDF v6.1.1, from the Basic example project:

```sh
cd examples/espidf/espressif32/Basic
idf.py set-target esp32s3 && idf.py build
```

ESP32-S3 Arduino via PlatformIO:

```sh
cd examples/platformio/espressif32/Basic
pio run -e esp32s3
```

ESP8266 Arduino via PlatformIO:

```sh
cd examples/platformio/espressif8266/Basic
pio run -e esp8266
```

For Arduino IDE, install/open this library and select a sketch under
`File → Examples → fota-client`, or open a sketch from
`examples/arduino/<platform>/<Example>/<Example>.ino`. Choose the board and an
OTA-capable partition/flash layout noted at the top of each sketch.

From the repository root, `platformio.ini` defaults to `esp32s3`. Override it
with `pio run -e <env>` to build another root environment:
`esp32`, `esp32s2`, `esp32s3`, `esp32c3`, `esp32c5`, `esp32c6`, or `esp8266`.

## Security and Network Requirements

Allow outbound connections as applicable: **TCP 443** for HTTPS, **UDP 53**
for DNS when using hostnames, and **UDP 123** if the application obtains time
through NTP. The portable core itself does not open sockets.

HTTPS transports require a valid configured trust anchor: a pinned PEM CA or a
platform CA bundle where supported. There is no insecure TLS fallback. The
ESP-IDF and ESP8266 transports reject non-HTTPS URLs; the ESP32 Arduino
transport currently accepts `http://` URLs too, so configure HTTPS endpoints
for secure deployments.

Before finalizing or activating an update, the core requires the downloaded
byte count to match manifest `file_size`, validates the SHA-256 digest, and
verifies the signature against the injected signing key through native
platform crypto. `ECDSA_P256` is supported; unsupported algorithms or
verification failures reject the update. The core also rejects numeric
`major.minor.patch` downgrades, mismatched `hardware_model` values, malformed
manifest fields, and expired manifests.

## Known API and Platform Limitations

- The core has no app-facing manual-trigger, callback, or progress API yet.
  Examples implement those behaviors in the sketch/application layer.
- Version comparison accepts numeric `major.minor.patch` only; prerelease and
  build-metadata identifiers are not supported.
- ESP8266 uses a single-slot `Update`/`eboot` staging flow and does not provide
  rollback confirmation. Its `Esp8266Storage` adapter is an unsupported stub;
  streaming updates do not require staging. TLS buffers are 512 bytes, but the
  portable client currently has a 4096-byte receive buffer, which is a
  significant constraint on compact-RAM devices.
- Signature algorithm support varies by adapter: ESP8266 supports
  `ECDSA_P256` only; ESP-IDF supports `ECDSA_P256` and `RSA_SHA256` and rejects
  `ED25519`. Unsupported algorithms fail closed.
- The ESP-IDF `EspIdfStorage` adapter is also an unsupported stub. Enable
  rollback confirmation in the ESP-IDF bootloader configuration to use its
  rollback APIs.
- The ESP32 Arduino transport permits plain HTTP URLs. It does not silently
  disable TLS verification for HTTPS, but applications must choose HTTPS to
  protect update traffic.

## Documentation

Start at the [FOTA Client Wiki](wiki/Home.md) for architecture, API reference,
platform guides, supported devices, examples, provisioning, security, and
testing documentation.
