#if defined(ESP32) && defined(ARDUINO)

#include "esp32_updater.h"

#include <esp_err.h>
#include <esp_ota_ops.h>

namespace fota {
Esp32Updater::Esp32Updater()
    : handle_(0), target_(nullptr), written_(0U), total_(0U), writing_(false) {}

Esp32Updater::~Esp32Updater() {
    if (writing_)
        (void)abort();
}

fota_error_t Esp32Updater::check_capacity(size_t image_size) {
    if (image_size == 0U)
        return fota_error_t::invalid_argument;
    const esp_partition_t* partition = esp_ota_get_next_update_partition(nullptr);
    if (!partition)
        return fota_error_t::insufficient_capacity;
    if (image_size > partition->size)
        return fota_error_t::insufficient_capacity;
    return fota_error_t::ok;
}

fota_error_t Esp32Updater::begin(size_t image_size) {
    if (writing_)
        return fota_error_t::busy;
    if (image_size == 0U)
        return fota_error_t::invalid_argument;
    target_ = esp_ota_get_next_update_partition(nullptr);
    if (!target_)
        return fota_error_t::insufficient_capacity;
    if (image_size > target_->size)
        return fota_error_t::insufficient_capacity;

    const esp_err_t result = esp_ota_begin(target_, image_size, &handle_);
    if (result != ESP_OK)
        return fota_error_t::flash;
    written_ = 0U;
    total_ = image_size;
    writing_ = true;
    return fota_error_t::ok;
}

fota_error_t Esp32Updater::write(fota_byte_span_t data, size_t& written) {
    written = 0U;
    if (!writing_)
        return fota_error_t::invalid_state;
    if (!data.data || data.length == 0U || written_ + data.length > total_) {
        return fota_error_t::invalid_argument;
    }
    const esp_err_t result = esp_ota_write(handle_, data.data, data.length);
    if (result != ESP_OK)
        return fota_error_t::flash;
    written_ += data.length;
    written = data.length;
    return fota_error_t::ok;
}

fota_error_t Esp32Updater::finalize() {
    if (!writing_)
        return fota_error_t::invalid_state;
    if (written_ != total_)
        return fota_error_t::invalid_argument;
    const esp_err_t result = esp_ota_end(handle_);
    if (result != ESP_OK) {
        writing_ = false;
        return fota_error_t::flash;
    }
    writing_ = false;
    return fota_error_t::ok;
}

fota_error_t Esp32Updater::activate() {
    if (!target_)
        return fota_error_t::invalid_state;
    if (esp_ota_set_boot_partition(target_) != ESP_OK) {
        return fota_error_t::flash;
    }
    return fota_error_t::ok;
}

fota_error_t Esp32Updater::abort() {
    if (writing_) {
        esp_err_t result = esp_ota_abort(handle_);
        writing_ = false;
        written_ = 0U;
        if (result != ESP_OK)
            return fota_error_t::flash;
    }
    target_ = nullptr;
    return fota_error_t::ok;
}

fota_error_t Esp32Updater::confirm_healthy() {
    if (esp_ota_mark_app_valid_cancel_rollback() != ESP_OK) {
        return fota_error_t::rollback;
    }
    return fota_error_t::ok;
}

fota_error_t Esp32Updater::reject_and_rollback() {
    esp_ota_mark_app_invalid_rollback_and_reboot();
    return fota_error_t::rollback;
}
} // namespace fota

#endif
