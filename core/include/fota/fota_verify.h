#pragma once

#include "fota/fota_error.h"
#include "fota/fota_identity.h"
#include "fota/fota_types.h"
#include "fota/fota_version.h"

#include <stddef.h>
#include <stdint.h>

namespace fota {
class ICrypto;

/** @brief Fixed-size image verification manifest; no heap-backed fields. */
struct fota_verification_manifest_t {
    char version[32];
    char sha256_hex[65];
    char signature_base64[512];
    char signature_algorithm[16];
    char public_key_id[32];
    uint32_t image_size;
};

/** @brief Trusted signing key supplied to verification by device provisioning. */
struct fota_pinned_signing_key_t {
    char key_id[32];
    char algorithm[16];
    char public_key_pem[2048];
};

/**
 * @brief Portable hash, signature, key-pin, and downgrade verifier.
 *
 * ICrypto is the only cryptographic dependency. Empty or malformed signatures,
 * missing trust anchors, and malformed downgrade versions are rejected.
 */
fota_error_t fota_verify_downgrade(const char* current_version, const char* candidate_version,
                                   bool allow_same_version);

fota_error_t fota_verify_manifest(const fota_verification_manifest_t& manifest,
                                  const char* current_version, uint32_t max_image_size);

fota_error_t fota_verify_sha256_hex(fota_byte_span_t computed_digest,
                                    const char* expected_sha256_hex);

fota_error_t fota_verify_firmware(ICrypto& crypto, fota_byte_span_t computed_digest,
                                  const fota_verification_manifest_t& manifest,
                                  const fota_pinned_signing_key_t& trusted_key);
} // namespace fota
