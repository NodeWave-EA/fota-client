#pragma once

#include "fota/i_crypto.h"

#if defined(ESP8266) && defined(ARDUINO)
#include <bearssl/bearssl_hash.h>
namespace fota {
/**
 * @brief ESP8266 BearSSL streaming SHA-256 and ECDSA-P256 verifier.
 *
 * Hash state is owned by this object. Calls on one instance must be serialized.
 */
class Esp8266Crypto : public ICrypto {
public:
    /** @brief Creates an idle hash context. */
    Esp8266Crypto();

    /** @brief Starts SHA-256 or returns busy if a hash is active. */
    fota_error_t hash_sha256_init() override;
    /** @brief Adds caller-owned bytes to the active hash. */
    fota_error_t hash_sha256_update(fota_byte_span_t data) override;
    /** @brief Finalizes SHA-256 into a caller-owned 32-byte buffer. */
    fota_error_t hash_sha256_finish(uint8_t digest[32]) override;
    /** @brief Verifies only ECDSA_P256 signatures encoded as ASN.1 DER. */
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
    br_sha256_context hash_context_;
    bool hashing_;
};
} // namespace fota
#endif
