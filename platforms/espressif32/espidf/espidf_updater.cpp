#if defined(ESP_PLATFORM) && !defined(ARDUINO)

#include "espidf_updater.h"

#include <esp_err.h>
#include <esp_system.h>

namespace fota {
EspIdfUpdater::EspIdfUpdater()
    : handle_(0), target_(nullptr), written_(0U), total_(0U), writing_(false), finalized_(false),
      activated_(false) {}

EspIdfUpdater::~EspIdfUpdater() {
    if (writing_)
        (void)abort();
}

fota_error_t EspIdfUpdater::check_capacity(size_t image_size) {
    if (image_size == 0U)
        return fota_error_t::invalid_argument;
    const esp_partition_t* partition = esp_ota_get_next_update_partition(nullptr);
    if (!partition || image_size > partition->size) {
        return fota_error_t::insufficient_capacity;
    }
    return fota_error_t::ok;
}

fota_error_t EspIdfUpdater::begin(size_t image_size) {
    if (writing_)
        return fota_error_t::busy;
    if (image_size == 0U)
        return fota_error_t::invalid_argument;
    const fota_error_t capacity = check_capacity(image_size);
    if (capacity != fota_error_t::ok)
        return capacity;
    target_ = esp_ota_get_next_update_partition(nullptr);
    if (!target_)
        return fota_error_t::insufficient_capacity;

    const esp_err_t result = esp_ota_begin(target_, image_size, &handle_);
    if (result != ESP_OK) {
        target_ = nullptr;
        return fota_error_t::flash;
    }
    total_ = image_size;
    written_ = 0U;
    writing_ = true;
    finalized_ = false;
    activated_ = false;
    return fota_error_t::ok;
}

fota_error_t EspIdfUpdater::write(fota_byte_span_t data, size_t& written) {
    written = 0U;
    if (!writing_)
        return fota_error_t::invalid_state;
    if (!data.data || data.length == 0U || data.length > total_ - written_) {
        return fota_error_t::invalid_argument;
    }
    const esp_err_t result = esp_ota_write(handle_, data.data, data.length);
    if (result != ESP_OK)
        return fota_error_t::flash;
    written_ += data.length;
    written = data.length;
    return fota_error_t::ok;
}

fota_error_t EspIdfUpdater::finalize() {
    if (!writing_)
        return fota_error_t::invalid_state;
    if (written_ != total_)
        return fota_error_t::invalid_argument;
    const esp_err_t result = esp_ota_end(handle_);
    writing_ = false;
    if (result != ESP_OK) {
        target_ = nullptr;
        return fota_error_t::flash;
    }
    finalized_ = true;
    return fota_error_t::ok;
}

fota_error_t EspIdfUpdater::activate() {
    if (!target_ || !finalized_ || writing_ || activated_) {
        return fota_error_t::invalid_state;
    }
    if (written_ != total_)
        return fota_error_t::invalid_argument;
    if (esp_ota_set_boot_partition(target_) != ESP_OK) {
        return fota_error_t::flash;
    }
    activated_ = true;
    return fota_error_t::ok;
}

fota_error_t EspIdfUpdater::abort() {
    if (activated_)
        return fota_error_t::invalid_state;
    if (writing_) {
        const esp_err_t result = esp_ota_abort(handle_);
        writing_ = false;
        written_ = 0U;
        total_ = 0U;
        finalized_ = false;
        target_ = nullptr;
        return result == ESP_OK ? fota_error_t::ok : fota_error_t::flash;
    }
    target_ = nullptr;
    finalized_ = false;
    written_ = 0U;
    total_ = 0U;
    return fota_error_t::ok;
}

fota_error_t EspIdfUpdater::confirm_healthy() {
    return esp_ota_mark_app_valid_cancel_rollback() == ESP_OK ? fota_error_t::ok
                                                              : fota_error_t::rollback;
}

fota_error_t EspIdfUpdater::reject_and_rollback() {
    if (esp_ota_mark_app_invalid_rollback() != ESP_OK) {
        return fota_error_t::rollback;
    }
    esp_restart();
    return fota_error_t::rollback;
}
} // namespace fota

#endif
