#if defined(ESP_PLATFORM) && !defined(ARDUINO)

#include <cstring>

#include <esp_log.h>

#include "fota/fota_auth.h"
#include "fota/fota_verify.h"

namespace {
const char kTag[] = "fota_security_demo";

bool accepts_ecdsa_only(const char *algorithm) {
    return algorithm && std::strcmp(algorithm, "ECDSA_P256") == 0;
}

bool accepts_hardware_and_expiry(const char *hardware_model,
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

void report_check(const char *name, bool rejected) {
    ESP_LOGI(kTag, "%s: %s", name,
             rejected ? "rejected (fail-closed)" : "UNEXPECTED ACCEPT");
}
} // namespace

extern "C" void app_main(void) {
    fota::fota_signing_trust_t trusted = {};
    std::strncpy(trusted.key_id, "demo-key", sizeof(trusted.key_id) - 1U);
    std::strncpy(trusted.algorithm, "ECDSA_P256",
                 sizeof(trusted.algorithm) - 1U);
    const fota::fota_error_t algorithm_result =
        fota::fota_auth_validate_signing_key(
            trusted, "demo-key", "RSA_SHA256");
    report_check("Non-ECDSA_P256 signature pin",
                 !accepts_ecdsa_only("RSA_SHA256") &&
                 algorithm_result != fota::fota_error_t::ok);

    const fota::fota_error_t downgrade =
        fota::fota_verify_downgrade("2.0.0", "1.9.9", false);
    report_check("Version downgrade",
                 downgrade == fota::fota_error_t::rollback);

    const uint64_t now_ms = 10000U;
    report_check("Wrong hardware_model",
                 !accepts_hardware_and_expiry(
                     "esp32", "esp32-s3", 60U, now_ms, now_ms));
    report_check("Expired expires_in",
                 !accepts_hardware_and_expiry(
                     "esp32-s3", "esp32-s3", 1U, now_ms - 2000U, now_ms));
    ESP_LOGI(kTag,
             "Hardware/expiry examples are app-layer envelope checks; "
             "FotaClient independently enforces both during manifest handling.");
}

#endif
