# Platform: ESP32 with Arduino

This PlatformIO adapter set is in `platforms/espressif32/arduino/`, guarded by
`ESP32 && ARDUINO`. The examples target ESP32-S3 DevKitC-1; the root
`platformio.ini` separately has an `esp32dev` configuration. Neither setting
proves compatibility with every ESP32-series SoC.

## Facade and adapters

`Esp32FotaClient` composes `Esp32Transport`, `Esp32Updater`, `Esp32Storage`,
`Esp32Crypto`, `Esp32Device`, `Esp32System`, `Esp32Clock`, and `Esp32Logger`.
Constructor parameters are server URL, hardware model, current version,
pinned signing key ID, algorithm, public-key PEM, CA PEM, `use_public_ca_bundle`,
and `enable_storage`. It exposes `begin()`, `tick()`, `cancel()`,
`confirm_healthy()`, `state()`, and `last_error()`.

| Adapter | Native implementation and limits |
| --- | --- |
| `Esp32Clock` | ESP timer monotonic milliseconds and `time()` wall time. |
| `Esp32Crypto` | mbedTLS/PSA SHA-256 and public-key signature dispatch. No private-key signing (`not_supported`). Actual algorithms depend on framework mbedTLS configuration. |
| `Esp32Device` | `Preferences` NVS namespace `fota_sec` for identity, credential, and signing trust. Offers store methods for API key, device secret, device token, and signing trust. NVS encryption is not enabled by this adapter. |
| `Esp32Logger` | Writes caller-provided tag/message to `Serial`; use core redaction or a stricter logger before sending sensitive text. |
| `Esp32Storage` | SD file staging. The application must initialize/mount SD; this adapter does not mount it. |
| `Esp32System` | Internal heap, task watchdog, restart, ESP OTA image health/rollback, reset reason. Constructor attempts a 30-second watchdog configuration/add. |
| `Esp32Transport` | `HTTPClient` plus `WiFiClientSecure`, pinned PEM CA or built-in CA bundle. HTTPS verifies server trust; HTTP is also accepted. |
| `Esp32Updater` | Next OTA partition via `esp_ota_*`; `finalize()` ends OTA write and `activate()` selects boot partition. Rollback confirmation relies on bootloader support. |

## PlatformIO build configuration

Each PlatformIO example has an independent `platformio.ini`, environment
`esp32s3`, platform `espressif32`, board `esp32-s3-devkitc-1`, framework
`arduino`, and `src/main.cpp`. It sets GNU C++14 and `-Wall -Wextra -Werror`,
and references the checkout as a local library dependency.

Build and upload:

```sh
cd examples/platformio/espressif32/Basic
pio run -e esp32s3
pio run -e esp32s3 -t upload
pio device monitor -b 115200
```

Use the corresponding project under `examples/platformio/espressif32/` for the
other PlatformIO examples. Arduino IDE sketches are separate, self-contained
copies under `examples/arduino/espressif32/`.
The checked-in examples generally call `WiFi.begin()` without credentials;
provision Wi-Fi or adapt setup before expecting connectivity. The root
`platformio.ini` uses the separate `board = esp32dev` environment and the
`examples/platformio/espressif32/Basic/src/` source filter.

## Partition layout

Six of seven PlatformIO projects select local `min_spiffs.csv`; Ethernet uses
its own `partitions.csv`. The selected Minimal SPIFFS table contains:

| Name | Offset | Size | Purpose |
| --- | ---: | ---: | --- |
| `nvs` | `0x9000` | `0x5000` | NVS |
| `otadata` | `0xe000` | `0x2000` | OTA selection metadata |
| `app0` (`ota_0`) | `0x10000` | `0x1E0000` | OTA application |
| `app1` (`ota_1`) | `0x1F0000` | `0x1E0000` | OTA application |
| `spiffs` | `0x3D0000` | `0x20000` | SPIFFS |
| `coredump` | `0x3F0000` | `0x10000` | Core dump |

The end offset is `0x400000` (4 MiB). Each OTA slot accepts at most the
partition capacity, subject to native image and application constraints. Use
a partition table matching the actual flash chip; changing source config alone
cannot create capacity.

## Preferences provisioning

`Esp32Device` reads identity keys `device_id`, `hardware`, and `version` from
namespace `fota_sec`; credentials use `api_key` or `device_secret`; signing
trust uses `sign_key_id`, `sign_algo`, and `sign_pubkey`. The example helper
loads TLS CA from `fota_tls/root_ca`; FullFeatured reads Wi-Fi `ssid` and
`password` from `fota_net`. Use a trusted provisioning path and never place
production secrets in source. `Preferences` storage is not automatically
encrypted. See [Provisioning and HIL](Provisioning-And-HIL-Testing.md).

## Footprint and status

The recorded ESP32-S3 Arduino Basic build reports **62,736 / 327,680 bytes
static RAM (19.1%)** and **1,207,432 / 1,966,080 bytes application flash
(61.4%)**. These are build report figures for that example/configuration, not
runtime free heap or a universal library overhead. Other build artifacts or
configurations may differ. HIL remains pending.
