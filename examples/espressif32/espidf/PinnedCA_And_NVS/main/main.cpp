#if defined(ESP_PLATFORM) && !defined(ARDUINO)

#include "../../ExampleSupport.h"
#include "espidf_clock.h"
#include "espidf_crypto.h"
#include "espidf_device.h"
#include "espidf_logger.h"
#include "espidf_system.h"
#include "espidf_transport.h"
#include "espidf_updater.h"

#include <esp_log.h>
#include <esp_system.h>

extern "C" void app_main(void) {
    static const char kTag[] = "fota_nvs";
    esp_err_t result = fota_example::initialize_nvs();
    if (result != ESP_OK) {
        ESP_LOGE(kTag, "NVS init failed: %s", esp_err_to_name(result));
        return;
    }
    fota_example::Provisioning provision = {};
    if (!fota_example::load_provisioning(provision)) {
        ESP_LOGE(kTag, "Missing fota_sec identity/signing or fota_net values.");
        return;
    }
    result = fota_example::load_root_ca(provision);
    if (result != ESP_OK) {
        ESP_LOGE(kTag, "Missing fota_tls/root_ca: %s", esp_err_to_name(result));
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
    if (transport.set_ca_pem(provision.root_ca) != fota::fota_error_t::ok) {
        ESP_LOGE(kTag, "NVS root CA is invalid; refusing HTTPS.");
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

    ESP_LOGI(kTag, "Loaded device %s (%s); signing key ID %s.", provision.device_id,
             provision.hardware_model, provision.signing_trust.key_id);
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

    fota::fota_state_t previous_state = fota::fota_state_t::idle;
    while (true) {
        if (fota_example::wifi_is_connected() && fota_example::wall_clock_is_synchronized()) {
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
            } else if (state == fota::fota_state_t::failed) {
                ESP_LOGE(kTag, "FOTA failed with result %d.", static_cast<int>(tick_result));
            }
        }
        vTaskDelay(pdMS_TO_TICKS(20U));
    }
}

#endif
