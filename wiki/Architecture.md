# Architecture

## Layers and dependencies

```text
 Application / examples
          |
          v
 Portable core  --------------------->  HAL interfaces
                                            ^
                                            |
                                 platform adapters
                                            |
                 ESP32 Arduino / ESP-IDF / ESP8266 Arduino

 Host tests ------------------------------> HAL interfaces
```

The source dependency rule is `examples -> platforms -> interfaces <- core`;
tests also depend on interfaces and core. `core/` contains policy and
stateful update orchestration. `interfaces/` contains platform-neutral
contracts. Each `platforms/<vendor>/<framework>/` directory wraps native
network, crypto, storage, flash, clock, device, logging, and system facilities.
Examples compose these objects. The core and interfaces must not include
Arduino or vendor SDK headers.

`fota_dependencies_t` is non-owning: seven references and an optional
`IStorage*` are passed to `FotaClient`. Every referenced object must outlive
the client. Buffers and all manifest/config structs are fixed-size; the core
does not own platform resources. Core operations avoid exceptions and RTTI,
and are built with C++14 and strict warnings. Adapter methods may be
synchronous; `tick()` is not a guarantee that every operation is
non-blocking.

## Update data flow

```mermaid
sequenceDiagram
    participant App
    participant Core as FotaClient / core
    participant Net as ITransport
    participant Dev as IDevice
    participant Crypto as ICrypto
    participant Flash as IUpdater
    App->>Core: begin()
    App->>Core: tick() until check
    Core->>Dev: read identity / auth
    Core->>Net: GET /api/v1/ota/check
    Net-->>Core: bounded manifest
    Core->>Core: validate fields, version, model, expiry
    Core->>Flash: capacity check and begin
    Core->>Net: GET download_url
    loop chunks up to 4096 bytes
        Net-->>Core: bytes
        Core->>Crypto: update SHA-256
        Core->>Flash: write exact bytes
    end
    Core->>Crypto: finish hash and verify pinned signature
    Core->>Flash: finalize, then activate
    Core-->>App: boot_validation state
    App->>App: reboot and platform health policy
    App->>Flash: confirm healthy (where supported)
```

The client uses the existing API paths in source: update check
`GET /api/v1/ota/check?hardware=...&version=...` and status
`POST /api/v1/ota/device/progress`. Firmware bytes are streamed in bounded
reads and written to the updater before signature verification; failed
verification aborts and never requests activation.

## Lifecycle state machine

`fota_state_t` declares these states, in order:

`idle`, `initializing`, `connecting`, `authenticating`, `checking_update`,
`processing_manifest`, `verifying_manifest`, `update_available`, `downloading`,
`verifying_firmware`, `preparing_update`, `finalizing_update`,
`activating_update`, `reboot_pending`, `boot_validation`,
`reporting_status`, `completed`, `failed`, `cancelled`.

The conservative `fota_state_can_transition(from, to)` helper permits:

| From | Direct destinations |
| --- | --- |
| `idle` | `initializing` |
| `initializing` | `connecting` |
| `connecting` | `authenticating` |
| `authenticating` | `checking_update` |
| `checking_update` | `processing_manifest`, `completed` |
| `processing_manifest` | `verifying_manifest` |
| `verifying_manifest` | `update_available`, `completed` |
| `update_available` | `downloading` |
| `downloading` | `verifying_firmware` |
| `verifying_firmware` | `preparing_update` |
| `preparing_update` | `finalizing_update` |
| `finalizing_update` | `activating_update` |
| `activating_update` | `reboot_pending` |
| `reboot_pending` | `boot_validation` |
| `boot_validation` | `reporting_status` |
| `reporting_status` | `completed` |
| `completed`, `failed`, `cancelled` | None |

From any state, the helper allows transition to `failed` or `cancelled`.
`completed`, `failed`, and `cancelled` may transition to `idle`.

**Important distinction:** this vocabulary/helper models a full lifecycle, but
the present `FotaClient::tick()` uses only a subset. Its active path is
`idle -> initializing -> connecting -> authenticating -> checking_update`,
then either `completed` (`no_update`) or `update_available -> downloading ->
verifying_firmware -> boot_validation`. `completed`, `failed`, and
`cancelled` return to `idle` on a later tick. The client itself does not call
`ISystem::reboot()`. An application must reboot after activation. Examples
detect bootloader pending-verification and perform health confirmation; calling
`tick()` again in `boot_validation` instead calls `confirm_healthy()` directly.

The update-session enum in `fota_update.h` is separate:
`idle`, `preparing`, `downloading`, `verifying`, `verified`, `finalized`,
`activated`, `aborted`, `failed`.

## The eight HAL contracts

All buffers are caller-owned unless explicitly noted. Platform adapters
translate native errors to `fota_error_t`; unsupported capabilities must return
`not_supported`, not fake success.

| Interface | Exact contract |
| --- | --- |
| `IClock` | Supplies monotonic milliseconds and optional synchronized Unix seconds. `virtual ~IClock()`; `virtual uint64_t now_ms() const = 0`; `virtual fota_error_t wall_time_seconds(uint64_t &out) const = 0`. `out` is unchanged on failure. |
| `ICrypto` | Native SHA-256 streaming, signature verification, and optional platform-key signing; private key material stays platform-owned. `virtual ~ICrypto()`; `virtual fota_error_t hash_sha256_init() = 0`; `virtual fota_error_t hash_sha256_update(fota_byte_span_t data) = 0`; `virtual fota_error_t hash_sha256_finish(uint8_t digest[32]) = 0`; `virtual fota_error_t verify_signature(fota_byte_span_t digest, fota_byte_span_t signature, fota_byte_span_t public_key, const char *algorithm) = 0`; `virtual fota_error_t sign_sha256(fota_byte_span_t digest, const char *key_id, fota_mutable_span_t signature_out, size_t &signature_length) = 0`. |
| `IDevice` | Copies identity and secret/trust material into caller-owned buffers. `virtual ~IDevice()`; `virtual fota_error_t get_device_id(char *out, size_t out_size) const = 0`; `virtual fota_error_t get_hardware_model(char *out, size_t out_size) const = 0`; `virtual fota_error_t get_current_version(char *out, size_t out_size) const = 0`; `virtual fota_error_t get_auth_credential(fota_mutable_span_t out) const = 0`; `virtual fota_error_t get_auth_mode(bool &uses_api_key) const = 0`; `virtual fota_error_t get_trust_anchor(fota_mutable_span_t out) const = 0`. |
| `ILogger` | Synchronously emits a borrowed, preformatted message; must not retain pointers and should return quickly. `fota_log_level_t : uint8_t` values are `error`, `warn`, `info`, `debug`, `verbose`, `disabled`. `virtual ~ILogger()`; `virtual fota_error_t log(fota_log_level_t level, const char *tag, const char *message) = 0`. |
| `IStorage` | Optional staged-file operations. `virtual ~IStorage()`; `virtual fota_error_t get_size(const char *name, size_t &size_out) = 0`; `virtual fota_error_t open(const char *name, bool append) = 0`; `virtual fota_error_t write(fota_byte_span_t data) = 0`; `virtual fota_error_t close() = 0`; `virtual fota_error_t remove(const char *name) = 0`. Passing `nullptr` disables staging. |
| `ISystem` | Exposes runtime memory, watchdog, reboot, image-health and reset-reason operations. `virtual ~ISystem()`; `virtual fota_error_t get_free_memory(size_t &bytes_out) const = 0`; `virtual fota_error_t feed_watchdog() = 0`; `virtual fota_error_t reboot() = 0`; `virtual fota_error_t mark_running_image_valid() = 0`; `virtual fota_error_t mark_running_image_invalid() = 0`; `virtual uint32_t get_reset_reason() const = 0`. Reboot/rollback may not return. |
| `ITransport` | Owns network resources; caller serializes requests. Methods are non-blocking or return within timeout. `virtual ~ITransport()`; `virtual fota_error_t open(const char *method, const char *url, fota_byte_span_t body, uint32_t timeout_ms, int32_t &status_out) = 0`; `virtual fota_error_t read(fota_mutable_span_t out, size_t &bytes_read) = 0`; `virtual fota_error_t close() = 0`; `virtual bool tls_verification_configured() const = 0`. |
| `IUpdater` | Owns flash target and boot-health operations, but does not judge image trust. `virtual ~IUpdater()`; `virtual fota_error_t check_capacity(size_t image_size) = 0`; `virtual fota_error_t begin(size_t image_size) = 0`; `virtual fota_error_t write(fota_byte_span_t data, size_t &written) = 0`; `virtual fota_error_t finalize() = 0`; `virtual fota_error_t activate() = 0`; `virtual fota_error_t abort() = 0`; `virtual fota_error_t confirm_healthy() = 0`; `virtual fota_error_t reject_and_rollback() = 0`. |

## Platform adapters and examples

Implemented adapter sets are ESP32 Arduino, ESP32 ESP-IDF, and ESP8266
Arduino. Their native differences and current stubs are covered in the
[platform guides](Platform-ESP32-ESPIDF.md),
[ESP32 Arduino guide](Platform-ESP32-Arduino.md), and
[ESP8266 guide](Platform-ESP8266-Arduino.md). Examples provide composition,
Wi-Fi setup, scheduling, and user-facing policies; these are not additional
methods on the portable client.
