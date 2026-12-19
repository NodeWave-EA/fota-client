#if defined(ESP_PLATFORM) && !defined(ARDUINO)

#include <cstdio>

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

extern "C" void app_main(void) {
    static const char kTag[] = "fota_callbacks";
    esp_err_t init_result = fota_example::initialize_nvs();
    if (init_result != ESP_OK) {
        ESP_LOGE(kTag, "NVS init failed: %s", esp_err_to_name(init_result));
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
    init_result = fota_example::configure_tls(transport, provision, true);
    if (init_result != ESP_OK) {
        ESP_LOGE(kTag, "No verified TLS trust anchor configured.");
        return;
    }
    init_result = fota_example::start_wifi(provision);
    if (init_result != ESP_OK) {
        ESP_LOGE(kTag, "Wi-Fi initialization failed: %s",
                 esp_err_to_name(init_result));
        return;
    }
    init_result = fota_example::start_sntp();
    if (init_result != ESP_OK) {
        ESP_LOGE(kTag, "SNTP startup failed: %s", esp_err_to_name(init_result));
        return;
    }

    const fota::fota_dependencies_t dependencies = {
        transport, updater, nullptr, crypto, device, system, clock, logger
    };
    fota::FotaClient client(
        dependencies, fota::fota_config_defaults(),
        provision.signing_trust, fota_example::kServerUrl,
        provision.hardware_model, provision.current_version);
    if (client.begin() != fota::fota_error_t::ok) {
        ESP_LOGE(kTag, "FOTA client initialization failed.");
        return;
    }
    if (fota_example::running_image_pending_verify() &&
        system.mark_running_image_valid() != fota::fota_error_t::ok) {
        ESP_LOGE(kTag, "Could not confirm the running OTA image.");
        (void)system.mark_running_image_invalid();
        return;
    }

    fota::fota_state_t previous_state = fota::fota_state_t::idle;
    uint8_t previous_percentage = 0U;
    while (true) {
        if (fota_example::wifi_is_connected() &&
            fota_example::wall_clock_is_synchronized()) {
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
                ESP_LOGI(kTag, "Pre-reboot hook: close transport and Wi-Fi.");
                (void)transport.close();
                (void)fota_example::stop_wifi();
                std::fflush(stdout);
                system.reboot();
            } else if (state == fota::fota_state_t::failed) {
                ESP_LOGE(kTag, "FOTA failed with result %d.",
                         static_cast<int>(tick_result));
            }
        }
        vTaskDelay(pdMS_TO_TICKS(20U));
    }
}

#endif
