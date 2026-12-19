#include "fota/fota_auth.h"
#include "fota/i_crypto.h"
#include "fota/i_device.h"

#include <cstdio>
#include <cstring>

namespace {
int failures = 0;

void expect(bool condition, const char *message) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        ++failures;
    }
}

class MockDevice : public fota::IDevice {
public:
    bool uses_api_key;
    fota::fota_error_t mode_error;
    fota::fota_error_t credential_error;
    char credential[72];

    MockDevice()
        : uses_api_key(true),
          mode_error(fota::fota_error_t::ok),
          credential_error(fota::fota_error_t::ok) {
        credential[0] = '\0';
    }

    fota::fota_error_t get_device_id(char *out, size_t out_size) const override {
        if (!out || out_size < 12U) return fota::fota_error_t::invalid_argument;
        std::strcpy(out, "esp32-test");
        return fota::fota_error_t::ok;
    }
    fota::fota_error_t get_hardware_model(char *out, size_t out_size) const override {
        if (!out || out_size < 6U) return fota::fota_error_t::invalid_argument;
        std::strcpy(out, "ESP32");
        return fota::fota_error_t::ok;
    }
    fota::fota_error_t get_current_version(char *out, size_t out_size) const override {
        if (!out || out_size < 6U) return fota::fota_error_t::invalid_argument;
        std::strcpy(out, "1.0.0");
        return fota::fota_error_t::ok;
    }
    fota::fota_error_t get_auth_credential(fota::fota_mutable_span_t out) const override {
        if (credential_error != fota::fota_error_t::ok) return credential_error;
        if (!out.data || out.length < std::strlen(credential) + 1U) {
            return fota::fota_error_t::invalid_argument;
        }
        std::memcpy(out.data, credential, std::strlen(credential) + 1U);
        return fota::fota_error_t::ok;
    }
    fota::fota_error_t get_auth_mode(bool &uses_api_key_out) const override {
        if (mode_error != fota::fota_error_t::ok) return mode_error;
        uses_api_key_out = uses_api_key;
        return fota::fota_error_t::ok;
    }
    fota::fota_error_t get_trust_anchor(fota::fota_mutable_span_t) const override {
        return fota::fota_error_t::not_supported;
    }
};

class MockCrypto : public fota::ICrypto {
public:
    fota::fota_error_t sign_error;
    MockCrypto() : sign_error(fota::fota_error_t::ok) {}

    fota::fota_error_t hash_sha256_init() override { return fota::fota_error_t::not_supported; }
    fota::fota_error_t hash_sha256_update(fota::fota_byte_span_t) override {
        return fota::fota_error_t::not_supported;
    }
    fota::fota_error_t hash_sha256_finish(uint8_t[32]) override {
        return fota::fota_error_t::not_supported;
    }
    fota::fota_error_t verify_signature(fota::fota_byte_span_t,
                                        fota::fota_byte_span_t,
                                        fota::fota_byte_span_t,
                                        const char *) override {
        return fota::fota_error_t::not_supported;
    }
    fota::fota_error_t sign_sha256(fota::fota_byte_span_t,
                                   const char *,
                                   fota::fota_mutable_span_t out,
                                   size_t &signature_length) override {
        if (sign_error != fota::fota_error_t::ok) return sign_error;
        if (!out.data || out.length < 64U) return fota::fota_error_t::invalid_argument;
        std::memset(out.data, 0xa5, 64U);
        signature_length = 64U;
        return fota::fota_error_t::ok;
    }
};

void test_auth_request() {
    fota::fota_auth_request_t request = {{0}, {0}};
    std::memcpy(request.device_id, "esp32-test", 10U);
    std::memset(request.device_secret, 'a', 64U);

    char body[256];
    expect(fota::fota_auth_build_request(request, body, sizeof(body)) ==
               fota::fota_error_t::ok,
           "valid auth request must be built");
    expect(std::strstr(body, "\"device_id\":\"esp32-test\"") != nullptr,
           "auth request must contain device_id");
    expect(std::strstr(body, "\"device_secret\":\"") != nullptr,
           "auth request must contain device_secret");

    std::memset(request.device_secret, 'g', 64U);
    expect(fota::fota_auth_build_request(request, body, sizeof(body)) ==
               fota::fota_error_t::invalid_argument,
           "non-hex device secret must be rejected");

    std::memset(request.device_secret, 'a', 63U);
    request.device_secret[63] = '\0';
    expect(fota::fota_auth_build_request(request, body, sizeof(body)) ==
               fota::fota_error_t::invalid_argument,
           "short device secret must be rejected");

    std::memcpy(request.device_id, "bad\"id", 6U);
    std::memset(request.device_secret, 'a', 64U);
    expect(fota::fota_auth_build_request(request, body, sizeof(body)) ==
               fota::fota_error_t::invalid_argument,
           "JSON-control characters in device ID must be rejected");
}

void test_auth_response() {
    fota::fota_auth_response_t response = {{0}, {0}, 0U};
    const char *valid =
        "{\"token\":\"eyJ.test\",\"token_type\":\"Bearer\",\"expires_in\":2592000}";
    expect(fota::fota_auth_parse_response(valid, response) ==
               fota::fota_error_t::ok,
           "valid auth response must parse");
    expect(std::strcmp(response.token_type, "Bearer") == 0 &&
               response.expires_in == 2592000U,
           "parsed token type and expiry must be preserved");

    expect(fota::fota_auth_parse_response(
               "{\"token\":\"x\",\"token_type\":\"Basic\",\"expires_in\":100}",
               response) == fota::fota_error_t::unauthorized,
           "wrong token type must be rejected");
    expect(fota::fota_auth_parse_response(
               "{\"token\":\"x\",\"token_type\":\"Bearer\",\"expires_in\":0}",
               response) == fota::fota_error_t::manifest,
           "zero expiry must be rejected");
    expect(fota::fota_auth_parse_response(
               "{\"token\":\"x\",\"expires_in\":100}", response) ==
               fota::fota_error_t::manifest,
           "missing token type must be rejected");
}

void test_auth_header_and_errors() {
    MockDevice device;
    char key[72];
    std::memcpy(key, "fota_d_", 7U);
    std::memset(key + 7, 'a', 64U);
    key[71] = '\0';
    std::memcpy(device.credential, key, 72U);

    char header[96];
    expect(fota::fota_auth_resolve_header(device, header, sizeof(header)) ==
               fota::fota_error_t::ok,
           "API key must resolve to Bearer header");
    expect(std::strncmp(header, "Bearer fota_d_", 14U) == 0,
           "authorization header must preserve Bearer scheme");

    device.credential_error = fota::fota_error_t::storage;
    expect(fota::fota_auth_resolve_header(device, header, sizeof(header)) ==
               fota::fota_error_t::storage,
           "credential storage errors must propagate");

    device.credential_error = fota::fota_error_t::ok;
    device.mode_error = fota::fota_error_t::transport;
    expect(fota::fota_auth_resolve_header(device, header, sizeof(header)) ==
               fota::fota_error_t::transport,
           "mode errors must propagate");

    MockCrypto crypto;
    uint8_t digest[32] = {0};
    uint8_t signature[64];
    size_t signature_length = 0;
    fota::fota_byte_span_t digest_span = {digest, sizeof(digest)};
    fota::fota_mutable_span_t signature_span = {signature, sizeof(signature)};
    expect(crypto.sign_sha256(digest_span, "device-key", signature_span,
                              signature_length) == fota::fota_error_t::ok &&
               signature_length == 64U,
           "mock crypto signing must return typed success");
    crypto.sign_error = fota::fota_error_t::crypto;
    expect(crypto.sign_sha256(digest_span, "device-key", signature_span,
                              signature_length) == fota::fota_error_t::crypto,
           "crypto signing errors must propagate");
}

void test_signing_key_trust() {
    fota::fota_signing_trust_t trust = {{0}, {0}};
    std::memcpy(trust.key_id, "firmware-key-1", 15U);
    std::memcpy(trust.algorithm, "ECDSA_P256", 11U);

    expect(fota::fota_auth_validate_signing_key(trust, "firmware-key-1",
                                                "ECDSA_P256") ==
               fota::fota_error_t::ok,
           "matching pinned signing key must validate");
    expect(fota::fota_auth_validate_signing_key(trust, "other-key",
                                                "ECDSA_P256") ==
               fota::fota_error_t::signature_invalid,
           "mismatched fetched signing key must be rejected");

    fota::fota_signing_trust_t unpinned = {{0}, {0}};
    expect(fota::fota_auth_validate_signing_key(unpinned, "firmware-key-1",
                                                "ECDSA_P256") ==
               fota::fota_error_t::unauthorized,
           "auto-fetch without a pinned trust anchor must be rejected");
}
} // namespace

int main() {
    test_auth_request();
    test_auth_response();
    test_auth_header_and_errors();
    test_signing_key_trust();
    if (failures != 0) return 1;
    std::printf("PASS: fota auth tests\n");
    return 0;
}
