// Select an ESP32 board with an OTA-capable partition scheme (for example, Minimal SPIFFS).
#include <fota-client.h>

#if defined(ESP32) && defined(ARDUINO)

#include "ExampleSupport.h"
#include "esp32_clock.h"
#include "esp32_crypto.h"
#include "esp32_device.h"
#include "esp32_fota_client.h"
#include "esp32_logger.h"
#include "esp32_storage.h"
#include "esp32_system.h"
#include "esp32_transport.h"
#include "esp32_updater.h"

#include <Arduino.h>
#include <WiFi.h>

static fota::Esp32Transport transport;
static fota::Esp32Updater native_updater;
static fota_example::ProgressUpdater updater(native_updater);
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

static fota::fota_state_t previous_state = fota::fota_state_t::idle;
static uint8_t previous_percentage = 0U;
static bool reboot_requested = false;

static void on_lifecycle_state(fota::fota_state_t state) {
    Serial.printf("[lifecycle] %s\n", fota_example::state_name(state));
}

static void on_progress(size_t received, size_t total) {
    const uint8_t percentage = total == 0U ? 0U : static_cast<uint8_t>((received * 100U) / total);
    if (percentage != previous_percentage || received == total) {
        Serial.printf("[progress] %u%% (%u/%u bytes)\n", static_cast<unsigned>(percentage),
                      static_cast<unsigned>(received), static_cast<unsigned>(total));
        previous_percentage = percentage;
    }
}

static void on_pre_reboot() {
    Serial.println("[hook] Flushing serial and disconnecting Wi-Fi.");
    Serial.flush();
    WiFi.disconnect(false, false);
}

void setup() {
    Serial.begin(115200);
    WiFi.mode(WIFI_STA);
    WiFi.begin();
    if (transport.use_builtin_ca_bundle() != fota::fota_error_t::ok) {
        Serial.println("TLS trust setup failed.");
        return;
    }
    fota::fota_pinned_signing_key_t provisioned_trust = {};
    if (!fota_example::load_signing_trust(provisioned_trust)) {
        Serial.println("Provision signing trust in fota_sec before OTA.");
    }
    if (fota_example::running_image_pending_verify()) {
        const fota::fota_error_t health = client().confirm_healthy();
        if (health != fota::fota_error_t::ok) {
            Serial.printf("Boot validation failed (%d).\n", static_cast<int>(health));
            (void)system_adapter.mark_running_image_invalid();
            return;
        }
    }
    const fota::fota_error_t result = client().begin();
    if (result != fota::fota_error_t::ok) {
        Serial.printf("FOTA begin failed (%d).\n", static_cast<int>(result));
    }
}

void loop() {
    if (WiFi.status() != WL_CONNECTED || reboot_requested)
        return;

    const fota::fota_error_t result = client().tick();
    const fota::fota_state_t state = client().state();
    if (state != previous_state) {
        on_lifecycle_state(state);
        previous_state = state;
    }
    on_progress(updater.received_bytes(), updater.total_bytes());

    if (state == fota::fota_state_t::boot_validation) {
        on_pre_reboot();
        reboot_requested = true;
        ESP.restart();
    }
    if (state == fota::fota_state_t::failed) {
        Serial.printf("Update failed (%d).\n", static_cast<int>(result));
    }
}

#endif
