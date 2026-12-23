#pragma once

#include "esp32_updater.h"
#include "fota/fota_client.h"
#include "fota/i_updater.h"

#include <Preferences.h>
#include <cstring>
#include <esp_ota_ops.h>

namespace fota_example {

static const char kServerUrl[] = "https://secure-iot-fota-platform.onrender.com";
static const char kHardwareModel[] = "esp32-s3";
static const char kCurrentVersion[] = "1.0.0";

inline bool read_string(Preferences& preferences, const char* key, char* out, size_t out_size) {
    if (!key || !out || out_size == 0U)
        return false;
    out[0] = '\0';
    const size_t length = preferences.getString(key, out, out_size);
    return length > 0U && length < out_size && out[length] == '\0';
}

inline bool load_signing_trust(fota::fota_pinned_signing_key_t& trust) {
    std::memset(&trust, 0, sizeof(trust));
    Preferences preferences;
    if (!preferences.begin("fota_sec", true))
        return false;
    const bool loaded =
        read_string(preferences, "sign_key_id", trust.key_id, sizeof(trust.key_id)) &&
        read_string(preferences, "sign_algo", trust.algorithm, sizeof(trust.algorithm)) &&
        read_string(preferences, "sign_pubkey", trust.public_key_pem, sizeof(trust.public_key_pem));
    preferences.end();
    return loaded;
}

inline bool load_root_ca(char* out, size_t out_size) {
    Preferences preferences;
    if (!preferences.begin("fota_tls", true))
        return false;
    const bool loaded = read_string(preferences, "root_ca", out, out_size);
    preferences.end();
    return loaded;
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
    explicit ProgressUpdater(fota::Esp32Updater& updater)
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
        if (result == fota::fota_error_t::ok) {
            received_ += chunk_written;
        }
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
    fota::Esp32Updater& updater_;
    size_t total_;
    size_t received_;
};

inline bool running_image_pending_verify() {
    const esp_partition_t* running = esp_ota_get_running_partition();
    if (!running)
        return false;
    esp_ota_img_states_t state = ESP_OTA_IMG_UNDEFINED;
    return esp_ota_get_state_partition(running, &state) == ESP_OK &&
           state == ESP_OTA_IMG_PENDING_VERIFY;
}

} // namespace fota_example
