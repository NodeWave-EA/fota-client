# Security Model

The core is designed to fail closed before activation: it validates metadata,
strictly checks image length and SHA-256, matches a provisioned signing-key ID
and algorithm, delegates signature verification to native platform crypto, and
activates only after verification and finalization succeed. This is not a
claim that every possible transport, platform configuration, or manifest field
is cryptographically signed.

## Firmware integrity and authenticity

The manifest must provide a positive bounded `file_size`, exact
`hash_algorithm: "sha256"`, 64 hexadecimal digest characters, nonempty
signature, recognized algorithm, signing public-key ID, and future
`expires_in` (1..2,592,000 seconds). The downloaded byte count must equal the
declared size. SHA-256 is streamed over received bytes; the resulting digest is
compared to the expected hash. The signing key ID and algorithm must exactly
match the provisioned `fota_pinned_signing_key_t`. Verification and all checks
precede updater finalization and activation. Chunks may already have been
written to the inactive/prepared target; on any failed check the update is
aborted without requesting activation.

`ECDSA_P256` is the primary documented option. Firmware signatures are
base64-encoded ASN.1 DER for ECDSA adapters; ESP-IDF's PSA path converts ECDSA
DER to raw form before PSA verification where required. The core also
recognizes `RSA_SHA256` and `ED25519`, but this is not a cross-platform
promise:

| Adapter | Source-level signature support |
| --- | --- |
| ESP32 Arduino | Native mbedTLS/PSA. ECDSA-P256 and RSA-SHA256 are dispatched; Ed25519 depends on the mbedTLS build (`MBEDTLS_MD_NONE` path). Confirm availability on the selected framework build. |
| ESP32 ESP-IDF | ECDSA-P256 and RSA-SHA256; ED25519 returns `not_supported`. |
| ESP8266 Arduino | ECDSA-P256 using BearSSL ASN.1 ECDSA verification only. |

The signature authenticates the firmware digest. The code does not verify a
separate cryptographic signature over every manifest field; manifest data
depends on authenticated transport for in-transit integrity. Don't trust
firmware metadata received over plain HTTP.

## TLS trust anchors and time

HTTPS is fail-closed when the transport is used: a PEM CA or explicitly
selected public-CA bundle must be configured before opening HTTPS. A PEM CA is
a trust anchor, not a leaf-certificate pin. A root bundle trusts the roots
selected by that bundle, which is a broader trust set. There is no `setInsecure`
fallback.

| Adapter | HTTPS policy |
| --- | --- |
| ESP-IDF | Accepts HTTPS only; requires a valid PEM CA or compiled/enabled `esp_crt_bundle`; disables automatic redirects. |
| ESP32 Arduino | HTTPS requires PEM CA or selected built-in CA bundle. It also accepts HTTP URLs; the app must insist on HTTPS for update and download endpoints. No explicit redirect policy is set in this adapter. |
| ESP8266 Arduino | HTTPS only; requires successfully parsed BearSSL `X509List`; disables redirects and rejects unknown response length. TLS buffers are configured to 512 bytes each. |

**NTP and `expires_in` are separate concerns.** `expires_in` is a relative
manifest lifetime measured from fetch time using monotonic `IClock::now_ms()`.
The core does not require NTP to enforce this expiry. A correct wall clock is
needed where the TLS stack validates certificate dates. The examples that wait
for SNTP before HTTPS implement an application/TLS policy gate, not the
manifest-expiry mechanism. If network routes require hostnames, allow DNS as
well.

## Downgrade and hardware binding

Versions must be exact numeric `major.minor.patch` values. Prefix `v`, leading
zeroes, prerelease/build suffixes, malformed components, and integer overflow
are rejected. Default downgrade policy requires a strictly newer version;
equal or older versions return rollback/rejection. `hardware_model` comparison
is an exact, case-sensitive string match against the configured model.

## Network and hostile-network behavior

Typical outbound requirements are:

| Port/protocol | Purpose |
| --- | --- |
| TCP 443 | HTTPS update check, firmware download, and progress report |
| UDP 53 | DNS for hostname endpoints |
| UDP 123 | NTP/SNTP only when the application synchronizes wall time |

The actual download host may differ from the update service host. There is no
generic captive-portal detector. A captive portal that interrupts TLS, presents
an untrusted certificate, returns a non-success status, or supplies a login
page instead of a valid manifest must not result in activation. ESP-IDF and
ESP8266 explicitly disable redirects; ESP32 Arduino does not set an explicit
redirect policy. Verified HTTPS cannot protect plain HTTP, a compromised
trusted CA/private signing key, or a device provisioned with an unsuitable
trust anchor.

## Authentication boundaries

The auth helper validates `fota_d_` plus 64 hex digits and builds `Bearer
<api_key>`. It also contains fixed-buffer device-secret request/response
helpers. However, `fota_auth_resolve_header()` returns `unauthorized` for
device-secret mode, and `FotaClient::begin()` tolerates that particular
result; the current client does **not** perform a device-secret JWT exchange.
Do not assume the device-secret path authenticates successfully without
application integration. Provision only credentials appropriate to the
server, and never log or commit them.

The logging helper redacts common secret markers, but it is not a general
structured secret scanner. ESP-IDF and ESP8266 adapter loggers suppress
unstructured caller strings. Avoid logging credentials, tokens, private keys,
or full authorization headers regardless of adapter.

## Honest platform boundaries

- **Example-layer policy gates:** the FailClosedSecurity examples exercise
  rejection cases and mirror hardware/expiry checks in example code. These
  demos do not contact a server or perform flash updates. The core independently
  validates hardware model and expiry on a real manifest.
- **ESP8266 `eboot`:** the adapter uses `Update`/eboot flash-swap. It is not
  dual-OTA and has no post-boot valid/invalid confirmation or rollback API.
  `confirm_healthy()` and `reject_and_rollback()` return `not_supported`.
- **ESP32 rollback:** rollback requires compatible OTA partitions and
  bootloader rollback configuration. The ESP-IDF examples enable
  `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE`; this is not an implicit guarantee
  for another project.
- **Staging:** ESP-IDF and ESP8266 `IStorage` are stubs returning
  `not_supported`; streaming does not require staging. ESP32 Arduino SD storage
  requires application-side SD initialization.
- **Plain HTTP:** ESP32 Arduino allows it. Core verifies TLS when URL scheme is
  HTTPS but does not globally require HTTPS for every URL.
- **Constrained RAM:** the portable client has a fixed 4096-byte chunk array,
  irrespective of `FOTA_CHUNK_SIZE`; the ESP8266 TLS buffer setting does not
  shrink this member.

For device-specific provisioning and negative-test steps, see
[Provisioning and HIL Testing](Provisioning-And-HIL-Testing.md).
