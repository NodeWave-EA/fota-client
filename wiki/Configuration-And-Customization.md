# Configuration and Customization

## Pick a composition style

Use the platform facade when you want the provided native adapter set. Use
`FotaClient` directly when supplying your own adapter, changing runtime config,
or decorating an interface. The dependency object holds references and a
nullable `IStorage*`; keep every adapter alive for the entire client lifetime.

```cpp
fota::fota_config_t config = fota::fota_config_defaults();
fota::FotaClient client(
    fota::fota_dependencies_t{
        transport, updater, nullptr, crypto, device, system, clock, logger
    },
    config, signing_trust, server_url, hardware_model, current_version);
```

This is the direct-construction pattern used by the examples, not a standalone
ready-to-run configuration: provide valid identity, API-key authentication,
TLS trust for HTTPS, signing trust, network and suitable flash layout.

## Compile-time settings

| Macro | Default | Effect and caveat |
| --- | ---: | --- |
| `FOTA_CHUNK_SIZE` | `4096` | Default `fota_config_t::chunk_size`. `FotaClient` currently owns a fixed `chunk_[4096]`; changing the macro does **not** resize that member. |
| `FOTA_MAX_IMAGE_SIZE` | `4 MiB` | Default upper image-size policy; updater still checks real target capacity. |
| `FOTA_HTTP_TIMEOUT_MS` | `10000` | Default HTTP timeout. |
| `FOTA_DOWNLOAD_TIMEOUT_MS` | `60000` | Default download timeout. |
| `FOTA_CHECK_INTERVAL_MS` | `3600000` | Default periodic check interval. A valid manifest's optional interval can override this. |
| `FOTA_RETRY_COUNT` | `3` | Populates runtime config; current `FotaClient` does not consume this field. Retry/backoff is application policy in FullFeatured examples. |
| `FOTA_REQUIRE_SIGNATURE` | `1` | Default signature requirement. Runtime validation rejects `require_signature == false`; disabling verification is not a supported option. |
| `FOTA_ENABLE_STAGING` | `0` | Sets default config and capability flag only. Actual staging depends on an `IStorage` being provided; ESP-IDF and ESP8266 storage adapters are stubs. |
| `FOTA_ENABLE_ROLLBACK` | `1` | Sets default config/capability flag only. Actual rollback depends on hardware and bootloader adapter support. |

Macros are in `core/include/fota/fota_config.h`; each has an `#ifndef` default.
Configuration validation requires a nonzero power-of-two chunk size, nonzero
maximum image size and timeouts/interval, signature enabled, and
`chunk_size <= max_image_size`.

## Runtime tuning

Initialize from `fota_config_defaults()` and then set supported fields before
constructing the client. `chunk_size` is validated but does not change the
client's fixed 4096-byte receive array. `max_image_size` is checked against the
manifest and the adapter's independent `check_capacity`. HTTP/download
timeouts are passed to `ITransport::open`; adapter behavior determines blocking
duration. `check_interval_ms` is the fallback when the manifest omits
`check_interval_seconds`. That manifest value must be positive and convert to
milliseconds without overflowing 32 bits.

`retry_count`, `enable_staging`, and `enable_rollback` are fields/defaults, but
the current coordinator does not use them to implement retries, instantiate a
storage adapter, or turn on bootloader rollback. Select optional staging by
passing a non-null `IStorage*`; implement retry scheduling in the application.
Treat `fota_capabilities_default()` as compile-time metadata, not runtime
hardware discovery.

## Application hooks

### Manual trigger and scheduling

There is no `check_for_update()` public method. Call `begin()` to initialize or
reset the client, then call `tick()` only when your application wants to make
progress. The ManualTrigger examples receive a serial character, check network
readiness, call `begin()`, and service `tick()` while active. To impose
application-specific minimum intervals, retries, or connectivity gates, do so
outside the core and use `IClock::now_ms()` for monotonic scheduling.

### Progress observation with an `IUpdater` decorator

`FotaClient` has no progress callback or progress query. The ESP32 Arduino and
ESP-IDF `ExampleSupport.h` files demonstrate `ProgressUpdater`, which
implements all `IUpdater` methods and forwards them to the native updater. It
resets byte counters after successful `begin`, adds the successful native
write count after each `write`, and provides `total_bytes()` and
`received_bytes()` for polling. The example computes percentage and emits a
callback-like function from its loop.

When writing a decorator:

1. Implement every `IUpdater` virtual method and forward arguments/results
   unchanged.
2. Track bytes only when the wrapped `write` succeeds; use the wrapped
   `written` result rather than the requested chunk length.
3. Keep the decorator alive as long as `FotaClient`; pass it in the
   dependencies instead of the native updater.
4. Do not alter bytes or suppress errors. Progress callbacks run in the
   application loop, not from a core callback.

### Pre-reboot and lifecycle hooks

Observe `state()` after `tick()`. When it becomes `boot_validation`, close
resources, flush diagnostics, perform any application-specific pre-reboot
work, then reboot. The core does not reboot itself. On the next boot, use the
platform's pending-verification indicator and call
`confirm_healthy()`/`mark_running_image_valid()` only after the new firmware
passes the application's health checks. Do not call another `tick()` in
`boot_validation` when bootloader pending-verification is meant to protect the
image: the current core treats that tick as health confirmation.

Callbacks, `on_pre_reboot`, retries, serial command handlers, Wi-Fi checks,
and SNTP gating in the examples are application-layer functions, not core API.

## Replace a HAL interface

Implement an interface in a platform directory, inject the replacement, and
leave core/interfaces independent of vendor headers. Every method must satisfy
the ownership, error, timeout, and concurrency rules in its header. In
particular, `ITransport` must close native resources on all terminal paths and
report false from `tls_verification_configured()` until verified HTTPS trust
is selected.

| To customize | Implement / decorate | Examples and constraints |
| --- | --- | --- |
| Ethernet or cellular network | `ITransport` | Keep HTTPS certificate verification enabled. Cellular modem TLS must not be weakened to accept arbitrary certificates. |
| Logging destination | `ILogger` | Methods receive borrowed strings; do not retain them. Consider suppressing unstructured message content as ESP-IDF/ESP8266 loggers do. |
| Credentials/device identity | `IDevice` | Copy values into caller buffers; never return private signing keys. |
| Crypto engine | `ICrypto` | Use native platform crypto for SHA-256/signature verification; do not implement primitives. Unsupported algorithms return `not_supported`. |
| Flash layout/OTA | `IUpdater` | Check capacity, exact write counts, finalize before activation, and implement health/rollback only when the platform supports it. |
| Optional staging | `IStorage` | Can be omitted. Core does not activate from staging before verification. |
| Time source | `IClock` | Monotonic time is required; wall time is optional and should return an error until synchronized. |
| System operations | `ISystem` | Report actual memory, watchdog, reboot, reset and image-health capabilities. |

Use target guards consistently: ESP32 Arduino
`#if defined(ESP32) && defined(ARDUINO)`, ESP-IDF
`#if defined(ESP_PLATFORM) && !defined(ARDUINO)`, ESP8266 Arduino
`#if defined(ESP8266) && defined(ARDUINO)`, STM32 HAL
`#if defined(USE_HAL_DRIVER)`.

## Build and configuration inputs

- Host and ESP-IDF builds use C++14, `-Wall -Wextra -Werror`,
  `-fno-exceptions`, and `-fno-rtti`. PlatformIO Arduino example files set
  `-std=gnu++14`, `-Wall`, `-Wextra`, and `-Werror`; their checked-in flags do
  not explicitly disable exceptions or RTTI.
- ESP32 Arduino examples use their local `min_spiffs.csv`; it defines NVS,
  OTA metadata, two 0x1E0000-byte OTA app partitions, SPIFFS, and coredump. See
  [ESP32 Arduino](Platform-ESP32-Arduino.md#partition-layout).
- ESP-IDF `sdkconfig.defaults` select certificate bundle and bootloader
  rollback; most non-Basic examples also request the two-large-OTA-partition
  table. See [ESP-IDF configuration](Platform-ESP32-ESPIDF.md#sdk-configuration-and-partitions).
- ESP8266 PlatformIO references `eagle.flash.4m2m.ld`; that linker script is
  provided by the ESP8266 platform package, not tracked in this repository.
  See [ESP8266 build configuration](Platform-ESP8266-Arduino.md#build-and-upload).
