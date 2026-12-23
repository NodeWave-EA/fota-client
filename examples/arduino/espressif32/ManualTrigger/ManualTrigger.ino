// Select an ESP32 board with an OTA-capable partition scheme (for example, Minimal SPIFFS).
#include <fota-client.h>

#if defined(ESP32) && defined(ARDUINO)

#include "ExampleSupport.h"
#include "esp32_clock.h"
#include "esp32_crypto.h"
#include "esp32_device.h"
#include "esp32_logger.h"
#include "esp32_storage.h"
#include "esp32_system.h"
#include "esp32_transport.h"
#include "esp32_updater.h"

#include <Arduino.h>
#include <WiFi.h>

static fota::Esp32Transport transport;
static fota::Esp32Updater updater;
static fota::Esp32Storage storage;
static fota::Esp32Crypto crypto;
static fota::Esp32Device device;
static fota::Esp32System system_adapter;
static fota::Esp32Clock clock_adapter;
static fota::Esp32Logger logger;
static fota::fota_config_t config = fota::fota_config_defaults();

static fota::FotaClient& client() {
    static fota::fota_pinned_signing_key_t trust = {};
    static const bool trust_loaded = fota_example::load_signing_trust(trust);
    (void)trust_loaded;
    static fota::FotaClient instance(fota::fota_dependencies_t{transport, updater, nullptr, crypto,
                                                               device, system_adapter,
                                                               clock_adapter, logger},
                                     config, trust, fota_example::kServerUrl,
                                     fota_example::kHardwareModel, fota_example::kCurrentVersion);
    return instance;
}

static bool check_running = false;
static fota::fota_state_t previous_state = fota::fota_state_t::idle;

void setup() {
    Serial.begin(115200);
    WiFi.mode(WIFI_STA);
    WiFi.begin();
    const fota::fota_error_t tls_result = transport.use_builtin_ca_bundle();
    if (tls_result != fota::fota_error_t::ok) {
        Serial.printf("TLS trust setup failed (%d).\n", static_cast<int>(tls_result));
        return;
    }
    fota::fota_pinned_signing_key_t trust = {};
    if (!fota_example::load_signing_trust(trust)) {
        Serial.println("Provision signing trust in fota_sec before OTA.");
    }
    Serial.println("Send 'c' to start one FOTA check.");
}

void loop() {
    while (Serial.available() > 0) {
        const char command = static_cast<char>(Serial.read());
        if (command != 'c' && command != 'C')
            continue;
        if (check_running) {
            Serial.println("A check is already running.");
        } else if (WiFi.status() != WL_CONNECTED) {
            Serial.println("Wi-Fi is not connected; check not started.");
        } else {
            const fota::fota_error_t result = client().begin();
            if (result != fota::fota_error_t::ok) {
                Serial.printf("FOTA begin failed (%d).\n", static_cast<int>(result));
            } else {
                check_running = true;
                previous_state = fota::fota_state_t::idle;
                Serial.println("FOTA check started.");
            }
        }
    }

    if (!check_running)
        return;
    const fota::fota_error_t result = client().tick();
    const fota::fota_state_t current = client().state();
    if (current != previous_state) {
        Serial.printf("State: %s\n", fota_example::state_name(current));
        previous_state = current;
    }
    if (current == fota::fota_state_t::completed || current == fota::fota_state_t::failed ||
        current == fota::fota_state_t::cancelled) {
        Serial.printf("Check ended (%d).\n", static_cast<int>(result));
        check_running = false;
    }
}

#endif
