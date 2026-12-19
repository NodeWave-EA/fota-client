# FOTA Client SDK

A hardware-agnostic, C++14 firmware-over-the-air client for embedded devices.
The portable core uses fixed-size data, explicit dependency injection, and
eight HAL interfaces; platform code is isolated in adapters. The update path
requires exact image length, SHA-256 integrity, a pinned signing key, and
strict numeric-version downgrade checks before activation.

> **Verification status:** Host behavior and target builds are separate claims.
> Build records are limited to ESP32-S3 and NodeMCU v2 configurations noted in
> [Testing and Verification](Testing-And-Verification.md). Physical
> flash-and-run HIL is pending; no device is claimed as hardware-verified.

## Start here

| Goal | Page |
| --- | --- |
| Understand layers, lifecycle, and HAL contracts | [Architecture](Architecture.md) |
| Look up every portable header, field, method, and error | [Core API Reference](Core-API-Reference.md) |
| Configure the client or extend an adapter | [Configuration and Customization](Configuration-And-Customization.md) |
| Understand security properties and current limits | [Security Model](Security-Model.md) |
| Build for ESP-IDF or ESP32 Arduino | [ESP32 ESP-IDF](Platform-ESP32-ESPIDF.md) · [ESP32 Arduino](Platform-ESP32-Arduino.md) |
| Build for ESP8266 Arduino | [ESP8266 Arduino](Platform-ESP8266-Arduino.md) |
| Check chip/board evidence | [Supported Devices Matrix](Supported-Devices-Matrix.md) |
| Choose an example | [Examples Guide](Examples-Guide.md) |
| Provision a device or run HIL | [Provisioning and HIL Testing](Provisioning-And-HIL-Testing.md) |
| Run host unit tests and troubleshoot | [Testing and Verification](Testing-And-Verification.md) |

## Status matrix

| Area | Build/test evidence | HIL |
| --- | --- | --- |
| Portable C++14 core | Seven host CMake/CTest executables are configured; see the test page for exact build instructions. | Not applicable |
| ESP32-S3 Arduino | PlatformIO example build configurations are present; recorded example build footprints are provided on the platform page. | Pending |
| ESP32-S3 ESP-IDF | Basic project is configured for ESP-IDF v6.1.1; numeric footprint is not recorded. Other example directories are present but not individually verified here. | Pending |
| ESP8266 `nodemcuv2` | PlatformIO configuration and a recorded Basic build footprint are available. | Pending |
| Other ESP32/ESP8266 variants | No per-chip build evidence in this repository. Shared source guards do not establish compatibility. | Pending |

This repository does not report a physical test as passed. See the [device
matrix](Supported-Devices-Matrix.md) for what is configured versus unverified.

## Core workflows

- [Build an ESP32-S3 ESP-IDF example](Platform-ESP32-ESPIDF.md#build-and-flash)
- [Build an ESP32-S3 Arduino example](Platform-ESP32-Arduino.md#platformio-build-configuration)
- [Build an ESP8266 Arduino example](Platform-ESP8266-Arduino.md#build-and-upload)
- [Provision identity, credentials, and trust](Provisioning-And-HIL-Testing.md#provisioning)
- [Run the seven host suites](Testing-And-Verification.md#run-the-host-tests)
- [Port or replace a HAL interface](Configuration-And-Customization.md#replace-a-hal-interface)

## Pages

- [Architecture](Architecture.md)
- [Core API Reference](Core-API-Reference.md)
- [Configuration and Customization](Configuration-And-Customization.md)
- [Security Model](Security-Model.md)
- [Platform: ESP32 ESP-IDF](Platform-ESP32-ESPIDF.md)
- [Platform: ESP32 Arduino](Platform-ESP32-Arduino.md)
- [Platform: ESP8266 Arduino](Platform-ESP8266-Arduino.md)
- [Supported Devices Matrix](Supported-Devices-Matrix.md)
- [Examples Guide](Examples-Guide.md)
- [Provisioning and HIL Testing](Provisioning-And-HIL-Testing.md)
- [Testing and Verification](Testing-And-Verification.md)
