#if defined(ESP_PLATFORM) && !defined(ARDUINO)

#include <cstdio>
#include <ctime>

#include <esp_log.h>
#include <esp_system.h>

#include "espidf_clock.h"
#include "espidf_crypto.h"
#include "espidf_device.h"
#include "espidf_logger.h"
#include "espidf_system.h"
#include "espidf_transport.h"
#include "espidf_updater.h"
#include "../../ExampleSupport.h"

namespace {
const char kTag[] = "fota_full";

void schedule_backoff(uint64_t now_ms, uint32_t &delay_ms,
                      uint64_t &retry_at_ms) {
    retry_at_ms = now_ms + delay_ms;
    ESP_LOGW(kTag, "Retrying after %u ms.", static_cast<unsigned>(delay_ms));
    delay_ms = delay_ms >= 30000U ? 60000U : delay_ms * 2U;
}

void graceful_shutdown(fota::EspIdfTransport &transport) {
    ESP_LOGI(kTag, "Closing transport and Wi-Fi before reboot.");
    (void)transport.close();
    (void)fota_example::stop_wifi();
    std::fflush(stdout);
}
} // namespace

extern "C" void app_main(void) {
    esp_err_t result = fota_example::initialize_nvs();
    if (result != ESP_OK) {
        ESP_LOGE(kTag, "NVS init failed: %s", esp_err_to_name(result));
        return;
    }
    fota_example::Provisioning provision = {};
    if (!fota_example::load_provisioning(provision)) {
        ESP_LOGE(kTag, "Required fota_sec/fota_net provisioning is missing.");
        return;
    }

    fota::EspIdfDevice device(provision.device_id, provision.hardware_model,
                             provision.current_version);
    fota::EspIdfCrypto crypto;
    fota::EspIdfTransport transport;
    fota::EspIdfUpdater native_updater;
    fota_example::ProgressUpdater updater(native_updater);
    fota::EspIdfSystem system;
    fota::EspIdfClock clock;
    fota::EspIdfLogger logger;
    result = fota_example::configure_tls(transport, provision, true);
    if (result != ESP_OK) {
        ESP_LOGE(kTag, "Pinned CA or certificate-bundle setup failed.");
        return;
    }
    result = fota_example::start_wifi(provision);
    if (result != ESP_OK) {
        ESP_LOGE(kTag, "Wi-Fi initialization failed: %s", esp_err_to_name(result));
        return;
    }

    const fota::fota_dependencies_t dependencies = {
        transport, updater, nullptr, crypto, device, system, clock, logger
    };
    const fota::fota_config_t config = fota::fota_config_defaults();
    fota::FotaClient client(
        dependencies, config,
        provision.signing_trust, fota_example::kServerUrl,
        provision.hardware_model, provision.current_version);
    if (fota_example::running_image_pending_verify()) {
        ESP_LOGI(kTag, "New OTA image pending application health confirmation.");
        const fota::fota_error_t health = client.begin();
        if (health != fota::fota_error_t::ok) {
            ESP_LOGE(kTag, "Local FOTA setup check failed: %d.",
                     static_cast<int>(health));
            (void)system.mark_running_image_invalid();
            return;
        }
        const fota::fota_error_t confirmed = system.mark_running_image_valid();
        if (confirmed != fota::fota_error_t::ok) {
            ESP_LOGE(kTag, "OTA health confirmation failed: %d.",
                     static_cast<int>(confirmed));
            (void)system.mark_running_image_invalid();
            return;
        }
        ESP_LOGI(kTag, "Running OTA image confirmed healthy.");
    }

    uint32_t retry_delay_ms = 1000U;
    uint64_t retry_at_ms = 0U;
    uint64_t last_clock_log_ms = 0U;
    bool sntp_started = false;
    bool client_started = false;
    bool reboot_pending = false;
    bool was_connected = false;
    fota::fota_state_t previous_state = fota::fota_state_t::idle;
    uint8_t previous_percentage = 0U;

    while (true) {
        const uint64_t now_ms = clock.now_ms();
        if (reboot_pending) {
            vTaskDelay(pdMS_TO_TICKS(100U));
            continue;
        }

        if (!fota_example::wifi_is_connected()) {
            was_connected = false;
            if (now_ms >= retry_at_ms) {
                const esp_err_t reconnect_result = fota_example::wifi_reconnect();
                if (reconnect_result != ESP_OK) {
                    ESP_LOGW(kTag, "Wi-Fi reconnect failed: %s",
                             esp_err_to_name(reconnect_result));
                }
                schedule_backoff(now_ms, retry_delay_ms, retry_at_ms);
            }
            vTaskDelay(pdMS_TO_TICKS(100U));
            continue;
        }

        if (!was_connected) {
            was_connected = true;
            retry_delay_ms = 1000U;
        }
        if (!sntp_started) {
            result = fota_example::start_sntp();
            if (result != ESP_OK) {
                ESP_LOGE(kTag, "SNTP startup failed: %s", esp_err_to_name(result));
                vTaskDelay(pdMS_TO_TICKS(1000U));
                continue;
            }
            sntp_started = true;
            ESP_LOGI(kTag, "SNTP started; HTTPS is gated on synchronized time.");
        }
        if (!fota_example::wall_clock_is_synchronized()) {
            if (now_ms - last_clock_log_ms >= 5000U) {
                ESP_LOGI(kTag, "Waiting for SNTP time synchronization.");
                last_clock_log_ms = now_ms;
            }
            vTaskDelay(pdMS_TO_TICKS(100U));
            continue;
        }

        if (!client_started && now_ms >= retry_at_ms) {
            const fota::fota_error_t begin_result = client.begin();
            if (begin_result != fota::fota_error_t::ok) {
                ESP_LOGE(kTag, "FOTA client begin failed: %d.",
                         static_cast<int>(begin_result));
                schedule_backoff(now_ms, retry_delay_ms, retry_at_ms);
                vTaskDelay(pdMS_TO_TICKS(100U));
                continue;
            }
            client_started = true;
        }

        if (client_started) {
            const fota::fota_error_t tick_result = client.tick();
            const fota::fota_state_t state = client.state();
            if (state != previous_state) {
                ESP_LOGI(kTag, "State transition: %s",
                         fota_example::state_name(state));
                previous_state = state;
            }

            const size_t received = updater.received_bytes();
            const size_t total = updater.total_bytes();
            const uint8_t percentage = total == 0U
                ? 0U
                : static_cast<uint8_t>((received * 100U) / total);
            if (percentage != previous_percentage || received == total) {
                ESP_LOGI(kTag, "Download progress %u%% (%u/%u bytes)",
                         static_cast<unsigned>(percentage),
                         static_cast<unsigned>(received),
                         static_cast<unsigned>(total));
                previous_percentage = percentage;
            }

            if (state == fota::fota_state_t::boot_validation) {
                ESP_LOGI(kTag, "Update activated; rebooting before the next tick.");
                graceful_shutdown(transport);
                reboot_pending = true;
                system.reboot();
            } else if (state == fota::fota_state_t::failed) {
                ESP_LOGE(kTag, "FOTA failed with result %d.",
                         static_cast<int>(tick_result));
                client_started = false;
                if (tick_result == fota::fota_error_t::transport ||
                    tick_result == fota::fota_error_t::timeout) {
                    schedule_backoff(now_ms, retry_delay_ms, retry_at_ms);
                } else {
                    retry_at_ms = now_ms + config.check_interval_ms;
                }
            } else if (state == fota::fota_state_t::completed) {
                ESP_LOGI(kTag, "FOTA check completed with result %d.",
                         static_cast<int>(tick_result));
                client_started = false;
                retry_delay_ms = 1000U;
                retry_at_ms = now_ms + config.check_interval_ms;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(20U));
    }
}

#endif
