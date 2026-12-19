#include "fota/fota_verify.h"

#include "fota/i_crypto.h"

#include <cstring>

namespace fota {
namespace {
bool hex_char(char value) {
    return (value >= '0' && value <= '9') || (value >= 'a' && value <= 'f') ||
           (value >= 'A' && value <= 'F');
}

bool valid_sha256_hex(const char* text) {
    if (!text)
        return false;
    if (std::strlen(text) != 64U)
        return false;
    for (size_t i = 0; i < 64U; ++i) {
        if (!hex_char(text[i]))
            return false;
    }
    return true;
}

bool valid_signature(const char* signature) {
    if (!signature || signature[0] == '\0')
        return false;
    size_t length = std::strlen(signature);
    if (length > 511U)
        return false;
    for (size_t i = 0; i < length; ++i) {
        const char value = signature[i];
        if (!((value >= 'A' && value <= 'Z') || (value >= 'a' && value <= 'z') ||
              (value >= '0' && value <= '9') || value == '+' || value == '/' || value == '_' ||
              value == '-' || value == '=')) {
            return false;
        }
    }
    return length >= 16U;
}

bool valid_algorithm(const char* algorithm) {
    return algorithm &&
           (std::strcmp(algorithm, "ECDSA_P256") == 0 ||
            std::strcmp(algorithm, "RSA_SHA256") == 0 || std::strcmp(algorithm, "ED25519") == 0);
}

bool base64_decode(const char* encoded, uint8_t* output, size_t output_size,
                   size_t& decoded_length) {
    if (!encoded || !output || output_size == 0U)
        return false;
    size_t encoded_length = std::strlen(encoded);
    if (encoded_length == 0U || (encoded_length & 3U) != 0U)
        return false;
    size_t in = 0;
    size_t out = 0;
    while (in < encoded_length) {
        if (encoded_length - in < 4U)
            return false;
        uint32_t value = 0;
        int padding = 0;
        for (int i = 0; i < 4; ++i) {
            const char c = encoded[in++];
            uint32_t part;
            if (c >= 'A' && c <= 'Z')
                part = static_cast<uint32_t>(c - 'A');
            else if (c >= 'a' && c <= 'z')
                part = static_cast<uint32_t>(c - 'a') + 26U;
            else if (c >= '0' && c <= '9')
                part = static_cast<uint32_t>(c - '0') + 52U;
            else if (c == '+')
                part = 62U;
            else if (c == '/')
                part = 63U;
            else if (c == '=') {
                ++padding;
                part = 0U;
            } else
                return false;
            value = (value << 6) | part;
        }
        if (padding > 2)
            return false;
        if (out >= output_size)
            return false;
        output[out++] = static_cast<uint8_t>((value >> 16) & 0xffU);
        if (padding == 0 || padding == 1) {
            if (out >= output_size)
                return false;
            output[out++] = static_cast<uint8_t>((value >> 8) & 0xffU);
        }
        if (padding == 0) {
            if (out >= output_size)
                return false;
            output[out++] = static_cast<uint8_t>(value & 0xffU);
        }
    }
    decoded_length = out;
    return true;
}

uint8_t hex_value(char value) {
    if (value >= '0' && value <= '9')
        return static_cast<uint8_t>(value - '0');
    if (value >= 'a' && value <= 'f')
        return static_cast<uint8_t>(value - 'a' + 10);
    return static_cast<uint8_t>(value - 'A' + 10);
}
} // namespace

fota_error_t fota_verify_downgrade(const char* current_version, const char* candidate_version,
                                   bool allow_same_version) {
    if (!current_version || !candidate_version)
        return fota_error_t::invalid_argument;

    fota_semver_t current = {0U, 0U, 0U};
    fota_semver_t candidate = {0U, 0U, 0U};
    const size_t current_length = std::strlen(current_version);
    const size_t candidate_length = std::strlen(candidate_version);
    if (fota_version_parse(current_version, current_length, current) != fota_error_t::ok ||
        fota_version_parse(candidate_version, candidate_length, candidate) != fota_error_t::ok) {
        return fota_error_t::invalid_version;
    }

    const int comparison = fota_version_compare(candidate, current);
    if (comparison > 0)
        return fota_error_t::ok;
    if (comparison == 0 && allow_same_version)
        return fota_error_t::ok;
    return fota_error_t::rollback;
}

fota_error_t fota_verify_manifest(const fota_verification_manifest_t& manifest,
                                  const char* current_version, uint32_t max_image_size) {
    if (!current_version)
        return fota_error_t::invalid_argument;
    if (manifest.image_size == 0U || manifest.image_size > max_image_size) {
        return fota_error_t::insufficient_capacity;
    }
    if (!valid_sha256_hex(manifest.sha256_hex))
        return fota_error_t::hash_mismatch;
    if (!valid_signature(manifest.signature_base64))
        return fota_error_t::signature_invalid;
    if (!valid_algorithm(manifest.signature_algorithm))
        return fota_error_t::not_supported;
    if (manifest.public_key_id[0] == '\0')
        return fota_error_t::unauthorized;
    return fota_verify_downgrade(current_version, manifest.version, false);
}

fota_error_t fota_verify_sha256_hex(fota_byte_span_t computed_digest,
                                    const char* expected_sha256_hex) {
    if (!computed_digest.data || computed_digest.length != 32U ||
        !valid_sha256_hex(expected_sha256_hex)) {
        return fota_error_t::hash_mismatch;
    }

    uint8_t expected[32];
    for (size_t i = 0; i < 32U; ++i) {
        expected[i] = static_cast<uint8_t>((hex_value(expected_sha256_hex[i * 2U]) << 4U) |
                                           hex_value(expected_sha256_hex[i * 2U + 1U]));
    }

    uint8_t difference = 0;
    for (size_t i = 0; i < 32U; ++i) {
        difference |= static_cast<uint8_t>(computed_digest.data[i] ^ expected[i]);
    }
    if (difference != 0U)
        return fota_error_t::hash_mismatch;
    return fota_error_t::ok;
}

fota_error_t fota_verify_firmware(ICrypto& crypto, fota_byte_span_t computed_digest,
                                  const fota_verification_manifest_t& manifest,
                                  const fota_pinned_signing_key_t& trusted_key) {
    fota_error_t hash_result = fota_verify_sha256_hex(computed_digest, manifest.sha256_hex);
    if (hash_result != fota_error_t::ok)
        return hash_result;

    if (!valid_signature(manifest.signature_base64) ||
        !valid_algorithm(manifest.signature_algorithm) || trusted_key.key_id[0] == '\0' ||
        trusted_key.public_key_pem[0] == '\0') {
        return fota_error_t::signature_invalid;
    }
    if (std::strcmp(trusted_key.key_id, manifest.public_key_id) != 0) {
        return fota_error_t::unauthorized;
    }
    if (std::strcmp(trusted_key.algorithm, manifest.signature_algorithm) != 0) {
        return fota_error_t::invalid_argument;
    }

    uint8_t signature[512];
    size_t signature_length = 0;
    if (!base64_decode(manifest.signature_base64, signature, sizeof(signature), signature_length)) {
        return fota_error_t::signature_invalid;
    }

    fota_byte_span_t public_key = {reinterpret_cast<const uint8_t*>(trusted_key.public_key_pem),
                                   std::strlen(trusted_key.public_key_pem)};
    fota_byte_span_t signature_span = {signature, signature_length};
    fota_error_t result = crypto.verify_signature(computed_digest, signature_span, public_key,
                                                  manifest.signature_algorithm);
    return result;
}
} // namespace fota
