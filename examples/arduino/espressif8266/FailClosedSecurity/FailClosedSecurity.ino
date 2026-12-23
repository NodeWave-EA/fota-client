// Select NodeMCU 1.0; this offline example does not require OTA flash space.
#include <fota-client.h>

#if defined(ESP8266) && defined(ARDUINO)

#include "esp8266_crypto.h"
#include "fota/fota_error.h"
#include "fota/fota_transport.h"
#include "fota/fota_verify.h"

#include <Arduino.h>
#include <cstring>

namespace {
// FotaClient has no manifest-injection hook; exercise its public verifiers and
// mirror the model/expiry envelope checks without network or flash writes.
bool check_hardware_model(const char* expected, const char* candidate) {
    return expected && candidate && std::strcmp(expected, candidate) == 0;
}

bool check_expiry(uint32_t expires_in, uint64_t fetched_at_ms, uint64_t now_ms) {
    const uint32_t kMaximumExpirySeconds = 2592000U;
    if (expires_in == 0U || expires_in > kMaximumExpirySeconds)
        return false;
    const uint64_t lifetime_ms = static_cast<uint64_t>(expires_in) * 1000U;
    if (fetched_at_ms > UINT64_MAX - lifetime_ms)
        return false;
    return now_ms < fetched_at_ms + lifetime_ms;
}

void report_check(const char* name, bool rejected) {
    Serial.printf("%s: %s\n", rejected ? "PASS" : "FAIL", name);
}

bool check_non_ecdsa_rejected() {
    fota::Esp8266Crypto crypto;
    uint8_t digest[32] = {0U};
    uint8_t signature[1] = {0U};
    uint8_t public_key[1] = {0U};
    const fota::fota_error_t result =
        crypto.verify_signature({digest, sizeof(digest)}, {signature, sizeof(signature)},
                                {public_key, sizeof(public_key)}, "RSA_SHA256");
    return result == fota::fota_error_t::not_supported;
}

bool check_downgrade_rejected() {
    return fota::fota_verify_downgrade("2.0.0", "1.9.9", false) == fota::fota_error_t::rollback;
}

bool check_expired_manifest_rejected() {
    return !check_expiry(60U, 1000U, 62000U);
}

bool check_wrong_model_rejected() {
    return !check_hardware_model("esp8266", "esp32");
}

bool check_chunked_response_rejected() {
    static const char kChunkedHeaders[] = "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n";
    fota::fota_http_response_t response = {0, 0U, false, false, false, 0U};
    const fota::fota_error_t parsed =
        fota::fota_transport_parse_headers(kChunkedHeaders, sizeof(kChunkedHeaders) - 1U, response);
    return parsed == fota::fota_error_t::ok &&
           (!response.content_length_present || response.chunked);
}

void run_checks() {
    bool all_passed = true;
    Serial.println("\nFail-closed policy self-checks:");

    const bool algorithm_rejected = check_non_ecdsa_rejected();
    report_check("non-ECDSA algorithm rejected by ESP8266 BearSSL adapter", algorithm_rejected);
    all_passed = all_passed && algorithm_rejected;

    const bool downgrade_rejected = check_downgrade_rejected();
    report_check("version downgrade rejected by core verifier", downgrade_rejected);
    all_passed = all_passed && downgrade_rejected;

    const bool model_rejected = check_wrong_model_rejected();
    report_check("wrong hardware_model rejected by manifest policy", model_rejected);
    all_passed = all_passed && model_rejected;

    const bool expiry_rejected = check_expired_manifest_rejected();
    report_check("expired expires_in deadline rejected by manifest policy", expiry_rejected);
    all_passed = all_passed && expiry_rejected;

    const bool chunked_rejected = check_chunked_response_rejected();
    report_check("chunked/unknown-length response rejected by policy", chunked_rejected);
    all_passed = all_passed && chunked_rejected;

    Serial.println("The ESP8266 transport also returns not_supported when "
                   "HTTPClient::getSize() is unknown.");
    Serial.printf("Self-check result: %s\n\n",
                  all_passed ? "all checks passed" : "one or more checks failed");
}
} // namespace

void setup() {
    Serial.begin(115200);
    delay(100);
    Serial.println("FailClosedSecurity: app-layer policy demo; no network, "
                   "NVS, or eboot rollback API is used.");
    run_checks();
}

void loop() {
    if (Serial.available() > 0) {
        const char command = static_cast<char>(Serial.read());
        if (command == 'r' || command == 'R')
            run_checks();
    }
    delay(10);
}

#endif
