# Core API Reference

This page describes the public headers in `core/include/fota/`. All symbols are
in namespace `fota`; platform interfaces are documented in
[Architecture](Architecture.md#the-eight-hal-contracts). Unless stated
otherwise, output buffers are caller-owned and core does not retain caller
buffers.

## `fota_auth.h` - authentication helpers

| Public type | Fields |
| --- | --- |
| `fota_auth_request_t` | `char device_id[64]`; `char device_secret[65]`. |
| `fota_auth_response_t` | `char token[512]`; `char token_type[16]`; `uint64_t expires_in`. |

Functions:

- `fota_error_t fota_auth_build_request(const fota_auth_request_t &request, char *out, size_t out_size)` builds JSON for the existing device-authenticate request. Device ID must be nonempty and contain no control, quote, or backslash characters; secret must be 64 hex characters. Output changes only on success.
- `fota_error_t fota_auth_parse_response(const char *json, fota_auth_response_t &out)` parses token, exact `"Bearer"` token type, and `expires_in` in 1..2,592,000 seconds. Unknown fields are ignored.
- `fota_error_t fota_auth_resolve_header(const IDevice &device, char *out, size_t out_size)` formats a validated API key as `Bearer <key>`. Device-secret mode returns `unauthorized`; JWT exchange is not connected to `FotaClient`.
- `fota_error_t fota_auth_validate_signing_key(const fota_signing_trust_t &trusted, const char *fetched_key_id, const char *fetched_algorithm)` requires configured trust and exact key ID/algorithm match. No configured key ID returns `unauthorized`.

## `fota_capabilities.h` - compile-time capability snapshot

`fota_capabilities_t` fields are `bool rollback`, `staging`,
`secure_storage`, and `signature_verification`.
`fota_capabilities_t fota_capabilities_default()` initializes rollback from
`FOTA_ENABLE_ROLLBACK`, staging from `FOTA_ENABLE_STAGING`, sets signature
verification true, and leaves secure storage false. This is a declared
capability snapshot, not proof that the selected adapter can implement the
capability.

## `fota_client.h` - FOTA coordinator

`fota_dependencies_t` fields are `ITransport &transport`, `IUpdater &updater`,
nullable `IStorage *storage`, and references `ICrypto &crypto`, `IDevice
&device`, `ISystem &system`, `IClock &clock`, `ILogger &logger`.

`fota_client_manifest_t` fields are `bool update_available`; `char
version[32]`; `char firmware_id[64]`; `char hardware_model[64]`; `char
sha256_hex[65]`; `char hash_algorithm[16]`; `char signature_base64[512]`;
`char signature_algorithm[16]`; `char public_key_id[32]`; `char
download_url[512]`; `uint32_t file_size`; `uint32_t expires_in`; and `uint32_t
check_interval_seconds`.

The constructor is
`FotaClient(fota_dependencies_t dependencies, fota_config_t config,
fota_pinned_signing_key_t trust, const char *server_url, const char
*hardware_model, const char *current_version)`. It copies constructor text
into fixed internal buffers and borrows dependency objects. Public methods:

- `fota_error_t begin()` validates configuration, checks TLS configuration for
  HTTPS, loads available device identity/version fields, and resolves auth.
- `fota_error_t tick()` advances or services the state machine; some transport
  and updater calls can be synchronous.
- `fota_error_t cancel()` aborts updater/storage and closes transport.
- `fota_error_t confirm_healthy()` delegates to updater health confirmation.
- `fota_state_t state() const` returns current state.
- `fota_error_t last_error() const` returns the last recorded error.

No client-level callback registration, manual-trigger method, or progress
accessor exists. Apps control scheduling by deciding when to call `tick()`.
See [Customization](Configuration-And-Customization.md#application-hooks).

## `fota_config.h` - compile-time and runtime settings

Override macros before compiling; defaults are guarded with `#ifndef`.

| Macro | Default | Runtime field |
| --- | ---: | --- |
| `FOTA_CHUNK_SIZE` | `4096` | `chunk_size` |
| `FOTA_MAX_IMAGE_SIZE` | `4U * 1024U * 1024U` bytes | `max_image_size` |
| `FOTA_HTTP_TIMEOUT_MS` | `10000U` | `http_timeout_ms` |
| `FOTA_DOWNLOAD_TIMEOUT_MS` | `60000U` | `download_timeout_ms` |
| `FOTA_CHECK_INTERVAL_MS` | `3600000U` | `check_interval_ms` |
| `FOTA_RETRY_COUNT` | `3U` | `retry_count` |
| `FOTA_REQUIRE_SIGNATURE` | `1` | `require_signature` |
| `FOTA_ENABLE_STAGING` | `0` | `enable_staging` |
| `FOTA_ENABLE_ROLLBACK` | `1` | `enable_rollback` |

`fota_config_t` fields are `size_t chunk_size`; `uint32_t max_image_size`,
`http_timeout_ms`, `download_timeout_ms`, `check_interval_ms`, `retry_count`;
and `bool require_signature`, `enable_staging`, `enable_rollback`.
`fota_config_t fota_config_defaults()` maps macros to runtime fields.
`fota_error_t fota_config_validate(const fota_config_t &config)` rejects zero or
non-power-of-two chunk size; zero image, HTTP timeout, download timeout, or
check interval; disabled signature requirement; and chunk size larger than
maximum image size. It does not modify the struct.

## `fota_diagnostics.h` - bounded health/watchdog helpers

`fota_diagnostics_t` fields are `size_t free_heap`, `uint64_t monotonic_ms`,
and `uint64_t wall_time_seconds`.
`fota_error_t fota_collect_diagnostics(ISystem &system,
fota_diagnostics_t &out)` currently populates free heap; the two time fields
remain zero. Heap errors propagate.

`fota_watchdog_t` has a default constructor and methods:
`fota_error_t arm(ISystem &system, uint64_t now_ms, uint32_t timeout_ms)`;
`fota_error_t feed(ISystem &system, uint64_t now_ms)`;
`fota_error_t tick(ISystem &system, uint64_t now_ms, bool &expired)`;
`fota_error_t confirm(ISystem &system)`;
`fota_error_t reject(ISystem &system)`; and `bool is_pending() const`.
`tick` marks an expired image invalid and returns `rollback`; `confirm` marks it
valid. `now_ms` is monotonic.
`fota_error_t fota_monotonic_elapsed(uint64_t start_ms, uint64_t now_ms,
uint64_t interval_ms, bool &elapsed)` rejects zero interval or backwards time.

## `fota_error.h` - result codes

`enum class fota_error_t : int16_t`:

| Name | Value | Meaning |
| --- | ---: | --- |
| `ok` | 0 | Success |
| `no_update` | 1 | No update available |
| `cancelled` | 2 | Operation cancelled |
| `invalid_argument` | -1 | Invalid input/buffer |
| `invalid_version` | -2 | Invalid strict version |
| `invalid_config` | -3 | Invalid configuration |
| `invalid_state` | -4 | Operation not valid in current state |
| `transport` | -5 | Network/HTTP failure |
| `timeout` | -6 | Timed operation or expiry |
| `unauthorized` | -7 | Authentication or trust rejected |
| `manifest` | -8 | Malformed/invalid manifest |
| `hash_mismatch` | -9 | Digest missing, invalid, or mismatched |
| `signature_invalid` | -10 | Signature verification failed |
| `crypto` | -11 | Native cryptography failure |
| `storage` | -12 | Staging/provisioning storage failure |
| `flash` | -13 | Update target/write/finalization failure |
| `insufficient_capacity` | -14 | Image exceeds available target |
| `rollback` | -15 | Rollback/health action or downgrade rejected |
| `busy` | -16 | Adapter already has an active operation |
| `not_supported` | -17 | Platform feature unavailable |
| `internal` | -18 | Internal failure |

`bool fota_error_is_failure(fota_error_t)` is true only for negative values.
Positive `no_update` and `cancelled` are not classified as failures by this
helper.

## `fota_identity.h` - identity, credentials, and trust identifiers

- `fota_device_identity_t`: `char device_id[64]`, `char hardware_model[64]`,
  `char current_version[32]`.
- `enum class fota_auth_mode_t : uint8_t`: `none`, `api_key`, `device_secret`.
- `fota_signing_trust_t`: `char key_id[32]`, `char algorithm[16]`.
- `fota_error_t fota_validate_device_secret(const char *secret, char *out, size_t out_size)` accepts
  exactly 64 upper/lowercase hexadecimal characters; output capacity >= 65.
- `fota_error_t fota_validate_api_key(const char *api_key, char *out, size_t out_size)` accepts
  exactly `fota_d_` plus 64 hex characters; output capacity >= 72.
- `fota_error_t fota_validate_identity(const fota_device_identity_t &identity)` checks
  that ID, model, and version are nonempty.

## `fota_logging.h` - redaction/filter helpers

- `fota_error_t fota_log_redact(const char *tag, const char *message, char *out,
  size_t out_size)` copies a fixed-size message or replaces the whole line with
  `[REDACTED]` when it contains case-insensitive markers for authorization,
  bearer, device secret, API key, private key, or PEM begin marker.
- `fota_error_t fota_log_emit(ILogger &logger, fota_log_level_t current_level,
  fota_log_level_t message_level, const char *tag, const char *message)`
  applies level filtering and emits the redacted line.

`fota_log_level_t : uint8_t` values: `error`, `warn`, `info`, `debug`,
`verbose`, `disabled`. Redaction is a marker-based display filter, not a
structured secret detector; adapters may apply stricter suppression.

## `fota_state.h` - client state

`fota_state_t : uint8_t` values, in declaration order:
`idle`, `initializing`, `connecting`, `authenticating`, `checking_update`,
`processing_manifest`, `verifying_manifest`, `update_available`, `downloading`,
`verifying_firmware`, `preparing_update`, `finalizing_update`,
`activating_update`, `reboot_pending`, `boot_validation`, `reporting_status`,
`completed`, `failed`, `cancelled`.
`bool fota_state_can_transition(fota_state_t from, fota_state_t to)` checks
the transition table in [Architecture](Architecture.md#lifecycle-state-machine).

## `fota_transport.h` - bounded HTTP parsing/building

- `fota_http_request_t`: `char method[8]`, `url[512]`, `authorization[640]`,
  borrowed `fota_byte_span_t body`, `uint32_t timeout_ms`.
- `fota_http_response_t`: `int32_t status`, `uint32_t content_length`,
  `bool content_length_present`, `chunked`, `truncated`, `size_t body_length`.
- `fota_error_t fota_transport_parse_url(const char *url, char *host, size_t host_size, char *path, size_t path_size, uint16_t &port, bool &is_https)` parses absolute
  HTTP/HTTPS URLs with bounded outputs.
- `fota_error_t fota_transport_build_request(ITransport &transport, fota_http_request_t &request, char *wire, size_t wire_size)` validates GET/POST/HEAD, timeout, URL, and HTTPS trust and
  writes a bounded HTTP/1.1 header.
- `fota_error_t fota_transport_read_response(ITransport &transport, fota_mutable_span_t out, fota_http_response_t &response, size_t &bytes_read)` performs bounded body reads and
  closes on read error or overrun.
- `fota_error_t fota_transport_validate_status(const fota_http_response_t &response)` accepts 2xx,
  maps 401/403 to `unauthorized`, and other invalid/non-2xx statuses to
  `transport`.
- `fota_error_t fota_transport_parse_headers(const char *headers, size_t headers_length, fota_http_response_t &response)` parses status, `Content-Length` and `Transfer-Encoding:
  chunked`; rejects malformed headers and simultaneous length plus chunked.

## `fota_types.h` - byte/image value types

- `fota_byte_span_t`: `const uint8_t *data`, `size_t length`, borrowed read-only
  bytes.
- `fota_mutable_span_t`: `uint8_t *data`, `size_t length`, caller-owned mutable
  bytes.
- `fota_image_info_t`: `uint32_t major`, `minor`, `patch`, `size`.

## `fota_update.h` - streaming update session

- `fota_update_state_t : uint8_t`: `idle`, `preparing`, `downloading`,
  `verifying`, `verified`, `finalized`, `activated`, `aborted`, `failed`.
- `fota_update_progress_t`: `size_t bytes_received`, `uint32_t image_size`,
  `uint8_t percentage`.
- `fota_update_session_t`: `fota_update_state_t state`, `uint32_t image_size`,
  `size_t bytes_received`, `char staging_name[128]`.
- `fota_error_t fota_update_begin(fota_update_session_t &session, IUpdater &updater, IStorage *storage, ICrypto &crypto, uint32_t image_size)` checks capacity, starts hashing and updater, and optionally opens staging.
- `fota_error_t fota_update_write_chunk(fota_update_session_t &session, IUpdater &updater, IStorage *storage, ICrypto &crypto, fota_byte_span_t chunk, fota_update_progress_t &progress)` validates bounds, hashes, optionally stages, then requires an exact updater write; failure aborts.
- `fota_error_t fota_update_verify_finalize_activate(fota_update_session_t &session, IUpdater &updater, IStorage *storage, ICrypto &crypto, const char *current_version, const fota_verification_manifest_t &manifest, const fota_pinned_signing_key_t &trusted_key, bool activate)` verifies exact length, digest, signature, then finalizes and optionally activates.
- `fota_error_t fota_update_verify_finalize_activate_until(fota_update_session_t &session, IUpdater &updater, IStorage *storage, ICrypto &crypto, const char *current_version, const fota_verification_manifest_t &manifest, const fota_pinned_signing_key_t &trusted_key, bool activate, IClock &clock, uint64_t expires_at_ms)` adds monotonic expiry checks before finalization and activation.
- `fota_error_t fota_update_abort(fota_update_session_t &session, IUpdater &updater, IStorage *storage)` aborts and closes optional storage.
- `fota_error_t fota_update_confirm_healthy(IUpdater &updater)` and `fota_error_t fota_update_reject_and_rollback(IUpdater &updater)` forward image health actions.

## `fota_verify.h` - manifest, digest, signature, downgrade checks

- `fota_verification_manifest_t`: `char version[32]`, `char sha256_hex[65]`,
  `char signature_base64[512]`, `char signature_algorithm[16]`, `char public_key_id[32]`,
  `uint32_t image_size`.
- `fota_pinned_signing_key_t`: `char key_id[32]`, `char algorithm[16]`,
  `char public_key_pem[2048]`.
- `fota_error_t fota_verify_downgrade(const char *current_version, const char *candidate_version, bool allow_same_version)` compares strict numeric
  versions; equality is rejected unless explicitly allowed.
- `fota_error_t fota_verify_manifest(const fota_verification_manifest_t &manifest, const char *current_version, uint32_t max_image_size)` checks nonzero bounded
  size, 64-hex digest, nonempty syntactically valid signature, recognized
  algorithm, key ID, and upgrade version.
- `fota_error_t fota_verify_sha256_hex(fota_byte_span_t computed_digest, const char *expected_sha256_hex)` compares a 32-byte digest to 64 hex digits.
- `fota_error_t fota_verify_firmware(ICrypto &crypto, fota_byte_span_t computed_digest, const fota_verification_manifest_t &manifest, const fota_pinned_signing_key_t &trusted_key)`
  checks digest, then exact key ID and algorithm and delegates signature
  verification.

Core algorithm identifiers are `ECDSA_P256`, `RSA_SHA256`, and `ED25519`;
actual support is adapter-specific and fail-closed. See the
[security page](Security-Model.md#firmware-integrity-and-authenticity).

## `fota_version.h` - strict numeric version helpers

- `fota_semver_t`: `uint32_t major`, `minor`, `patch`.
- `fota_error_t fota_version_parse(const char *text, size_t length, fota_semver_t &out)` accepts only exact `major.minor.patch`, with no leading
  zero except `0`, prefix, suffix, or overflow. Output remains unchanged on
  failure.
- `int fota_version_compare(const fota_semver_t&, const fota_semver_t&)`
  returns negative, zero, or positive according to order.
