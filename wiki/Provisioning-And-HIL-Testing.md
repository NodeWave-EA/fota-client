# Provisioning and HIL Testing

Provisioning binds a device identity and exact hardware model to the service,
sets an authentication mode, and installs separate trust for the HTTPS server
and firmware signer. Never commit production credentials, device secrets,
private keys, or device-specific CA/configuration values. Devices need the
**public firmware verification key**; signing private keys stay in the release
system.

## Provisioning

### Values to provision

| Value | Purpose / requirements |
| --- | --- |
| `device_id` | Device identity used by service requests. ESP32 Arduino reads it from NVS; ESP8266 derives six lowercase hex digits from chip ID; ESP-IDF examples load it from NVS. |
| `hardware_model` | Exact, case-sensitive match against manifest. Define a product convention and use it identically in device, image service and manifest. |
| `current_version` | Exact numeric `major.minor.patch`, no prefix/suffix/leading zeros; must represent installed firmware for downgrade protection. |
| Authentication | Core header helper supports API key `fota_d_` + 64 hex as `Bearer` auth. Device-secret request/response helpers exist but are not integrated into the FotaClient JWT exchange path. |
| Signing trust | Firmware key ID, supported algorithm identifier and corresponding **public** key PEM. It must match manifest `public_key_id` and signature algorithm exactly. |
| TLS trust | PEM CA certificate or explicitly selected public CA bundle where adapter supports one. This is separate from the firmware-signing public key. |
| Wi-Fi/network | Required by checked-in Wi-Fi examples, but provided by application/platform rather than portable core. |

### ESP32 Arduino Preferences / NVS

The `Esp32Device` adapter reads namespace `fota_sec`: `device_id`, `hardware`,
`version`, `api_key` (preferred when present) or `device_secret`,
`sign_key_id`, `sign_algo`, and `sign_pubkey`. `ExampleSupport.h` reads
`fota_tls/root_ca`; FullFeatured reads `fota_net/ssid` and `fota_net/password`.
`Esp32Device` has helper methods to store credential and signing trust but no
complete identity/Wi-Fi/CA provisioning application. `Preferences` is not
automatically encrypted by this SDK.

Provision process:

1. Use a protected manufacturing or authenticated provisioning path to write
   the keys; don't put real values in `main.cpp`.
2. Set `hardware` and `version` to the product's exact model string and current
   firmware version. Ensure the update manifest uses the same model text,
   including case.
3. Store the API key expected by the service; it must meet the core validator's
   exact format. The adapter can also retrieve a device secret, but the
   portable client does not exchange it for a JWT.
4. Store the firmware-signing key ID, algorithm and public PEM. Never store a
   signing private key on the device.
5. Store the HTTPS server CA PEM in `fota_tls/root_ca`, or explicitly configure
   a supported CA bundle in the app. A CA must fit the 2048-byte example
   buffer and be accepted by the selected TLS stack.
6. Store Wi-Fi SSID/password under `fota_net` for FullFeatured; other sketches
   may need app-specific connectivity setup.
7. If confidentiality at rest is required, configure and validate platform NVS
   encryption separately. The adapter does not enable it.
8. Reboot and confirm every expected key can be read before enabling updates.

### ESP-IDF NVS provisioning

Call `nvs_flash_init()` before adapter credential operations. `ExampleSupport.h`
loads `fota_sec/device_id`, `hardware`, `version`, `sign_key_id`, `sign_algo`,
and `sign_pubkey`; `fota_net/ssid` and `password`; and (in pinned-CA examples)
`fota_tls/root_ca`. `EspIdfDevice` reads/writes `api_key` or `device_secret`
from `fota_sec` and can store a public PEM as `trust_anchor`; the helper's
firmware-signing fields and TLS CA are separate values. No complete
provisioning utility is shipped. Provision auth fields under the names the
adapter reads, and confirm the selected example is actually loading them.

### ESP8266 Arduino provisioning

`Esp8266Device` derives device ID from `ESP.getChipId()` and borrows ordinary
RAM-backed C strings for model, version, auth credential and CA. Its facade
also receives signing key ID/algorithm/public PEM. There is no NVS adapter and
no direct `PROGMEM` string handling. Set server-side device ID to the derived
six-hex value; load/copy flash strings into RAM before constructing the
facade. Select API-key mode only for a valid key. A valid parsed BearSSL CA
must be supplied or facade `begin()` fails. Storage and rollback confirmation
are unsupported.

## Hardware-in-the-loop checklist

HIL is pending. Use an isolated test service, dedicated devices and test
signing keys. Record board/revision, chip, flash size/partition table, compiler
and SDK versions, firmware revisions, logs and network conditions. Call HIL
passed only after an actual board has been flashed and run through the
applicable lifecycle.

### Happy path

- [ ] Confirm Wi-Fi/Ethernet/cellular route and DNS resolution for service,
      download, and time hostnames.
- [ ] Confirm wall clock is synchronized before HTTPS when certificate-date
      validation requires it.
- [ ] Read back identity, exact model/version, auth mode, firmware signing
      key ID/algorithm/public key, and TLS trust.
- [ ] Serve a valid manifest with exact model, strictly newer numeric SemVer,
      supported algorithm/key ID, exact positive file size, lowercase or
      uppercase 64-digit SHA-256, valid signature over image digest, and
      `expires_in` in 1..2,592,000 seconds.
- [ ] Confirm TLS validation and authorization to update-check and download
      endpoints, including a separate download hostname if used.
- [ ] Observe exact image byte count, streamed hash/signature validation,
      updater finalize and activation only after verification.
- [ ] Reboot after `boot_validation`. On ESP32 with bootloader rollback
      enabled, confirm the healthy image before accepting further update work.
- [ ] Verify device version and service-side progress/status after reboot.

### Fail-closed negative tests

- [ ] Wrong CA, expired certificate, not-yet-valid certificate (with valid
      wall clock), and untrusted TLS endpoint: no image activation.
- [ ] Captive portal/login response, HTTP error status, truncated/malformed
      manifest, or malformed response body: no activation.
- [ ] Missing/empty/malformed signature, invalid signature, unsupported
      algorithm, absent signing trust, wrong key ID, and wrong algorithm pin:
      reject.
- [ ] Change firmware bytes without changing signed digest; integrity check
      must fail before finalization/activation.
- [ ] Declare file size smaller or larger than transferred bytes; updater must
      not activate.
- [ ] Invalid hash algorithm, malformed SHA-256, empty/zero/oversized image,
      insufficient target capacity, short flash write, and interrupted read:
      abort and do not activate.
- [ ] Test absent, zero, >30-day, and expired `expires_in`; also let a valid
      manifest expire before download/finalization/activation.
- [ ] Offer equal, lower, malformed, prefixed, prerelease, or build-suffixed
      version; strict version policy must reject it.
- [ ] Change model spelling or case; exact hardware match must reject it.
- [ ] On ESP32 rollback-enabled configuration, force new firmware to fail
      health checks and verify bootloader rollback; also verify the happy-path
      confirmation prevents rollback.
- [ ] On ESP8266, document that eboot has no confirm/reject API. Do not record
      an ESP8266 rollback-confirmation test as passed.

Testing HIL demonstrates the tested configuration only. It does not extend
compatibility claims to other ESP32/ESP8266 series or SDK versions.
