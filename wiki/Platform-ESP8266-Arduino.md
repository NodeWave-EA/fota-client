# Platform: ESP8266 with Arduino

The adapter set is in `platforms/espressif8266/arduino/` and guarded by
`ESP8266 && ARDUINO`. The recorded build target is PlatformIO `nodemcuv2`
(`esp8266`). Hardware execution is not verified.

## Facade and adapters

`Esp8266FotaClient` constructor arguments are server URL, hardware model,
current version, signing key ID, signing algorithm, public-key PEM, TLS CA PEM,
auth credential, `uses_api_key`, and `enable_storage`. It exposes
`begin()`, `tick()`, `cancel()`, `confirm_healthy()`, `state()`, and
`last_error()`. Constructor strings held by `Esp8266Device` are borrowed and
must remain alive.

| Adapter | Native implementation and limits |
| --- | --- |
| `Esp8266Clock` | Extends 32-bit `millis()` into a 64-bit monotonic count; calls must be serialized. Wall time is unavailable until plausibly synchronized. |
| `Esp8266Crypto` | BearSSL SHA-256 and ECDSA-P256 signature verification only; ECDSA signature encoding is ASN.1 DER. Signing and other algorithms return `not_supported`. |
| `Esp8266Device` | Derives six lowercase-hex device ID from `ESP.getChipId()`; borrows model/version/credential/CA strings. No NVS-backed provisioning. |
| `Esp8266Logger` | Serial output suppresses message content and prints a fixed marker. |
| `Esp8266Storage` | Stub; all staging methods return `not_supported`. |
| `Esp8266System` | Free heap, `yield()` watchdog feed, restart; reset reason is zero and image valid/invalid methods return `not_supported`. |
| `Esp8266Transport` | HTTPS-only `HTTPClient` over BearSSL; parsed CA is required, redirects disabled, known content length required, 512-byte TLS buffers. |
| `Esp8266Updater` | Arduino `Update`/eboot flash-swap. It stages the new sketch in free flash; `Update.end()` arms swap. No A/B OTA slots or post-boot health confirmation. |

### Single-slot eboot behavior

ESP8266 does not use ESP32's `ota_0`/`ota_1` partition model. The adapter checks
`ESP.getFreeSketchSpace()`, streams to the native `Update` mechanism, and
finalizes before the eboot swap/reboot. `activate()` only completes the
adapter's finalized state; the example then requests restart. If a new image
does not boot, this adapter cannot confirm/reject it or invoke a supported
rollback API. Do not describe this as rollback protection.

## Build and upload

All three example PlatformIO environments use `board = nodemcuv2`, framework
`arduino`, GNU C++14, `-Wall -Wextra -Werror`, and source filters for core,
ESP8266 adapters, and one example. They set
`board_build.ldscript = eagle.flash.4m2m.ld`; the linker script is supplied by
the ESP8266 PlatformIO platform package, not stored in this repository.
ManualTrigger and FailClosedSecurity additionally define
`FOTA_CHUNK_SIZE=512`, which does not change `FotaClient`'s 4096-byte member
buffer.

```sh
cd examples/espressif8266/arduino/Basic
pio run -e esp8266
pio run -e esp8266 -t upload
pio device monitor -b 115200
```

## TLS, flash, and RAM constraints

The application must supply a valid CA PEM before `begin()`. The adapter parses
it into a BearSSL trust list and rejects HTTPS if parsing/configuration failed.
The examples use ordinary RAM-backed C strings; `Esp8266Device` does not read
Arduino `PROGMEM` strings directly. If storing a CA or key in flash, copy it
into an appropriately sized RAM buffer using application-specific code before
constructing the facade.

The `IStorage` stub means enable-storage must remain false. The portable client
still allocates a fixed 4096-byte chunk buffer, and BearSSL configures 512-byte
input/output TLS buffers; budget heap for both, network objects, signature
parsing, and application globals. The recorded NodeMCU v2 Basic build reports
**43,760 / 81,920 bytes RAM (53.4%)** and **412,555 / 1,044,464 bytes
application flash (39.5%)**. These are build-time report figures, not a promise
of available runtime heap. Measure heap and largest free block on the actual
device. HIL is pending.
