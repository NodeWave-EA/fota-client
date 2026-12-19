#if defined(ESP8266) && defined(ARDUINO)

#include "esp8266_crypto.h"

#include <BearSSLHelpers.h>
#include <bearssl/bearssl_ec.h>
#include <cstring>

namespace fota {
Esp8266Crypto::Esp8266Crypto() : hashing_(false) {}

fota_error_t Esp8266Crypto::hash_sha256_init() {
    if (hashing_) return fota_error_t::busy;
    br_sha256_init(&hash_context_);
    hashing_ = true;
    return fota_error_t::ok;
}

fota_error_t Esp8266Crypto::hash_sha256_update(fota_byte_span_t data) {
    if (!hashing_ || (!data.data && data.length != 0U)) {
        return fota_error_t::invalid_argument;
    }
    if (data.length != 0U) {
        br_sha256_update(&hash_context_, data.data, data.length);
    }
    return fota_error_t::ok;
}

fota_error_t Esp8266Crypto::hash_sha256_finish(uint8_t digest[32]) {
    if (!hashing_ || !digest) return fota_error_t::invalid_argument;
    br_sha256_out(&hash_context_, digest);
    hashing_ = false;
    return fota_error_t::ok;
}

fota_error_t Esp8266Crypto::verify_signature(fota_byte_span_t digest,
                                              fota_byte_span_t signature,
                                              fota_byte_span_t public_key,
                                              const char *algorithm) {
    if (!digest.data || digest.length != 32U ||
        !signature.data || signature.length == 0U ||
        !public_key.data || public_key.length == 0U || !algorithm) {
        return fota_error_t::invalid_argument;
    }
    if (std::strcmp(algorithm, "ECDSA_P256") != 0) {
        return fota_error_t::not_supported;
    }

    BearSSL::PublicKey key;
    bool parsed = false;
    if (public_key.length >= 10U &&
        std::memcmp(public_key.data, "-----BEGIN", 10U) == 0) {
        static const size_t kPemBufferSize = 512U;
        if (public_key.length >= kPemBufferSize) {
            return fota_error_t::invalid_argument;
        }
        char pem[kPemBufferSize];
        std::memcpy(pem, public_key.data, public_key.length);
        pem[public_key.length] = '\0';
        parsed = key.parse(pem);
    } else {
        parsed = key.parse(public_key.data, public_key.length);
    }
    if (!parsed || !key.isEC()) return fota_error_t::signature_invalid;

    const br_ec_public_key *ec_key = key.getEC();
    const br_ec_impl *ec_implementation = br_ec_get_default();
    const br_ecdsa_vrfy verify_asn1 = br_ecdsa_vrfy_asn1_get_default();
    if (!ec_key || ec_key->curve != BR_EC_secp256r1 ||
        !ec_implementation || !verify_asn1) {
        return fota_error_t::signature_invalid;
    }

    const uint32_t verified = verify_asn1(
        ec_implementation, digest.data, digest.length, ec_key, signature.data,
        signature.length);
    return verified == 1U ? fota_error_t::ok
                          : fota_error_t::signature_invalid;
}

fota_error_t Esp8266Crypto::sign_sha256(fota_byte_span_t,
                                         const char *,
                                         fota_mutable_span_t,
                                         size_t &signature_length) {
    signature_length = 0U;
    return fota_error_t::not_supported;
}
} // namespace fota

#endif
