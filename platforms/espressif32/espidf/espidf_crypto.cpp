#if defined(ESP_PLATFORM) && !defined(ARDUINO)

#include "espidf_crypto.h"

#include <mbedtls/ecp.h>
#include <mbedtls/pk.h>
#include <mbedtls/version.h>
#include <cstring>

namespace fota {
EspIdfCrypto::EspIdfCrypto()
    : hash_operation_(PSA_HASH_OPERATION_INIT), hashing_(false) {}

EspIdfCrypto::~EspIdfCrypto() {
    if (hashing_) (void)psa_hash_abort(&hash_operation_);
}

fota_error_t EspIdfCrypto::hash_sha256_init() {
    if (hashing_) return fota_error_t::busy;
    if (psa_crypto_init() != PSA_SUCCESS) return fota_error_t::crypto;
    hash_operation_ = PSA_HASH_OPERATION_INIT;
    if (psa_hash_setup(&hash_operation_, PSA_ALG_SHA_256) != PSA_SUCCESS) {
        (void)psa_hash_abort(&hash_operation_);
        return fota_error_t::crypto;
    }
    hashing_ = true;
    return fota_error_t::ok;
}

fota_error_t EspIdfCrypto::hash_sha256_update(fota_byte_span_t data) {
    if (!hashing_ || !data.data || data.length == 0U) {
        return fota_error_t::invalid_argument;
    }
    if (psa_hash_update(&hash_operation_, data.data, data.length) !=
        PSA_SUCCESS) {
        (void)psa_hash_abort(&hash_operation_);
        hashing_ = false;
        return fota_error_t::crypto;
    }
    return fota_error_t::ok;
}

fota_error_t EspIdfCrypto::hash_sha256_finish(uint8_t digest[32]) {
    if (!hashing_ || !digest) return fota_error_t::invalid_argument;
    size_t output_length = 0U;
    const psa_status_t result =
        psa_hash_finish(&hash_operation_, digest, 32U, &output_length);
    hashing_ = false;
    if (result != PSA_SUCCESS || output_length != 32U) {
        (void)psa_hash_abort(&hash_operation_);
        return fota_error_t::crypto;
    }
    return fota_error_t::ok;
}

fota_error_t EspIdfCrypto::verify_signature(fota_byte_span_t digest,
                                            fota_byte_span_t signature,
                                            fota_byte_span_t public_key,
                                            const char *algorithm) {
    if (!digest.data || digest.length != 32U ||
        !signature.data || signature.length == 0U ||
        !public_key.data || public_key.length == 0U || !algorithm) {
        return fota_error_t::invalid_argument;
    }
    if (std::strcmp(algorithm, "ED25519") == 0) {
        return fota_error_t::not_supported;
    }
    if (std::strcmp(algorithm, "ECDSA_P256") != 0 &&
        std::strcmp(algorithm, "RSA_SHA256") != 0) {
        return fota_error_t::not_supported;
    }

    uint8_t pem_buffer[2048];
    const bool is_pem = public_key.length >= 10U &&
        std::memcmp(public_key.data, "-----BEGIN", 10U) == 0;
    if (is_pem) {
        if (public_key.length >= sizeof(pem_buffer)) {
            return fota_error_t::invalid_argument;
        }
        std::memcpy(pem_buffer, public_key.data, public_key.length);
        pem_buffer[public_key.length] = '\0';
    }

    mbedtls_pk_context key;
    mbedtls_pk_init(&key);
    const int parse_result = mbedtls_pk_parse_public_key(
        &key,
        is_pem ? pem_buffer : public_key.data,
        is_pem ? public_key.length + 1U : public_key.length);
    if (parse_result != 0) {
        mbedtls_pk_free(&key);
        return fota_error_t::crypto;
    }

    int verify_result = -1;
    if (std::strcmp(algorithm, "ECDSA_P256") == 0) {
        if (mbedtls_pk_can_do(&key, MBEDTLS_PK_ECKEY) ||
            mbedtls_pk_can_do(&key, MBEDTLS_PK_ECDSA)) {
            const mbedtls_ecp_keypair *ec_key = mbedtls_pk_ec(&key);
            if (ec_key && ec_key->grp.id == MBEDTLS_ECP_DP_SECP256R1) {
                verify_result = mbedtls_pk_verify(
                    &key, MBEDTLS_MD_SHA256, digest.data, digest.length,
                    signature.data, signature.length);
            }
        }
    } else if (mbedtls_pk_can_do(&key, MBEDTLS_PK_RSA)) {
        verify_result = mbedtls_pk_verify(
            &key, MBEDTLS_MD_SHA256, digest.data, digest.length,
            signature.data, signature.length);
    }
    mbedtls_pk_free(&key);
    return verify_result == 0 ? fota_error_t::ok
                              : fota_error_t::signature_invalid;
}

fota_error_t EspIdfCrypto::sign_sha256(fota_byte_span_t,
                                       const char *,
                                       fota_mutable_span_t,
                                       size_t &signature_length) {
    signature_length = 0U;
    return fota_error_t::not_supported;
}
} // namespace fota

#endif
