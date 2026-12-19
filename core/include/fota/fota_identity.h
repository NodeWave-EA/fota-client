#pragma once

#include <stddef.h>
#include <stdint.h>

#include "fota/fota_error.h"

namespace fota {
/** @brief Fixed-size non-secret device identity. */
struct fota_device_identity_t {
    char device_id[64];
    char hardware_model[64];
    char current_version[32];
};

/** @brief Authentication credential mode, kept distinct to prevent credential mixing. */
enum class fota_auth_mode_t : uint8_t {
    none,
    api_key,
    device_secret
};

/** @brief Source and identity of a firmware-signing trust anchor. */
struct fota_signing_trust_t {
    char key_id[32];
    char algorithm[16];
};

/**
 * @brief Validates and copies a strict 64-character lowercase/uppercase hex device secret.
 * @pre out_size is at least 65.
 * @post out is null-terminated only on success.
 */
fota_error_t fota_validate_device_secret(const char *secret, char *out, size_t out_size);

/**
 * @brief Validates and copies an API key with the `fota_d_` prefix.
 * @pre out_size is at least 71.
 * @post out is null-terminated only on success.
 */
fota_error_t fota_validate_api_key(const char *api_key, char *out, size_t out_size);

/** @brief Validates a device identity and returns a typed error. */
fota_error_t fota_validate_identity(const fota_device_identity_t &identity);
} // namespace fota
