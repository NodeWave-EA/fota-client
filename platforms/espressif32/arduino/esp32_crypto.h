#pragma once

#include "fota/i_crypto.h"

namespace fota {
#if defined(ESP32) && defined(ARDUINO)
/**
 * @brief Native ESP32 Arduino SHA-256 and public-key verification adapter.
 *
 * Uses PSA crypto on Mbed TLS 4 and legacy mbedTLS APIs on Mbed TLS 3.
 * Private keys are never accepted or copied by this class.
 */
class Esp32Crypto : public ICrypto {
public:
    Esp32Crypto();
    fota_error_t hash_sha256_init() override;
    fota_error_t hash_sha256_update(fota_byte_span_t data) override;
    fota_error_t hash_sha256_finish(uint8_t digest[32]) override;
    fota_error_t verify_signature(fota_byte_span_t digest,
                                  fota_byte_span_t signature,
                                  fota_byte_span_t public_key,
                                  const char *algorithm) override;
    fota_error_t sign_sha256(fota_byte_span_t digest,
                             const char *key_id,
                             fota_mutable_span_t signature_out,
                             size_t &signature_length) override;
};
#endif
} // namespace fota
