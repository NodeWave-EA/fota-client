# Platform: ESP32 with ESP-IDF

The adapter lives in `platforms/espressif32/espidf/` and is guarded by
`ESP_PLATFORM && !ARDUINO`. Example projects select ESP32-S3 and the checked
support records name ESP-IDF v6.1.1. Shared family guards are not proof for
other ESP32-series chips; see [Supported Devices](Supported-Devices-Matrix.md).

## Adapter set

| Class | Native responsibility |
| --- | --- |
| `EspIdfClock` | `esp_timer_get_time()` monotonic milliseconds; `time()` wall time, `timeout` until positive. |
| `EspIdfCrypto` | Instance-owned PSA SHA-256; mbedTLS/PSA verification for ECDSA-P256 DER and RSA-SHA256. ED25519 and private-key signing return `not_supported`. Hash calls on one instance are serialized. |
| `EspIdfDevice` | Copies constructor identity/model/version into fixed buffers. Reads/writes credential and public trust strings from NVS namespace `fota_sec`; NVS must be initialized first. Does not provide a signing private key. |
| `EspIdfLogger` | Maps severity to ESP log level but emits a fixed suppressed-message marker, never caller tag/message strings. |
| `EspIdfStorage` | Stub; all staging operations return `not_supported` (after basic argument checks). |
| `EspIdfSystem` | Internal free-heap bytes, task watchdog feed, restart, image valid/invalid rollback, reset reason. |
| `EspIdfTransport` | HTTPS-only `esp_http_client`, per-request timeout, PEM CA or enabled `esp_crt_bundle`, no automatic redirects, known-length bounded reads. |
| `EspIdfUpdater` | Writes the next OTA partition with `esp_ota_begin/write/end`, selects boot partition separately, confirms health or marks invalid and reboots. Exact byte count is required. |

`EspIdfDevice` constructor takes `(device_id, hardware_model,
current_version)`. Provisioning methods are `store_api_key`,
`store_device_secret`, and `store_trust_anchor`; the trust-anchor method
accepts public-key PEM and rejects text containing `PRIVATE KEY`.
`EspIdfTransport` exposes `set_ca_pem()` and `use_builtin_ca_bundle()`.
`EspIdfUpdater::activate()` selects the finalized target but does not reboot.

## CMake wiring

The platform component's `CMakeLists.txt` registers the eight `espidf_*.cpp`
adapter sources, exports its directory plus core/interface include paths, and
requires `app_update`, `esp_http_client`, `esp-tls`, `heap`, `esp_system`,
`log`, `mbedtls`, `nvs_flash`, `spi_flash`, and `esp_timer`. It compiles with
GNU C++14, `-Wall -Wextra -Werror -fno-exceptions -fno-rtti`.

The example's top-level CMake adds
`platforms/espressif32/espidf` to `EXTRA_COMPONENT_DIRS`. Its `main` component
compiles the portable `core/src/*.cpp` implementation and includes core and
interface headers. Do not copy the Basic example's `"espidf"` component
requirement blindly into unrelated projects; use the actual component names
in the consuming project's `REQUIRES`.

## SDK configuration and partitions

Basic `sdkconfig.defaults` contains:

```ini
CONFIG_MBEDTLS_CERTIFICATE_BUNDLE=y
CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y
```

ManualTrigger, CallbacksAndProgress, FailClosedSecurity, PinnedCA_And_NVS, and
FullFeatured also request `CONFIG_PARTITION_TABLE_TWO_OTA_LARGE=y` and enable
the certificate bundle and rollback. FullFeatured additionally has
`CONFIG_BOOTLOADER_APP_ROLLBACK_CONFIRM_BY_APP=y`. These are example defaults,
not universal sdkconfig values; confirm generated `sdkconfig` and the selected
partition table in a consuming project. Two OTA app slots are necessary for
the ESP-IDF update flow and rollback requires the bootloader option.

## TLS, NVS, and time

`EspIdfTransport` starts with trust unconfigured. Configure a CA PEM using
`set_ca_pem()` or select `use_builtin_ca_bundle()` only when
`CONFIG_MBEDTLS_CERTIFICATE_BUNDLE` is enabled. HTTPS is required; HTTP is
rejected and redirects are disabled. The platform and app must initialize
network interfaces, Wi-Fi, NVS, and optional SNTP.

`ExampleSupport.h` initializes NVS with `nvs_flash_init()`, loads identity and
signing fields from `fota_sec`, Wi-Fi from `fota_net`, and optional TLS root
from `fota_tls/root_ca`. Its `configure_tls()` prefers a nonempty PEM CA, and
can explicitly select the bundle otherwise. Examples gate HTTPS on a
synchronized wall clock because certificate validity checks need a usable
clock; this is separate from monotonic `expires_in` enforcement.

## Build and flash

Install ESP-IDF v6.1.1 and set `IDF_PATH`, then from the selected project
directory:

```sh
cd examples/espressif32/espidf/Basic
idf.py set-target esp32s3
idf.py build
idf.py -p PORT flash monitor
```

For another example, change `Basic` to its directory. The checked-in Basic
source is primarily a composition/initialization example; its URL, identity,
and trust are placeholders, and it does not provision Wi-Fi or exercise a
complete update. Other examples load the documented NVS layout. Flash with an
appropriate ESP32-S3 device and provision before expecting a live update.

## Footprint and verification

No numeric ESP-IDF linker/memory footprint is recorded in this repository's
verification material. Do not extrapolate Arduino numbers to ESP-IDF. The
ESP32-S3 build record is build-only; physical HIL, rollback behavior, trust
configuration, and update-server interoperability remain to be verified on
hardware.
