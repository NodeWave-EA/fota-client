#if defined(ESP32) && defined(ARDUINO)

#include "esp32_crypto.h"

#include <cstring>

#if defined(MBEDTLS_VERSION_MAJOR) && MBEDTLS_VERSION_MAJOR >= 4
#include <psa/crypto.h>
#endif
#include <mbedtls/version.h>
#include <mbedtls/pk.h>
#include <mbedtls/md.h>

#if !defined(MBEDTLS_VERSION_MAJOR) || MBEDTLS_VERSION_MAJOR < 4
#include <mbedtls/sha256.h>
#endif

namespace fota {
namespace {
#if !defined(MBEDTLS_VERSION_MAJOR) || MBEDTLS_VERSION_MAJOR < 4
mbedtls_sha256_context sha256_context;
bool sha256_initialized = false;
#else
psa_hash_operation_t sha256_context = PSA_HASH_OPERATION_INIT;
bool sha256_initialized = false;
#endif
} // namespace

Esp32Crypto::Esp32Crypto() {}

fota_error_t Esp32Crypto::hash_sha256_init() {
#if defined(MBEDTLS_VERSION_MAJOR) && MBEDTLS_VERSION_MAJOR >= 4
    if (psa_crypto_init() != PSA_SUCCESS) return fota_error_t::crypto;
    sha256_context = psa_hash_operation_t();
    sha256_context = PSA_HASH_OPERATION_INIT;
    if (psa_hash_setup(&sha256_context, PSA_ALG_SHA_256) != PSA_SUCCESS) {
        return fota_error_t::crypto;
    }
#else
    mbedtls_sha256_init(&sha256_context);
    if (mbedtls_sha256_starts(&sha256_context, 0) != 0) {
        mbedtls_sha256_free(&sha256_context);
        return fota_error_t::crypto;
    }
#endif
    sha256_initialized = true;
    return fota_error_t::ok;
}

fota_error_t Esp32Crypto::hash_sha256_update(fota_byte_span_t data) {
    if (!sha256_initialized || !data.data || data.length == 0U) {
        return fota_error_t::invalid_argument;
    }
#if defined(MBEDTLS_VERSION_MAJOR) && MBEDTLS_VERSION_MAJOR >= 4
    if (psa_hash_update(&sha256_context, data.data, data.length) != PSA_SUCCESS) {
        return fota_error_t::crypto;
    }
#else
    if (mbedtls_sha256_update(&sha256_context, data.data, data.length) != 0) {
        return fota_error_t::crypto;
    }
#endif
    return fota_error_t::ok;
}

fota_error_t Esp32Crypto::hash_sha256_finish(uint8_t digest[32]) {
    if (!sha256_initialized || !digest) return fota_error_t::invalid_argument;
#if defined(MBEDTLS_VERSION_MAJOR) && MBEDTLS_VERSION_MAJOR >= 4
    size_t output_length = 0;
    psa_status_t status = psa_hash_finish(&sha256_context, digest, 32U,
                                          &output_length);
    sha256_initialized = false;
    if (status != PSA_SUCCESS || output_length != 32U) return fota_error_t::crypto;
#else
    const int status = mbedtls_sha256_finish(&sha256_context, digest);
    mbedtls_sha256_free(&sha256_context);
    sha256_initialized = false;
    if (status != 0) return fota_error_t::crypto;
#endif
    return fota_error_t::ok;
}

fota_error_t Esp32Crypto::verify_signature(fota_byte_span_t digest,
                                           fota_byte_span_t signature,
                                           fota_byte_span_t public_key,
                                           const char *algorithm) {
    if (!digest.data || digest.length != 32U ||
        !signature.data || signature.length == 0U ||
        !public_key.data || public_key.length == 0U ||
        !algorithm) {
        return fota_error_t::invalid_argument;
    }

#if defined(MBEDTLS_VERSION_MAJOR) && MBEDTLS_VERSION_MAJOR >= 4
    if (psa_crypto_init() != PSA_SUCCESS) return fota_error_t::crypto;
#endif

    mbedtls_pk_context key;
    mbedtls_pk_init(&key);
    const int parse_status = mbedtls_pk_parse_public_key(
        &key, public_key.data, public_key.length + 1U);
    if (parse_status != 0) {
        mbedtls_pk_free(&key);
        return fota_error_t::crypto;
    }

#if defined(MBEDTLS_VERSION_MAJOR) && MBEDTLS_VERSION_MAJOR >= 4
    psa_algorithm_t psa_algorithm = 0;
    psa_key_usage_t usage = PSA_KEY_USAGE_VERIFY_HASH;
    if (std::strcmp(algorithm, "ECDSA_P256") == 0) {
        psa_algorithm = PSA_ALG_ECDSA(PSA_ALG_SHA_256);
    } else if (std::strcmp(algorithm, "RSA_SHA256") == 0) {
        psa_algorithm = PSA_ALG_RSA_PKCS1V15_SIGN(PSA_ALG_SHA_256);
    } else if (std::strcmp(algorithm, "ED25519") == 0) {
        psa_algorithm = PSA_ALG_PURE_EDDSA;
    } else {
        mbedtls_pk_free(&key);
        return fota_error_t::not_supported;
    }
    if (!mbedtls_pk_can_do_psa(&key, psa_algorithm, usage)) {
        mbedtls_pk_free(&key);
        return fota_error_t::signature_invalid;
    }
#endif

    int verify_status;
    if (std::strcmp(algorithm, "ED25519") == 0) {
#if defined(MBEDTLS_MD_NONE)
        verify_status = mbedtls_pk_verify(&key, MBEDTLS_MD_NONE,
                                          digest.data, digest.length,
                                          signature.data, signature.length);
#else
        verify_status = -1;
#endif
    } else {
        verify_status = mbedtls_pk_verify(&key, MBEDTLS_MD_SHA256,
                                          digest.data, digest.length,
                                          signature.data, signature.length);
    }
    mbedtls_pk_free(&key);
    return verify_status == 0 ? fota_error_t::ok
                              : fota_error_t::signature_invalid;
}

fota_error_t Esp32Crypto::sign_sha256(fota_byte_span_t,
                                      const char *,
                                      fota_mutable_span_t,
                                      size_t &signature_length) {
    signature_length = 0;
    return fota_error_t::not_supported;
}
} // namespace fota

#endif
