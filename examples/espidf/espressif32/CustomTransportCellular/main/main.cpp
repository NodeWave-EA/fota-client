#include "CellularTransport.h"
#include "espidf_clock.h"
#include "espidf_crypto.h"
#include "espidf_device.h"
#include "espidf_logger.h"
#include "espidf_system.h"
#include "espidf_updater.h"
#include "fota/fota_client.h"

#include <esp_err.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <nvs_flash.h>

namespace {
constexpr char kTag[] = "fota_cellular";
constexpr char kServerUrl[] = "https://example.invalid";
constexpr char kDeviceId[] = "provisioned-device-id";
constexpr char kHardwareModel[] = "esp32-cellular";
constexpr char kCurrentVersion[] = "1.0.0";

const fota::fota_pinned_signing_key_t kSigningTrust = {"replace-with-key-id", "ECDSA_P256",
                                                       "-----BEGIN PUBLIC KEY-----\n"
                                                       "REPLACE_WITH_BASE64_DER_PUBLIC_KEY\n"
                                                       "-----END PUBLIC KEY-----\n"};

class UnconfiguredCellularBackend final : public cellular_example::CellularModemBackend {
  public:
    fota::fota_error_t open_https(const char*, const char*, fota::fota_byte_span_t, uint32_t,
                                  int32_t&, bool&, size_t&) override {
        return fota::fota_error_t::not_supported;
    }

    fota::fota_error_t read_https(fota::fota_mutable_span_t, size_t&, bool&, uint32_t) override {
        return fota::fota_error_t::not_supported;
    }

    fota::fota_error_t close() override {
        return fota::fota_error_t::ok;
    }

    bool tls_verification_configured() const override {
        return false;
    }
};
} // namespace

extern "C" void app_main(void) {
    const esp_err_t nvs_result = nvs_flash_init();
    if (nvs_result != ESP_OK) {
        ESP_LOGE(kTag, "NVS init failed: %s", esp_err_to_name(nvs_result));
        return;
    }

    UnconfiguredCellularBackend modem_backend;
    cellular_example::CellularTransport transport(modem_backend);
    fota::EspIdfDevice device(kDeviceId, kHardwareModel, kCurrentVersion);
    fota::EspIdfCrypto crypto;
    fota::EspIdfUpdater updater;
    fota::EspIdfSystem system;
    fota::EspIdfClock clock;
    fota::EspIdfLogger logger;
    const fota::fota_dependencies_t dependencies = {transport, updater, nullptr, crypto,
                                                    device,    system,  clock,   logger};
    fota::FotaClient client(dependencies, fota::fota_config_defaults(), kSigningTrust, kServerUrl,
                            kHardwareModel, kCurrentVersion);

    if (!transport.tls_verification_configured()) {
        ESP_LOGE(kTag, "No verified cellular TLS backend is configured; refusing to start FOTA");
        return;
    }
    if (client.begin() != fota::fota_error_t::ok) {
        ESP_LOGE(kTag, "FOTA client initialization failed");
        return;
    }

    ESP_LOGI(kTag, "Cellular transport ready; ticking the FOTA client");
    while (true) {
        (void)client.tick();
        vTaskDelay(pdMS_TO_TICKS(20U));
    }
}
