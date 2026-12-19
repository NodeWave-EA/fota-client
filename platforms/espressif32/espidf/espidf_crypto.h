#pragma once

#include "fota/i_crypto.h"

#if defined(ESP_PLATFORM) && !defined(ARDUINO)
#include <psa/crypto.h>
namespace fota {
/**
 * @brief ESP-IDF PSA SHA-256 and native mbedTLS/PSA signature verification.
 *
 * Hash state belongs to this instance. Signing is unsupported; private keys
 * are never accepted or copied. Calls are synchronous; one instance is not
 * safe for concurrent hash operations.
 */
class EspIdfCrypto : public ICrypto {
public:
    /** @brief Creates an idle, instance-owned hashing context. */
    EspIdfCrypto();
    /** @brief Aborts an unfinished hash operation. */
    ~EspIdfCrypto() override;

    /** @brief Starts SHA-256; returns busy if a hash is already active. */
    fota_error_t hash_sha256_init() override;
    /** @brief Adds caller-owned bytes to the active hash. */
    fota_error_t hash_sha256_update(fota_byte_span_t data) override;
    /** @brief Finalizes SHA-256 into a 32-byte caller buffer. */
    fota_error_t hash_sha256_finish(uint8_t digest[32]) override;
    /** @brief Verifies supported ECDSA-P256 DER or RSA-SHA256 signatures. */
    fota_error_t verify_signature(fota_byte_span_t digest,
                                  fota_byte_span_t signature,
                                  fota_byte_span_t public_key,
                                  const char *algorithm) override;
    /** @brief Returns not_supported; private-key signing is not exposed. */
    fota_error_t sign_sha256(fota_byte_span_t digest,
                             const char *key_id,
                             fota_mutable_span_t signature_out,
                             size_t &signature_length) override;

private:
    psa_hash_operation_t hash_operation_;
    bool hashing_;
};
} // namespace fota
#endif
