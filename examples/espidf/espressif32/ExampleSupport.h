#pragma once

#include "espidf_transport.h"
#include "espidf_updater.h"
#include "fota/fota_client.h"
#include "fota/i_updater.h"

#include <cstring>
#include <ctime>
#include <esp_err.h>
#include <esp_event.h>
#include <esp_netif.h>
#include <esp_netif_sntp.h>
#include <esp_ota_ops.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/event_groups.h>
#include <nvs.h>
#include <nvs_flash.h>

namespace fota_example {

static const char kServerUrl[] = "https://secure-iot-fota-platform.onrender.com";

struct Provisioning {
    char device_id[64];
    char hardware_model[64];
    char current_version[32];
    char wifi_ssid[33];
    char wifi_password[65];
    char root_ca[2048];
    fota::fota_pinned_signing_key_t signing_trust;
};

inline esp_err_t read_nvs_string(const char* name_space, const char* key, char* out,
                                 size_t out_size) {
    if (!name_space || !key || !out || out_size == 0U) {
        return ESP_ERR_INVALID_ARG;
    }
    out[0] = '\0';
    nvs_handle_t handle;
    esp_err_t result = nvs_open(name_space, NVS_READONLY, &handle);
    if (result != ESP_OK)
        return result;

    size_t required = 0U;
    result = nvs_get_str(handle, key, nullptr, &required);
    if (result == ESP_OK && (required == 0U || required > out_size)) {
        result = ESP_ERR_NVS_INVALID_LENGTH;
    }
    if (result == ESP_OK) {
        result = nvs_get_str(handle, key, out, &required);
    }
    nvs_close(handle);
    if (result != ESP_OK)
        out[0] = '\0';
    return result;
}

inline esp_err_t initialize_nvs() {
    return nvs_flash_init();
}

inline bool load_provisioning(Provisioning& provisioning) {
    std::memset(&provisioning, 0, sizeof(provisioning));
    return read_nvs_string("fota_sec", "device_id", provisioning.device_id,
                           sizeof(provisioning.device_id)) == ESP_OK &&
           read_nvs_string("fota_sec", "hardware", provisioning.hardware_model,
                           sizeof(provisioning.hardware_model)) == ESP_OK &&
           read_nvs_string("fota_sec", "version", provisioning.current_version,
                           sizeof(provisioning.current_version)) == ESP_OK &&
           read_nvs_string("fota_sec", "sign_key_id", provisioning.signing_trust.key_id,
                           sizeof(provisioning.signing_trust.key_id)) == ESP_OK &&
           read_nvs_string("fota_sec", "sign_algo", provisioning.signing_trust.algorithm,
                           sizeof(provisioning.signing_trust.algorithm)) == ESP_OK &&
           read_nvs_string("fota_sec", "sign_pubkey", provisioning.signing_trust.public_key_pem,
                           sizeof(provisioning.signing_trust.public_key_pem)) == ESP_OK &&
           read_nvs_string("fota_net", "ssid", provisioning.wifi_ssid,
                           sizeof(provisioning.wifi_ssid)) == ESP_OK &&
           read_nvs_string("fota_net", "password", provisioning.wifi_password,
                           sizeof(provisioning.wifi_password)) == ESP_OK;
}

inline esp_err_t load_root_ca(Provisioning& provisioning) {
    return read_nvs_string("fota_tls", "root_ca", provisioning.root_ca,
                           sizeof(provisioning.root_ca));
}

inline esp_err_t configure_tls(fota::EspIdfTransport& transport, const Provisioning& provisioning,
                               bool allow_builtin_bundle) {
    if (provisioning.root_ca[0] != '\0') {
        return transport.set_ca_pem(provisioning.root_ca) == fota::fota_error_t::ok
                   ? ESP_OK
                   : ESP_ERR_INVALID_ARG;
    }
    if (!allow_builtin_bundle)
        return ESP_ERR_NOT_FOUND;
    const fota::fota_error_t result = transport.use_builtin_ca_bundle();
    return result == fota::fota_error_t::ok ? ESP_OK : ESP_ERR_NOT_SUPPORTED;
}

inline EventGroupHandle_t& wifi_event_group() {
    static EventGroupHandle_t group = nullptr;
    return group;
}

inline esp_event_handler_instance_t& wifi_event_instance() {
    static esp_event_handler_instance_t instance = nullptr;
    return instance;
}

inline esp_event_handler_instance_t& ip_event_instance() {
    static esp_event_handler_instance_t instance = nullptr;
    return instance;
}

static const EventBits_t kWifiConnectedBit = static_cast<EventBits_t>(1U);

inline void wifi_event_handler(void* argument, esp_event_base_t event_base, int32_t event_id,
                               void* event_data) {
    (void)argument;
    (void)event_data;
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        xEventGroupClearBits(wifi_event_group(), kWifiConnectedBit);
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        xEventGroupSetBits(wifi_event_group(), kWifiConnectedBit);
    }
}

inline esp_err_t start_wifi(const Provisioning& provisioning) {
    if (wifi_event_group())
        return ESP_ERR_INVALID_STATE;
    esp_err_t result = esp_netif_init();
    if (result != ESP_OK && result != ESP_ERR_INVALID_STATE)
        return result;
    result = esp_event_loop_create_default();
    if (result != ESP_OK && result != ESP_ERR_INVALID_STATE)
        return result;
    if (!esp_netif_create_default_wifi_sta())
        return ESP_FAIL;

    wifi_event_group() = xEventGroupCreate();
    if (!wifi_event_group())
        return ESP_ERR_NO_MEM;

    wifi_init_config_t wifi_init = WIFI_INIT_CONFIG_DEFAULT();
    result = esp_wifi_init(&wifi_init);
    if (result != ESP_OK)
        return result;
    result = esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler,
                                                 nullptr, &wifi_event_instance());
    if (result != ESP_OK)
        return result;
    result = esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler,
                                                 nullptr, &ip_event_instance());
    if (result != ESP_OK)
        return result;

    wifi_config_t wifi_config = {};
    const size_t ssid_length = std::strlen(provisioning.wifi_ssid);
    const size_t password_length = std::strlen(provisioning.wifi_password);
    if (ssid_length == 0U || ssid_length > sizeof(wifi_config.sta.ssid) ||
        password_length > sizeof(wifi_config.sta.password)) {
        return ESP_ERR_INVALID_ARG;
    }
    std::memcpy(wifi_config.sta.ssid, provisioning.wifi_ssid, ssid_length);
    std::memcpy(wifi_config.sta.password, provisioning.wifi_password, password_length);
    wifi_config.sta.threshold.authmode =
        password_length == 0U ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2_PSK;

    result = esp_wifi_set_storage(WIFI_STORAGE_RAM);
    if (result == ESP_OK)
        result = esp_wifi_set_mode(WIFI_MODE_STA);
    if (result == ESP_OK)
        result = esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
    if (result == ESP_OK)
        result = esp_wifi_start();
    if (result == ESP_OK)
        result = esp_wifi_connect();
    return result;
}

inline bool wifi_is_connected() {
    return wifi_event_group() && (xEventGroupGetBits(wifi_event_group()) & kWifiConnectedBit) != 0U;
}

inline esp_err_t wifi_reconnect() {
    return esp_wifi_connect();
}

inline esp_err_t stop_wifi() {
    const esp_err_t result = esp_wifi_stop();
    if (wifi_event_group()) {
        xEventGroupClearBits(wifi_event_group(), kWifiConnectedBit);
    }
    return result;
}

inline esp_err_t start_sntp() {
    esp_sntp_config_t config = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
    config.start = false;
    const esp_err_t init_result = esp_netif_sntp_init(&config);
    if (init_result != ESP_OK)
        return init_result;
    return esp_netif_sntp_start();
}

inline bool wall_clock_is_synchronized() {
    return std::time(nullptr) >= static_cast<std::time_t>(1700000000);
}

inline bool running_image_pending_verify() {
    const esp_partition_t* running = esp_ota_get_running_partition();
    if (!running)
        return false;
    esp_ota_img_states_t state = ESP_OTA_IMG_UNDEFINED;
    return esp_ota_get_state_partition(running, &state) == ESP_OK &&
           state == ESP_OTA_IMG_PENDING_VERIFY;
}

inline const char* state_name(fota::fota_state_t state) {
    switch (state) {
    case fota::fota_state_t::idle:
        return "idle";
    case fota::fota_state_t::initializing:
        return "initializing";
    case fota::fota_state_t::connecting:
        return "connecting";
    case fota::fota_state_t::authenticating:
        return "authenticating";
    case fota::fota_state_t::checking_update:
        return "checking_update";
    case fota::fota_state_t::processing_manifest:
        return "processing_manifest";
    case fota::fota_state_t::verifying_manifest:
        return "verifying_manifest";
    case fota::fota_state_t::update_available:
        return "update_available";
    case fota::fota_state_t::downloading:
        return "downloading";
    case fota::fota_state_t::verifying_firmware:
        return "verifying_firmware";
    case fota::fota_state_t::preparing_update:
        return "preparing_update";
    case fota::fota_state_t::finalizing_update:
        return "finalizing_update";
    case fota::fota_state_t::activating_update:
        return "activating_update";
    case fota::fota_state_t::reboot_pending:
        return "reboot_pending";
    case fota::fota_state_t::boot_validation:
        return "boot_validation";
    case fota::fota_state_t::reporting_status:
        return "reporting_status";
    case fota::fota_state_t::completed:
        return "completed";
    case fota::fota_state_t::failed:
        return "failed";
    case fota::fota_state_t::cancelled:
        return "cancelled";
    }
    return "unknown";
}

class ProgressUpdater : public fota::IUpdater {
  public:
    explicit ProgressUpdater(fota::EspIdfUpdater& updater)
        : updater_(updater), total_(0U), received_(0U) {}

    fota::fota_error_t check_capacity(size_t image_size) override {
        return updater_.check_capacity(image_size);
    }

    fota::fota_error_t begin(size_t image_size) override {
        const fota::fota_error_t result = updater_.begin(image_size);
        if (result == fota::fota_error_t::ok) {
            total_ = image_size;
            received_ = 0U;
        }
        return result;
    }

    fota::fota_error_t write(fota::fota_byte_span_t data, size_t& written) override {
        size_t chunk_written = 0U;
        const fota::fota_error_t result = updater_.write(data, chunk_written);
        written = chunk_written;
        if (result == fota::fota_error_t::ok)
            received_ += chunk_written;
        return result;
    }

    fota::fota_error_t finalize() override {
        return updater_.finalize();
    }
    fota::fota_error_t activate() override {
        return updater_.activate();
    }
    fota::fota_error_t abort() override {
        return updater_.abort();
    }
    fota::fota_error_t confirm_healthy() override {
        return updater_.confirm_healthy();
    }
    fota::fota_error_t reject_and_rollback() override {
        return updater_.reject_and_rollback();
    }

    size_t total_bytes() const {
        return total_;
    }
    size_t received_bytes() const {
        return received_;
    }

  private:
    fota::EspIdfUpdater& updater_;
    size_t total_;
    size_t received_;
};

} // namespace fota_example
