#if defined(ESP_PLATFORM) && !defined(ARDUINO)

#include "../../ExampleSupport.h"
#include "espidf_clock.h"
#include "espidf_crypto.h"
#include "espidf_device.h"
#include "espidf_logger.h"
#include "espidf_system.h"
#include "espidf_transport.h"
#include "espidf_updater.h"

#include <cstdio>
#include <driver/uart.h>
#include <esp_log.h>
#include <esp_system.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

namespace {
const char kTag[] = "fota_manual";
QueueHandle_t command_queue;

void console_input_task(void*) {
    ESP_LOGI(kTag, "Enter 'c' then Return to trigger a check.");
    while (true) {
        const int command = std::getchar();
        if (command == 'c' || command == 'C') {
            (void)xQueueSend(command_queue, &command, portMAX_DELAY);
        }
    }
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
    fota::EspIdfUpdater updater;
    fota::EspIdfSystem system;
    fota::EspIdfClock clock;
    fota::EspIdfLogger logger;
    result = fota_example::configure_tls(transport, provision, true);
    if (result != ESP_OK) {
        ESP_LOGE(kTag, "No verified TLS trust anchor configured.");
        return;
    }
    result = fota_example::start_wifi(provision);
    if (result != ESP_OK) {
        ESP_LOGE(kTag, "Wi-Fi initialization failed: %s", esp_err_to_name(result));
        return;
    }
    result = fota_example::start_sntp();
    if (result != ESP_OK) {
        ESP_LOGE(kTag, "SNTP startup failed: %s", esp_err_to_name(result));
        return;
    }

    const fota::fota_dependencies_t dependencies = {transport, updater, nullptr, crypto,
                                                    device,    system,  clock,   logger};
    fota::FotaClient client(dependencies, fota::fota_config_defaults(), provision.signing_trust,
                            fota_example::kServerUrl, provision.hardware_model,
                            provision.current_version);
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

    command_queue = xQueueCreate(2U, sizeof(int));
    if (!command_queue ||
        xTaskCreate(console_input_task, "fota_console", 3072U, nullptr, 3U, nullptr) != pdPASS) {
        ESP_LOGE(kTag, "Could not start the UART command task.");
        return;
    }

    bool active = false;
    fota::fota_state_t previous_state = fota::fota_state_t::idle;
    while (true) {
        int command = 0;
        if (!active && fota_example::wifi_is_connected() &&
            fota_example::wall_clock_is_synchronized() &&
            xQueueReceive(command_queue, &command, 0U) == pdTRUE) {
            if (!fota_example::wifi_is_connected()) {
                ESP_LOGW(kTag, "Wi-Fi is not connected; check not started.");
            } else if (client.begin() == fota::fota_error_t::ok) {
                active = true;
                previous_state = fota::fota_state_t::idle;
                ESP_LOGI(kTag, "Manual FOTA check started.");
            } else {
                ESP_LOGE(kTag, "FOTA client begin failed.");
            }
        }

        if (active && fota_example::wifi_is_connected() &&
            fota_example::wall_clock_is_synchronized()) {
            const fota::fota_error_t tick_result = client.tick();
            const fota::fota_state_t state = client.state();
            if (state != previous_state) {
                ESP_LOGI(kTag, "State transition: %s", fota_example::state_name(state));
                previous_state = state;
            }
            if (state == fota::fota_state_t::boot_validation) {
                ESP_LOGI(kTag, "Rebooting into the activated OTA image.");
                (void)transport.close();
                (void)fota_example::stop_wifi();
                system.reboot();
            } else if (state == fota::fota_state_t::completed ||
                       state == fota::fota_state_t::failed ||
                       state == fota::fota_state_t::cancelled) {
                ESP_LOGI(kTag, "Manual check ended with result %d.", static_cast<int>(tick_result));
                active = false;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(20U));
    }
}

#endif
