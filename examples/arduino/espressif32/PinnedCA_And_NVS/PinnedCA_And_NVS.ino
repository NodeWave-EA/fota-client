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

void setup() {
    Serial.begin(115200);
    char ca_pem[2048] = {};
    if (!fota_example::load_root_ca(ca_pem, sizeof(ca_pem))) {
        Serial.println("Missing fota_tls/root_ca; TLS remains unconfigured.");
        return;
    }
    const fota::fota_error_t tls_result = transport.set_ca_pem(ca_pem);
    if (tls_result != fota::fota_error_t::ok) {
        Serial.printf("Pinned CA rejected (%d).\n", static_cast<int>(tls_result));
        return;
    }

    char device_id[64] = {};
    char hardware[64] = {};
    char version[32] = {};
    const bool identity_loaded =
        device.get_device_id(device_id, sizeof(device_id)) == fota::fota_error_t::ok &&
        device.get_hardware_model(hardware, sizeof(hardware)) == fota::fota_error_t::ok &&
        device.get_current_version(version, sizeof(version)) == fota::fota_error_t::ok;
    fota::fota_pinned_signing_key_t trust = {};
    const bool trust_loaded = fota_example::load_signing_trust(trust);
    if (!identity_loaded || !trust_loaded) {
        Serial.println("Provision fota_sec identity and signing trust first.");
        return;
    }
    Serial.printf("Loaded identity %s (%s, %s); key ID %s.\n", device_id, hardware, version,
                  trust.key_id);

    WiFi.mode(WIFI_STA);
    WiFi.begin();
    const fota::fota_error_t result = client().begin();
    if (result != fota::fota_error_t::ok) {
        Serial.printf("FOTA begin failed (%d).\n", static_cast<int>(result));
    }
}

void loop() {
    if (WiFi.status() == WL_CONNECTED) {
        const fota::fota_error_t result = client().tick();
        if (result != fota::fota_error_t::ok && result != fota::fota_error_t::no_update) {
            Serial.printf("FOTA returned (%d).\n", static_cast<int>(result));
        }
    }
}

#endif
