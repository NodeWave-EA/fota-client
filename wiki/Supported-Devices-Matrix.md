# Supported Devices Matrix

“Supported” here distinguishes source-family guards, build configuration, and
physical verification. Only the exact configurations identified below have
build records. No ESP32-series or ESP8266 device currently has a reported
flash-and-run HIL result. Choosing a chip with a similar architecture or
matching preprocessor macro does not establish compatibility.

## Family matrix

| Chip / series | CPU / radio notes | Build target or board setting found here | Flash/layout evidence | `hardware_model` |
| --- | --- | --- | --- | --- |
| ESP32 | Xtensa LX6; Wi-Fi/Bluetooth | Root PlatformIO env `board = esp32dev`; not a verified example build | No per-chip minimum stated. OTA capacity depends on selected partition table and image. | Application-defined exact string; no universal value. |
| ESP32-S2 | Xtensa LX7; Wi-Fi, no Bluetooth | No board target configured in examples | No per-chip minimum stated. | Application-defined exact string. |
| ESP32-S3 | Xtensa LX7; Wi-Fi/Bluetooth | PlatformIO `board = esp32-s3-devkitc-1`; ESP-IDF `idf.py set-target esp32s3` | Arduino example OTA CSV ends at 4 MiB and has two 0x1E0000-byte app slots. Other projects must define a suitable table. | Examples use `"esp32-s3"` or `"ESP32-S3"`; match server manifest byte-for-byte. |
| ESP32-C3 | RISC-V; Wi-Fi/Bluetooth | No board target configured in examples | No per-chip minimum stated. | Application-defined exact string. |
| ESP32-C6 | RISC-V; Wi-Fi 6/Bluetooth/802.15.4 | No board target configured in examples | No per-chip minimum stated. | Application-defined exact string. |
| ESP32-C5 | RISC-V; dual-band Wi-Fi 6 family | No board target configured in examples | No per-chip minimum stated. | Application-defined exact string. |
| ESP32-C2 | RISC-V; ESP-IDF family target (no Arduino configuration here) | No board target configured in examples | No per-chip minimum stated. | Application-defined exact string. |
| ESP32-H2 | RISC-V; no Wi-Fi (802.15.4/Bluetooth family) | No board target configured in examples | No per-chip minimum stated; Wi-Fi-only examples need a separate network transport/link. | Application-defined exact string. |
| ESP32-H4 | RISC-V family; no Wi-Fi | No board target configured in examples | No per-chip minimum stated; requires a separate compatible network path. | Application-defined exact string. |
| ESP32-P4 | RISC-V; no built-in radio | No board target configured in examples | No per-chip minimum stated; companion radio/network interface and transport integration are required for these network examples. | Application-defined exact string. |
| ESP8266 | Xtensa L106; Wi-Fi | PlatformIO `board = nodemcuv2`; `platform = espressif8266` | Linker setting `eagle.flash.4m2m.ld`; selected script is supplied by PlatformIO package. Reported Basic build has 1,044,464 B application flash limit; not a universal minimum. | Example uses `"esp8266"`; use exact configured server/device model. |

The row’s “not configured” does not mean the vendor SDK can never target that
chip. It means this repository contains no selected PlatformIO board or
per-chip build result for it. For ESP-IDF, the obvious SoC target names are
convention-based; verify that the installed ESP-IDF release supports the
target, that every adapter API and crypto primitive is enabled, and that the
partition and compiler configuration are correct before treating it as a
build target.

## Build and flash minimums

The SDK does not encode a universal per-chip minimum flash-size table.
`IUpdater::check_capacity(image_size)` is the runtime authority for the active
OTA target. For A/B update, the selected partition table must provide an
inactive slot large enough for the complete signed image plus any platform
requirements. In the checked-in ESP32 Arduino `min_spiffs.csv`, each OTA slot
is `0x1E0000` bytes and the complete table spans `0x400000` bytes. The ESP8266
example selects the platform-provided `eagle.flash.4m2m.ld` layout and checks
`ESP.getFreeSketchSpace()`.

No exact minimum for other chips can be recovered from repository
configuration, because no partition table/board definition for those chips is
provided. Do not infer it from the CPU or Wi-Fi family; base the minimum on the
selected board's flash, partition layout, bootloader, filesystem, and maximum
image size. `FOTA_MAX_IMAGE_SIZE` defaults to 4 MiB but is only a policy cap,
not a partition guarantee.

## Model matching and verification levels

`hardware_model` is a server/application string, not an automatically
detected ESP-IDF target identifier. The check is exact and case-sensitive:
manifest `hardware_model` must equal the string passed to `FotaClient`.
`esp32-s3`, `ESP32-S3`, and `esp32dev` are therefore distinct identifiers.
Provision the same exact value into the device and update service. `Esp8266Device`
does not return a model derived from silicon; the app supplies it.

| Verification level | Meaning |
| --- | --- |
| Configured | The repository contains a build file or example setting for that target. |
| Build-recorded | An existing build record/artifact confirms compilation for that exact board/framework configuration. |
| HIL | Physical board was flashed, booted, exercised through update and health behavior, and results recorded. No row currently meets this level. |

Use the relevant [ESP-IDF](Platform-ESP32-ESPIDF.md),
[ESP32 Arduino](Platform-ESP32-Arduino.md), or
[ESP8266 Arduino](Platform-ESP8266-Arduino.md) guide for target-specific steps.
