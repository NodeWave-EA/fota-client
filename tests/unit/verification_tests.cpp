#include "fota/fota_verify.h"
#include "fota/i_crypto.h"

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

class MockCrypto : public fota::ICrypto {
public:
    fota::fota_error_t verification_result;
    bool signature_was_called;

    MockCrypto()
        : verification_result(fota::fota_error_t::ok),
          signature_was_called(false) {}

    fota::fota_error_t hash_sha256_init() override { return fota::fota_error_t::ok; }
    fota::fota_error_t hash_sha256_update(fota::fota_byte_span_t) override {
        return fota::fota_error_t::ok;
    }
    fota::fota_error_t hash_sha256_finish(uint8_t digest[32]) override {
        std::memset(digest, 0x5a, 32U);
        return fota::fota_error_t::ok;
    }
    fota::fota_error_t verify_signature(fota::fota_byte_span_t,
                                        fota::fota_byte_span_t,
                                        fota::fota_byte_span_t,
                                        const char *) override {
        signature_was_called = true;
        return verification_result;
    }
    fota::fota_error_t sign_sha256(fota::fota_byte_span_t,
                                   const char *,
                                   fota::fota_mutable_span_t,
                                   size_t &signature_length) override {
        signature_length = 0U;
        return fota::fota_error_t::not_supported;
    }
};

void test_valid_hash_and_signature() {
    uint8_t digest[32];
    std::memset(digest, 0x5a, sizeof(digest));
    char hex[65];
    static const char digits[] = "0123456789abcdef";
    for (size_t i = 0; i < 32U; ++i) {
        hex[i * 2U] = digits[5];
        hex[i * 2U + 1U] = digits[10];
    }
    hex[64] = '\0';

    fota::fota_byte_span_t span = {digest, sizeof(digest)};
    expect(fota::fota_verify_sha256_hex(span, hex) == fota::fota_error_t::ok,
           "matching SHA-256 digest must verify");

    fota::fota_verification_manifest_t manifest = {{0}, {0}, {0}, {0}, {0}, 0U};
    std::memcpy(manifest.version, "2.0.0", 6U);
    std::memcpy(manifest.sha256_hex, hex, 65U);
    std::strcpy(manifest.signature_base64, "QUJDREVGR0hJSktMTU5PUFFSU1RVVldYWVo=");
    std::memcpy(manifest.signature_algorithm, "ECDSA_P256", 11U);
    std::memcpy(manifest.public_key_id, "firmware-key-1", 15U);
    manifest.image_size = 1024U;

    fota::fota_pinned_signing_key_t trust = {{0}, {0}, {0}};
    std::memcpy(trust.key_id, "firmware-key-1", 15U);
    std::memcpy(trust.algorithm, "ECDSA_P256", 11U);
    std::memcpy(trust.public_key_pem,
                "-----BEGIN PUBLIC KEY-----test", 31U);

    MockCrypto crypto;
    expect(fota::fota_verify_firmware(crypto, span, manifest, trust) ==
               fota::fota_error_t::ok,
           "valid hash and pinned signature must verify");
    expect(crypto.signature_was_called,
           "valid pinned signature must reach ICrypto");
}

void test_invalid_hash_and_signature() {
    uint8_t digest[32];
    std::memset(digest, 0x5a, sizeof(digest));
    fota::fota_byte_span_t span = {digest, sizeof(digest)};
    char bad_hash[65];
    for (size_t i = 0; i < 64U; ++i) bad_hash[i] = '0';
    bad_hash[64] = '\0';
    expect(fota::fota_verify_sha256_hex(span, bad_hash) ==
               fota::fota_error_t::hash_mismatch,
           "non-matching SHA-256 digest must fail");

    fota::fota_verification_manifest_t manifest = {{0}, {0}, {0}, {0}, {0}, 0U};
    std::memcpy(manifest.version, "2.0.0", 6U);
    for (size_t i = 0; i < 32U; ++i) {
        manifest.sha256_hex[i * 2U] = '5';
        manifest.sha256_hex[i * 2U + 1U] = 'a';
    }
    manifest.sha256_hex[64] = '\0';
    manifest.signature_base64[0] = '\0';
    std::memcpy(manifest.signature_algorithm, "ECDSA_P256", 11U);
    std::memcpy(manifest.public_key_id, "firmware-key-1", 15U);
    manifest.image_size = 1024U;

    fota::fota_pinned_signing_key_t trust = {{0}, {0}, {0}};
    std::memcpy(trust.key_id, "firmware-key-1", 15U);
    std::memcpy(trust.algorithm, "ECDSA_P256", 11U);
    std::memcpy(trust.public_key_pem,
                "-----BEGIN PUBLIC KEY-----test", 31U);

    MockCrypto crypto;
    expect(fota::fota_verify_firmware(crypto, span, manifest, trust) ==
               fota::fota_error_t::signature_invalid,
           "empty signature must be rejected");
    expect(!crypto.signature_was_called,
           "empty signature must not reach ICrypto");

    manifest.signature_base64[0] = 'A';
    manifest.signature_base64[1] = '\0';
    expect(fota::fota_verify_firmware(crypto, span, manifest, trust) ==
               fota::fota_error_t::signature_invalid,
           "malformed signature must be rejected");

    std::strcpy(manifest.signature_base64,
                "QUJDREVGR0hJSktMTU5PUFFSU1RVVldYWVo=");
    crypto.verification_result = fota::fota_error_t::signature_invalid;
    expect(fota::fota_verify_firmware(crypto, span, manifest, trust) ==
               fota::fota_error_t::signature_invalid,
           "invalid native signature must propagate");
}

void test_key_pin_and_downgrade() {
    fota::fota_verification_manifest_t manifest = {{0}, {0}, {0}, {0}, {0}, 0U};
    std::memcpy(manifest.version, "1.2.3", 6U);
    for (size_t i = 0; i < 32U; ++i) {
        manifest.sha256_hex[i * 2U] = '5';
        manifest.sha256_hex[i * 2U + 1U] = 'a';
    }
    manifest.sha256_hex[64] = '\0';
    std::strcpy(manifest.signature_base64,
                "QUJDREVGR0hJSktMTU5PUFFSU1RVVldYWVo=");
    std::memcpy(manifest.signature_algorithm, "ECDSA_P256", 11U);
    std::memcpy(manifest.public_key_id, "key-b", 6U);
    manifest.image_size = 1024U;

    fota::fota_pinned_signing_key_t trust = {{0}, {0}, {0}};
    std::memcpy(trust.key_id, "key-a", 6U);
    std::memcpy(trust.algorithm, "ECDSA_P256", 11U);
    std::memcpy(trust.public_key_pem, "public-key", 11U);

    uint8_t digest[32];
    std::memset(digest, 0x5a, sizeof(digest));
    MockCrypto crypto;
    expect(fota::fota_verify_firmware(
               crypto, {digest, sizeof(digest)}, manifest, trust) ==
               fota::fota_error_t::unauthorized,
           "unmatching signing key pin must be rejected");

    trust.key_id[0] = '\0';
    expect(fota::fota_verify_firmware(
               crypto, {digest, sizeof(digest)}, manifest, trust) ==
               fota::fota_error_t::signature_invalid,
           "missing pinned key must be rejected");

    expect(fota::fota_verify_downgrade("2.0.0", "1.9.9", false) ==
               fota::fota_error_t::rollback,
           "strict SemVer downgrade must be rejected");
    expect(fota::fota_verify_downgrade("1.2.3", "1.2.3", false) ==
               fota::fota_error_t::rollback,
           "same-version update must be rejected by default");
    expect(fota::fota_verify_downgrade("1.2.3", "2.0.0", false) ==
               fota::fota_error_t::ok,
               "newer strict SemVer must verify");
    expect(fota::fota_verify_downgrade("1.2.3", "v1.2.4", false) ==
               fota::fota_error_t::invalid_version,
           "malformed prefixed candidate must be rejected");
}
} // namespace

int main() {
    test_valid_hash_and_signature();
    test_invalid_hash_and_signature();
    test_key_pin_and_downgrade();
    if (failures != 0) return 1;
    std::printf("PASS: fota verification tests\n");
    return 0;
}
