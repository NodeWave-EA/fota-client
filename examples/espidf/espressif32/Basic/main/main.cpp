#include "espidf_clock.h"
#include "espidf_crypto.h"
#include "espidf_device.h"
#include "espidf_logger.h"
#include "espidf_system.h"
#include "espidf_transport.h"
#include "espidf_updater.h"
#include "fota/fota_client.h"

#include <esp_err.h>
#include <esp_log.h>
#include <nvs_flash.h>

extern "C" void app_main(void) {
    const esp_err_t nvs_result = nvs_flash_init();
    if (nvs_result != ESP_OK) {
        ESP_LOGE("fota_example", "NVS initialization failed: %s", esp_err_to_name(nvs_result));
        return;
    }

    fota::EspIdfDevice device("provisioned-device-id", "ESP32-S3", "1.0.0");
    fota::EspIdfCrypto crypto;
    fota::EspIdfTransport transport;
    fota::EspIdfUpdater updater;
    fota::EspIdfSystem system;
    fota::EspIdfClock clock;
    fota::EspIdfLogger logger;

    if (transport.use_builtin_ca_bundle() != fota::fota_error_t::ok) {
        (void)logger.log(fota::fota_log_level_t::error, "fota_example",
                         "CA bundle configuration failed");
        return;
    }

    fota::fota_pinned_signing_key_t trust = {{0}, {0}, {0}};
    fota::fota_dependencies_t dependencies = {transport, updater, nullptr, crypto,
                                              device,    system,  clock,   logger};
    fota::FotaClient client(dependencies, fota::fota_config_defaults(), trust,
                            "https://example.invalid", "ESP32-S3", "1.0.0");
    if (client.begin() != fota::fota_error_t::ok) {
        (void)logger.log(fota::fota_log_level_t::error, "fota_example",
                         "FOTA client initialization failed");
        return;
    }
    (void)logger.log(
        fota::fota_log_level_t::info, "fota_example",
        "ESP-IDF adapters initialized; provision credentials and signing trust before updates");
}
