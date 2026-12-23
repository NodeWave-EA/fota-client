// Select NodeMCU 1.0 and a 4 MB flash layout that provides OTA space.
#include <fota-client.h>

#if defined(ESP8266) && defined(ARDUINO)

#include "esp8266_fota_client.h"

#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <time.h>

namespace {
const char kServerUrl[] = "https://fota.example.invalid";
const char kHardwareModel[] = "esp8266";
const char kCurrentVersion[] = "1.0.0";
const char kPublicKeyId[] = "";
const char kSignatureAlgorithm[] = "ECDSA_P256";
const char kPublicKeyPem[] = "";
const char kCaPem[] = "";
const char kAuthCredential[] = "";

fota::Esp8266FotaClient client(kServerUrl, kHardwareModel, kCurrentVersion, kPublicKeyId,
                               kSignatureAlgorithm, kPublicKeyPem, kCaPem, kAuthCredential, true,
                               false);

bool update_active = false;
fota::fota_state_t previous_state = fota::fota_state_t::idle;

bool clock_is_synchronized() {
    return time(nullptr) >= 1700000000;
}

void log_heap(const char* phase) {
    Serial.printf("[%s] free heap=%u B, max free block=%u B\n", phase, ESP.getFreeHeap(),
                  ESP.getMaxFreeBlockSize());
}

bool opens_https_connection(fota::fota_state_t state) {
    return state == fota::fota_state_t::checking_update ||
           state == fota::fota_state_t::update_available;
}

void start_manual_check() {
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("FOTA check refused: Wi-Fi is not connected.");
        return;
    }
    if (!clock_is_synchronized()) {
        Serial.println("FOTA check refused: waiting for SNTP time.");
        return;
    }
    const fota::fota_error_t result = client.begin();
    if (result != fota::fota_error_t::ok) {
        Serial.printf("FotaClient::begin failed: %d. Configure the CA, "
                      "signing key, and credential first.\n",
                      static_cast<int>(result));
        return;
    }
    previous_state = fota::fota_state_t::idle;
    update_active = true;
    Serial.println("Manual FOTA check started.");
}

void service_serial() {
    while (Serial.available() > 0) {
        const char command = static_cast<char>(Serial.read());
        if (command == 'c' || command == 'C') {
            if (!update_active)
                start_manual_check();
        } else if (command == '?') {
            Serial.println("Send 'c' to start one FOTA check.");
        }
    }
}

void service_fota() {
    if (!update_active || WiFi.status() != WL_CONNECTED || !clock_is_synchronized()) {
        return;
    }

    const fota::fota_state_t state = client.state();
    if (state == fota::fota_state_t::boot_validation) {
        Serial.println("eBoot swap is armed; rebooting. ESP8266 has no "
                       "post-boot health-confirmation API.");
        log_heap("before eBoot restart");
        delay(100);
        ESP.restart();
        return;
    }
    if (state != previous_state) {
        Serial.printf("FOTA state: %u\n", static_cast<unsigned>(state));
        previous_state = state;
    }
    const bool may_open_https = opens_https_connection(state);
    if (may_open_https) {
        log_heap("before synchronous BearSSL HTTPS request");
        Serial.println("BearSSL handshake runs inside this synchronous tick; "
                       "the sketch has no safe mid-handshake hook.");
    }

    const fota::fota_error_t result = client.tick();

    if (may_open_https)
        log_heap("after synchronous BearSSL HTTPS request");
    if (result != fota::fota_error_t::ok && result != fota::fota_error_t::no_update) {
        Serial.printf("FOTA tick failed: %d\n", static_cast<int>(result));
    }

    const fota::fota_state_t next_state = client.state();
    if (next_state == fota::fota_state_t::completed || next_state == fota::fota_state_t::failed ||
        next_state == fota::fota_state_t::cancelled) {
        log_heap("after FOTA operation");
        Serial.printf("FOTA operation ended in state %u (error %d).\n",
                      static_cast<unsigned>(next_state), static_cast<int>(client.last_error()));
        update_active = false;
        previous_state = next_state;
    }
}
} // namespace

void setup() {
    Serial.begin(115200);
    WiFi.mode(WIFI_STA);
    WiFi.begin();
    configTime(0, 0, "pool.ntp.org", "time.nist.gov");
    Serial.println("ManualTrigger: connect Wi-Fi, provision CA/key/credential, "
                   "then send 'c'.");
    Serial.println("ESP8266 eboot is single-slot; no rollback confirmation "
                   "or NVS provisioning is available.");
}

void loop() {
    service_serial();
    service_fota();
    delay(10);
}

#endif
