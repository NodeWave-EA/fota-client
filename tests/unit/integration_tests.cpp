#include "fota/fota_client.h"
#include "fota/i_clock.h"
#include "fota/i_crypto.h"
#include "fota/i_device.h"
#include "fota/i_logger.h"
#include "fota/i_storage.h"
#include "fota/i_system.h"
#include "fota/i_transport.h"
#include "fota/i_updater.h"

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

bool make_manifest(char *out, size_t out_size,
                   const char *hardware_model,
                   const char *file_size,
                   const char *hash_algorithm,
                   const char *expires_in,
                   const char *check_interval_field,
                   bool update_available = true) {
    char hash[65];
    for (size_t i = 0; i < 32U; ++i) {
        hash[i * 2U] = '5';
        hash[i * 2U + 1U] = 'a';
    }
    hash[64] = '\0';
    const int length = std::snprintf(
        out, out_size,
        "{\"update_available\":%s,\"firmware_id\":\"fw-1\","
        "\"version\":\"2.0.0\",\"hardware_model\":\"%s\","
        "\"hash\":\"%s\",\"hash_algorithm\":\"%s\","
        "\"signature\":\"QUJDREVGR0hJSktMTU5PUFFSU1RVVldYWVo=\","
        "\"signature_algorithm\":\"ECDSA_P256\","
        "\"public_key_id\":\"firmware-key-1\","
        "\"download_url\":\"https://example.com/firmware.bin\","
        "\"file_size\":%s,\"expires_in\":%s%s}",
        update_available ? "true" : "false", hardware_model, hash,
        hash_algorithm, file_size, expires_in,
        check_interval_field ? check_interval_field : "");
    return length >= 0 && static_cast<size_t>(length) < out_size;
}

class MockTransport : public fota::ITransport {
public:
    bool download;
    bool check;
    fota::fota_error_t open_result;
    fota::fota_error_t read_result;
    int32_t status;
    size_t download_remaining;
    char check_response[2048];

    MockTransport()
        : download(false), check(false),
          open_result(fota::fota_error_t::ok),
          read_result(fota::fota_error_t::ok),
          status(200), download_remaining(1024U), check_response{0} {
        (void)make_manifest(check_response, sizeof(check_response),
                            "esp32dev", "1024", "sha256", "300",
                            ",\"check_interval_seconds\":30");
    }

    fota::fota_error_t open(const char *, const char *url,
                            fota::fota_byte_span_t,
                            uint32_t,
                            int32_t &status_out) override {
        if (open_result != fota::fota_error_t::ok) return open_result;
        download = std::strstr(url, "/firmware.bin") != nullptr;
        check = std::strstr(url, "/ota/check") != nullptr;
        status_out = download ? 206 : status;
        return fota::fota_error_t::ok;
    }

    fota::fota_error_t read(fota::fota_mutable_span_t out,
                            size_t &bytes_read) override {
        if (read_result != fota::fota_error_t::ok) return read_result;
        if (check) {
            const size_t length = std::strlen(check_response);
            if (length > out.length) return fota::fota_error_t::invalid_argument;
            std::memcpy(out.data, check_response, length);
            bytes_read = length;
            check = false;
            return fota::fota_error_t::ok;
        }
        if (download) {
            const size_t length =
                download_remaining < out.length
                    ? download_remaining
                    : out.length;
            if (length == 0U) {
                bytes_read = 0U;
                return fota::fota_error_t::timeout;
            }
            std::memset(out.data, 0x33, length);
            download_remaining -= length;
            bytes_read = length;
            return fota::fota_error_t::ok;
        }
        bytes_read = 0U;
        return fota::fota_error_t::ok;
    }

    fota::fota_error_t close() override {
        download = false;
        check = false;
        return fota::fota_error_t::ok;
    }
    bool tls_verification_configured() const override { return true; }
};

class MockUpdater : public fota::IUpdater {
public:
    bool began, finalized, activated, aborted, confirmed;
    size_t written;
    size_t size;

    MockUpdater()
        : began(false), finalized(false), activated(false),
          aborted(false), confirmed(false), written(0U), size(0U) {}

    fota::fota_error_t check_capacity(size_t image_size) override {
        size = image_size;
        return image_size <= 4096U
                   ? fota::fota_error_t::ok
                   : fota::fota_error_t::insufficient_capacity;
    }
    fota::fota_error_t begin(size_t image_size) override {
        began = true;
        size = image_size;
        return fota::fota_error_t::ok;
    }
    fota::fota_error_t write(fota::fota_byte_span_t data,
                             size_t &count) override {
        count = data.length;
        written += count;
        return fota::fota_error_t::ok;
    }
    fota::fota_error_t finalize() override {
        finalized = true;
        return fota::fota_error_t::ok;
    }
    fota::fota_error_t activate() override {
        activated = true;
        return fota::fota_error_t::ok;
    }
    fota::fota_error_t abort() override {
        aborted = true;
        return fota::fota_error_t::ok;
    }
    fota::fota_error_t confirm_healthy() override {
        confirmed = true;
        return fota::fota_error_t::ok;
    }
    fota::fota_error_t reject_and_rollback() override {
        aborted = true;
        return fota::fota_error_t::rollback;
    }
};

class MockCrypto : public fota::ICrypto {
public:
    fota::fota_error_t signature_result;
    MockCrypto()
        : signature_result(fota::fota_error_t::ok) {}

    fota::fota_error_t hash_sha256_init() override {
        return fota::fota_error_t::ok;
    }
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
        return signature_result;
    }
    fota::fota_error_t sign_sha256(fota::fota_byte_span_t,
                                   const char *,
                                   fota::fota_mutable_span_t,
                                   size_t &length) override {
        length = 0U;
        return fota::fota_error_t::not_supported;
    }
};

class MockDevice : public fota::IDevice {
public:
    fota::fota_error_t get_device_id(char *out, size_t out_size) const override {
        if (!out || out_size < 12U) return fota::fota_error_t::invalid_argument;
        std::strcpy(out, "esp32-test");
        return fota::fota_error_t::ok;
    }
    fota::fota_error_t get_hardware_model(char *out, size_t out_size) const override {
        if (!out || out_size < 10U) return fota::fota_error_t::invalid_argument;
        std::strcpy(out, "esp32dev");
        return fota::fota_error_t::ok;
    }
    fota::fota_error_t get_current_version(char *out, size_t out_size) const override {
        if (!out || out_size < 6U) return fota::fota_error_t::invalid_argument;
        std::strcpy(out, "1.0.0");
        return fota::fota_error_t::ok;
    }
    fota::fota_error_t get_auth_credential(fota::fota_mutable_span_t out) const override {
        if (!out.data || out.length < 72U) return fota::fota_error_t::invalid_argument;
        char *key = reinterpret_cast<char *>(out.data);
        std::memcpy(key, "fota_d_", 7U);
        std::memset(key + 7U, 'a', 64U);
        key[71] = '\0';
        return fota::fota_error_t::ok;
    }
    fota::fota_error_t get_auth_mode(bool &uses_api_key) const override {
        uses_api_key = true;
        return fota::fota_error_t::ok;
    }
    fota::fota_error_t get_trust_anchor(fota::fota_mutable_span_t) const override {
        return fota::fota_error_t::not_supported;
    }
};

class MockSystem : public fota::ISystem {
public:
    bool fed, valid, invalid;
    MockSystem() : fed(false), valid(false), invalid(false) {}
    fota::fota_error_t get_free_memory(size_t &out) const override {
        out = 192U * 1024U;
        return fota::fota_error_t::ok;
    }
    fota::fota_error_t feed_watchdog() override {
        fed = true;
        return fota::fota_error_t::ok;
    }
    fota::fota_error_t reboot() override { return fota::fota_error_t::ok; }
    fota::fota_error_t mark_running_image_valid() override {
        valid = true;
        return fota::fota_error_t::ok;
    }
    fota::fota_error_t mark_running_image_invalid() override {
        invalid = true;
        return fota::fota_error_t::rollback;
    }
    uint32_t get_reset_reason() const override { return 3U; }
};

class MockClock : public fota::IClock {
public:
    uint64_t now;
    MockClock() : now(1000U) {}
    uint64_t now_ms() const override { return now; }
    fota::fota_error_t wall_time_seconds(uint64_t &out) const override {
        out = 1700000000U;
        return fota::fota_error_t::ok;
    }
};

class MockLogger : public fota::ILogger {
public:
    fota::fota_error_t log(fota::fota_log_level_t,
                           const char *,
                           const char *) override {
        return fota::fota_error_t::ok;
    }
};

fota::fota_error_t check_manifest(const char *hardware_model,
                                  const char *file_size,
                                  const char *hash_algorithm,
                                  const char *expires_in,
                                  const char *check_interval_field,
                                  uint64_t advance_after_fetch_ms,
                                  bool &updater_began) {
    MockTransport transport;
    (void)make_manifest(transport.check_response,
                        sizeof(transport.check_response),
                        hardware_model, file_size, hash_algorithm, expires_in,
                        check_interval_field);
    MockUpdater updater;
    MockCrypto crypto;
    MockDevice device;
    MockSystem system;
    MockClock clock;
    MockLogger logger;
    fota::fota_pinned_signing_key_t trust = {{0}, {0}, {0}};
    std::strcpy(trust.key_id, "firmware-key-1");
    std::strcpy(trust.algorithm, "ECDSA_P256");
    std::strcpy(trust.public_key_pem, "-----BEGIN PUBLIC KEY-----test");
    fota::FotaClient client(
        fota::fota_dependencies_t{
            transport, updater, nullptr, crypto, device, system, clock, logger
        },
        fota::fota_config_defaults(), trust,
        "https://example.com", "esp32dev", "1.0.0");
    if (client.begin() != fota::fota_error_t::ok) {
        return fota::fota_error_t::invalid_config;
    }
    (void)client.tick();
    (void)client.tick();
    (void)client.tick();
    (void)client.tick();
    fota::fota_error_t result = client.tick();
    if (result == fota::fota_error_t::ok &&
        advance_after_fetch_ms > 0U) {
        clock.now += advance_after_fetch_ms;
        result = client.tick();
    }
    updater_began = updater.began;
    return result;
}

void test_full_lifecycle() {
    MockTransport transport;
    MockUpdater updater;
    MockCrypto crypto;
    MockDevice device;
    MockSystem system;
    MockClock clock;
    MockLogger logger;
    fota::fota_pinned_signing_key_t trust = {{0}, {0}, {0}};
    std::strcpy(trust.key_id, "firmware-key-1");
    std::strcpy(trust.algorithm, "ECDSA_P256");
    std::strcpy(trust.public_key_pem, "-----BEGIN PUBLIC KEY-----test");

    fota::FotaClient client(
        fota::fota_dependencies_t{
            transport, updater, nullptr, crypto, device, system, clock, logger
        },
        fota::fota_config_defaults(),
        trust,
        "https://example.com",
        "esp32dev",
        "1.0.0");
    expect(client.begin() == fota::fota_error_t::ok,
           "integration client must begin");

    (void)client.tick();
    (void)client.tick();
    (void)client.tick();
    (void)client.tick();
    expect(client.tick() == fota::fota_error_t::ok &&
               client.state() == fota::fota_state_t::update_available,
           "client must reach update_available after OTA check");

    expect(client.tick() == fota::fota_error_t::ok &&
               client.state() == fota::fota_state_t::downloading &&
               updater.began,
           "client must begin download and OTA write");
    expect(client.tick() == fota::fota_error_t::ok &&
               updater.written == 1024U &&
               client.state() == fota::fota_state_t::verifying_firmware,
           "client must stream exact bounded chunks");
    expect(client.tick() == fota::fota_error_t::ok &&
               updater.finalized && updater.activated &&
               client.state() == fota::fota_state_t::boot_validation,
           "client must verify then finalize and activate");
    expect(client.tick() == fota::fota_error_t::ok &&
               updater.confirmed &&
               client.state() == fota::fota_state_t::completed,
           "client must mark valid and complete");
    (void)client.tick();
    clock.now = 30999U;
    expect(client.tick() == fota::fota_error_t::ok &&
               client.state() == fota::fota_state_t::idle,
           "server check interval must delay the next check until 30 seconds");
    clock.now = 31000U;
    expect(client.tick() == fota::fota_error_t::ok &&
               client.state() == fota::fota_state_t::initializing,
           "server check interval must trigger a check at 30 seconds");
}

void test_signature_abort_and_rollback() {
    MockTransport transport;
    MockUpdater updater;
    MockCrypto crypto;
    crypto.signature_result = fota::fota_error_t::signature_invalid;
    MockDevice device;
    MockSystem system;
    MockClock clock;
    MockLogger logger;
    fota::fota_pinned_signing_key_t trust = {{0}, {0}, {0}};
    std::strcpy(trust.key_id, "firmware-key-1");
    std::strcpy(trust.algorithm, "ECDSA_P256");
    std::strcpy(trust.public_key_pem, "-----BEGIN PUBLIC KEY-----test");
    fota::FotaClient client(
        fota::fota_dependencies_t{
            transport, updater, nullptr, crypto, device, system, clock, logger
        },
        fota::fota_config_defaults(), trust,
        "https://example.com", "esp32dev", "1.0.0");
    expect(client.begin() == fota::fota_error_t::ok,
           "failure lifecycle client must begin");
    (void)client.tick();
    (void)client.tick();
    (void)client.tick();
    (void)client.tick();
    (void)client.tick();
    expect(client.state() == fota::fota_state_t::update_available,
           "failure lifecycle must reach update_available");
    expect(client.tick() == fota::fota_error_t::ok &&
               client.state() == fota::fota_state_t::downloading,
           "failure lifecycle must begin download");
    (void)client.tick();
    expect(client.state() == fota::fota_state_t::verifying_firmware,
           "failure lifecycle download must reach verification");
    expect(client.tick() == fota::fota_error_t::signature_invalid &&
               updater.aborted &&
               !updater.activated &&
               client.state() == fota::fota_state_t::failed,
           "signature failure must abort without activation");
}

void test_manifest_field_validation() {
    bool updater_began = false;
    expect(check_manifest("esp32dev", "1024junk", "sha256", "300", nullptr,
                          0U, updater_began) ==
               fota::fota_error_t::manifest,
           "file_size with trailing non-digit data must fail");
    expect(check_manifest("esp32dev", "1024.0", "sha256", "300", nullptr,
                          0U, updater_began) ==
               fota::fota_error_t::manifest,
           "file_size with a fractional part must fail");
    expect(check_manifest("esp32dev", "01024", "sha256", "300", nullptr,
                          0U, updater_began) ==
               fota::fota_error_t::manifest,
           "file_size with a leading zero must fail strict JSON integer parsing");
    expect(check_manifest("esp32dev", "4294967296", "sha256", "300",
                          nullptr, 0U, updater_began) ==
               fota::fota_error_t::manifest,
           "file_size above uint32 range must fail");
    expect(check_manifest("esp32dev", "18446744073709551616", "sha256",
                          "300", nullptr, 0U, updater_began) ==
               fota::fota_error_t::manifest,
           "file_size above uint64 range must fail before arithmetic overflow");
    expect(check_manifest("esp32dev", "1024", "SHA256", "300", nullptr,
                          0U, updater_began) ==
               fota::fota_error_t::manifest,
           "unsupported hash_algorithm must fail closed");
    expect(check_manifest("ESP32-S3", "1024", "sha256", "300", nullptr,
                          0U, updater_began) ==
               fota::fota_error_t::manifest,
           "manifest hardware_model must exactly match device configuration");
    expect(check_manifest("esp32dev", "1024", "sha256", "1",
                          ",\"check_interval_seconds\":30", 1000U,
                          updater_began) == fota::fota_error_t::timeout &&
               !updater_began,
           "expired manifest must not begin downloading");
    expect(check_manifest("esp32dev", "1024", "sha256", "2592001", nullptr,
                          0U, updater_began) == fota::fota_error_t::manifest,
           "expires_in above 30 days must fail");
    expect(check_manifest("esp32dev", "1024", "sha256", "300",
                          ",\"check_interval_seconds\":4294968", 0U,
                          updater_began) == fota::fota_error_t::manifest,
           "check interval whose milliseconds overflow uint32 must fail");
}

void test_check_interval_default_fallback() {
    MockTransport transport;
    expect(make_manifest(transport.check_response,
                         sizeof(transport.check_response), "esp32dev", "1024",
                         "sha256", "300", nullptr, false),
           "fallback interval manifest must fit its test buffer");
    MockUpdater updater;
    MockCrypto crypto;
    MockDevice device;
    MockSystem system;
    MockClock clock;
    MockLogger logger;
    fota::fota_pinned_signing_key_t trust = {{0}, {0}, {0}};
    std::strcpy(trust.key_id, "firmware-key-1");
    std::strcpy(trust.algorithm, "ECDSA_P256");
    std::strcpy(trust.public_key_pem, "-----BEGIN PUBLIC KEY-----test");
    fota::FotaClient client(
        fota::fota_dependencies_t{
            transport, updater, nullptr, crypto, device, system, clock, logger
        },
        fota::fota_config_defaults(), trust,
        "https://example.com", "esp32dev", "1.0.0");
    expect(client.begin() == fota::fota_error_t::ok,
           "fallback interval client must begin");
    (void)client.tick();
    (void)client.tick();
    (void)client.tick();
    (void)client.tick();
    expect(client.tick() == fota::fota_error_t::no_update &&
               client.state() == fota::fota_state_t::completed,
           "no-update manifest without interval must parse");
    (void)client.tick();
    clock.now = 3600999U;
    expect(client.tick() == fota::fota_error_t::ok &&
               client.state() == fota::fota_state_t::idle,
           "omitted interval must use the configured default");
    clock.now = 3601000U;
    expect(client.tick() == fota::fota_error_t::ok &&
               client.state() == fota::fota_state_t::initializing,
           "configured default interval must eventually trigger a check");
}
} // namespace

int main() {
    test_full_lifecycle();
    test_signature_abort_and_rollback();
    test_manifest_field_validation();
    test_check_interval_default_fallback();
    if (failures != 0) return 1;
    std::printf("PASS: fota integration tests\n");
    return 0;
}
