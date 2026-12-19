#if defined(ESP32) && defined(ARDUINO)

#include <Arduino.h>
#include <cstring>

#include "fota/fota_auth.h"
#include "fota/fota_verify.h"

static bool accepts_ecdsa_only(const char *algorithm) {
    return algorithm &&
           std::strcmp(algorithm, "ECDSA_P256") == 0;
}

static bool accepts_hardware_and_expiry(const char *hardware_model,
                                        const char *expected_model,
                                        uint32_t expires_in,
                                        uint64_t received_at_ms,
                                        uint64_t now_ms) {
    if (!hardware_model || !expected_model ||
        std::strcmp(hardware_model, expected_model) != 0 ||
        expires_in == 0U || expires_in > 2592000U ||
        expires_in > (UINT64_MAX - received_at_ms) / 1000U) {
        return false;
    }
    return now_ms < received_at_ms +
        static_cast<uint64_t>(expires_in) * 1000U;
}

static void run_rejection_demos() {
    fota::fota_signing_trust_t trust = {};
    std::strncpy(trust.key_id, "demo-key", sizeof(trust.key_id) - 1U);
    std::strncpy(trust.algorithm, "ECDSA_P256",
                 sizeof(trust.algorithm) - 1U);
    const fota::fota_error_t wrong_algorithm =
        fota::fota_auth_validate_signing_key(
            trust, "demo-key", "RSA_SHA256");
    Serial.printf("Non-ECDSA_P256 pin: %s\n",
                  (!accepts_ecdsa_only("RSA_SHA256") &&
                   wrong_algorithm != fota::fota_error_t::ok)
                      ? "rejected" : "UNEXPECTED ACCEPT");

    const fota::fota_error_t downgrade =
        fota::fota_verify_downgrade("2.0.0", "1.9.9", false);
    Serial.printf("Version downgrade: %s\n",
                  downgrade == fota::fota_error_t::rollback
                      ? "rejected" : "UNEXPECTED ACCEPT");

    const uint64_t now_ms = 10000U;
    const bool wrong_hardware = accepts_hardware_and_expiry(
        "esp32", "esp32-s3", 60U, now_ms, now_ms);
    const bool expired_manifest = accepts_hardware_and_expiry(
        "esp32-s3", "esp32-s3", 1U, now_ms - 2000U, now_ms);
    Serial.printf("Wrong hardware_model: %s\n",
                  !wrong_hardware ? "rejected" : "UNEXPECTED ACCEPT");
    Serial.printf("Expired expires_in: %s\n",
                  !expired_manifest ? "rejected" : "UNEXPECTED ACCEPT");
    Serial.println(
        "Hardware/expiry cases are example-side envelope gates; "
        "FotaClient also rejects mismatched hardware and expired manifests.");
}

void setup() {
    Serial.begin(115200);
    run_rejection_demos();
}

void loop() {}

#endif
