# Testing and Verification

## Run the host tests

The host build uses CMake/C++14 and does not require an embedded toolchain:

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

The CMake project registers seven executables:

| Source / CTest executable | Main coverage in the test source |
| --- | --- |
| `tests/unit/auth_tests.cpp` / `fota_auth_tests` | Device-secret request validation/JSON, Bearer response parsing and expiry, API-key header, provider errors, key pin/algorithm. |
| `tests/unit/foundation_tests.cpp` / `fota_foundation_tests` | Strict SemVer parse/compare, malformed input/output preservation, config validation, error classification and state transitions. |
| `tests/unit/integration_tests.cpp` / `fota_integration_tests` | Full mock update/no-update lifecycle, server check interval, abort on signature failure, manifest integer/hash/model/expiry/check-interval validation. |
| `tests/unit/system_tests.cpp` / `fota_system_tests` | Log-level filtering and redaction, monotonic elapsed helper, diagnostics error propagation, watchdog arm/feed/expire/confirm/reject. |
| `tests/unit/transport_tests.cpp` / `fota_transport_tests` | URL/request construction, HTTPS trust gate, header/status handling, bounded reads, malformed headers, truncation and close behavior. |
| `tests/unit/update_tests.cpp` / `fota_update_tests` | Streaming with optional/absent storage, exact writes, abort paths, hash/signature/truncation rejection, health actions, expiry immediately before activation. |
| `tests/unit/verification_tests.cpp` / `fota_verification_tests` | SHA-256 comparison, signature syntax/dispatch, pinned key rejection, downgrade/equality and strict version behavior. |

Tests use interface doubles; they do not prove native TLS, OTA flash,
bootloader rollback, device memory use, or wireless behavior. Add focused host
tests for portable changes and run the actual target build for adapter changes.
For hardware behavior, use the [HIL checklist](Provisioning-And-HIL-Testing.md).

## Build verification represented in the repository

- Host CMake defines all seven test executables and applies `-Wall -Wextra
  -Werror -fno-exceptions -fno-rtti`.
- PlatformIO example environments exist for ESP32-S3 (`esp32-s3-devkitc-1`)
  and ESP8266 NodeMCU v2 (`nodemcuv2`).
- ESP-IDF example projects use CMake and `sdkconfig.defaults`, target ESP32-S3
  in the documented build command, and expect ESP-IDF v6.1.1.
- Reported footprints and status distinctions are in the platform guides.
  Build success is not HIL verification; HIL is pending for all targets.

## Troubleshooting

| Symptom | Checks |
| --- | --- |
| CMake compiler/link errors | Use a C++14-capable host compiler. Ensure you are at the repository root and include directories `core/include` and `interfaces/include` are preserved by any custom build. Review the first compiler diagnostic; strict warnings are errors by design. |
| Missing test target | Run `cmake -S . -B build` again after source/config changes, then `cmake --build build`; inspect `ctest --test-dir build -N` for registered tests. |
| ESP-IDF component/dependency error | Use the requested ESP-IDF environment, export `IDF_PATH`, run `idf.py set-target esp32s3`, and ensure the project includes `platforms/espressif32/espidf` via `EXTRA_COMPONENT_DIRS`. Check `REQUIRES` against component names in the installed SDK. |
| PlatformIO cannot find source or linker script | Run `pio` from the example's directory. Keep its `src_dir`, source filter, include paths, and partition/linker settings intact. The ESP8266 `eagle.flash.4m2m.ld` comes from the platform package, not this repository. |
| HTTPS `unauthorized` / TLS not configured | Set a valid CA PEM or explicitly select an enabled public bundle before `begin()`. ESP-IDF/ESP8266 require HTTPS; ESP32 Arduino accepts HTTP but that is not secure for firmware traffic. |
| TLS certificate validation fails | Check CA chain, endpoint hostname, system wall clock and synchronization. NTP affects date-based certificate validation, not the core's relative `expires_in` check. |
| Authorization fails | Confirm an API key has exact `fota_d_` + 64 hex form and expected server permissions. Current `FotaClient` does not exchange device secret for JWT; a secret-only credential is not a working integrated auth flow. |
| Signature rejected | Check base64 signature, key ID and exact algorithm match, public PEM formatting, native algorithm availability, and ECDSA DER encoding. ESP8266 supports ECDSA-P256 only; ESP-IDF does not support ED25519. |
| Manifest rejected | Check strict integer JSON fields, `file_size` <= configured maximum and target capacity, exact `sha256`, model string/case, valid expiry, and strict three-component version. |
| Update aborts or no capacity | Ensure full image fits inactive OTA partition/sketch space; inspect partition CSV or `eagle.flash.4m2m.ld` selection, and verify exact transport byte counts and updater write counts. |
| ESP8266 heap exhaustion or TLS handshake failure | Measure `ESP.getFreeHeap()` and `ESP.getMaxFreeBlockSize()` before/after handshake and update. Account for the fixed 4096-byte core chunk, 512-byte BearSSL buffers, public-key parsing, and app globals. `FOTA_CHUNK_SIZE=512` does not shrink the core array. |
| Rollback APIs fail / image not protected | ESP32 needs compatible dual-OTA partitions and bootloader rollback enabled. ESP8266 eboot does not implement image confirmation or rollback. |

See [Security Model](Security-Model.md) for what the SDK does and does not
guarantee, and each [platform guide](Platform-ESP32-ESPIDF.md) for exact
configuration.
