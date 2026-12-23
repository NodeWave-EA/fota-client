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
#include <Preferences.h>
#include <WiFi.h>
#include <ctime>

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
static char wifi_ssid[33] = {};
static char wifi_password[65] = {};
static fota::fota_state_t previous_state = fota::fota_state_t::idle;
static uint8_t previous_percentage = 0U;
static bool client_started = false;
static bool retry_waiting = false;
static bool reboot_requested = false;
static uint64_t retry_at_ms = 0U;
static uint32_t retry_delay_ms = 1000U;
static uint64_t ntp_deadline_ms = 0U;
static bool ntp_ready = false;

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

static bool load_wifi_credentials() {
    Preferences preferences;
    if (!preferences.begin("fota_net", true))
        return false;
    const bool loaded =
        fota_example::read_string(preferences, "ssid", wifi_ssid, sizeof(wifi_ssid)) &&
        fota_example::read_string(preferences, "password", wifi_password, sizeof(wifi_password));
    preferences.end();
    return loaded;
}

static void lifecycle_callback(fota::fota_state_t state) {
    Serial.printf("[lifecycle] %s\n", fota_example::state_name(state));
}

static void show_progress() {
    const size_t total = updater.total_bytes();
    const size_t received = updater.received_bytes();
    const uint8_t percentage = total == 0U ? 0U : static_cast<uint8_t>((received * 100U) / total);
    if (percentage != previous_percentage || received == total) {
        Serial.printf("[download] %u%% (%u/%u bytes)\n", static_cast<unsigned>(percentage),
                      static_cast<unsigned>(received), static_cast<unsigned>(total));
        previous_percentage = percentage;
    }
}

static void shut_down_peripherals_before_reboot() {
    Serial.println("Closing Wi-Fi and flushing diagnostics before reboot.");
    WiFi.disconnect(false, false);
    Serial.flush();
}

static void schedule_retry(uint64_t now_ms) {
    retry_waiting = true;
    retry_at_ms = now_ms + retry_delay_ms;
    Serial.printf("Retry scheduled in %u ms.\n", static_cast<unsigned>(retry_delay_ms));
    if (retry_delay_ms < 60000U) {
        retry_delay_ms = retry_delay_ms > 30000U ? 60000U : retry_delay_ms * 2U;
    }
}

static bool synchronize_clock() {
    if (!ntp_ready) {
        configTime(0, 0, "pool.ntp.org", "time.nist.gov");
        ntp_deadline_ms = millis() + 15000U;
        ntp_ready = true;
        Serial.println("Waiting for SNTP before HTTPS.");
    }
    uint64_t wall_time = 0U;
    if (clock_adapter.wall_time_seconds(wall_time) == fota::fota_error_t::ok) {
        Serial.printf("SNTP synchronized (Unix %llu).\n",
                      static_cast<unsigned long long>(wall_time));
        return true;
    }
    if (millis() >= ntp_deadline_ms) {
        ntp_ready = false;
        Serial.println("SNTP timeout; retrying clock sync.");
    }
    return false;
}

void setup() {
    Serial.begin(115200);
    if (!load_wifi_credentials()) {
        Serial.println("Provision fota_net/ssid and fota_net/password in NVS.");
        return;
    }

    char ca_pem[2048] = {};
    if (!fota_example::load_root_ca(ca_pem, sizeof(ca_pem)) ||
        transport.set_ca_pem(ca_pem) != fota::fota_error_t::ok) {
        Serial.println("Provision a valid pinned root_ca in fota_tls.");
        return;
    }

    fota::fota_pinned_signing_key_t trust = {};
    if (!fota_example::load_signing_trust(trust)) {
        Serial.println("Provision signing trust in fota_sec.");
        return;
    }

    WiFi.mode(WIFI_STA);
    WiFi.begin(wifi_ssid, wifi_password);
    if (fota_example::running_image_pending_verify()) {
        const fota::fota_error_t result = client().confirm_healthy();
        Serial.printf("Boot rollback confirmation: %s (%d).\n",
                      result == fota::fota_error_t::ok ? "confirmed" : "failed",
                      static_cast<int>(result));
        if (result != fota::fota_error_t::ok) {
            (void)system_adapter.mark_running_image_invalid();
            return;
        }
    }
}

void loop() {
    const uint64_t now_ms = clock_adapter.now_ms();
    if (reboot_requested)
        return;

    if (WiFi.status() != WL_CONNECTED) {
        retry_waiting = true;
        if (now_ms >= retry_at_ms) {
            Serial.println("Wi-Fi unavailable; reconnecting.");
            WiFi.reconnect();
            schedule_retry(now_ms);
        }
        return;
    }
    if (!synchronize_clock())
        return;

    if (retry_waiting) {
        if (now_ms < retry_at_ms)
            return;
        retry_waiting = false;
        client_started = false;
    }
    if (!client_started) {
        const fota::fota_error_t begin_result = client().begin();
        if (begin_result != fota::fota_error_t::ok) {
            Serial.printf("FOTA begin failed (%d).\n", static_cast<int>(begin_result));
            schedule_retry(now_ms);
            return;
        }
        client_started = true;
    }

    const fota::fota_error_t result = client().tick();
    const fota::fota_state_t state = client().state();
    if (state != previous_state) {
        lifecycle_callback(state);
        previous_state = state;
    }
    show_progress();

    if (state == fota::fota_state_t::boot_validation) {
        shut_down_peripherals_before_reboot();
        reboot_requested = true;
        ESP.restart();
    }
    if (state == fota::fota_state_t::failed) {
        Serial.printf("FOTA failed (%d).\n", static_cast<int>(result));
        client_started = false;
        schedule_retry(now_ms);
    } else if (state == fota::fota_state_t::completed) {
        retry_delay_ms = 1000U;
        client_started = false;
        retry_waiting = true;
        retry_at_ms = now_ms + config.check_interval_ms;
    }
}

#endif
