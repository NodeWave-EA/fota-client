#if defined(ESP_PLATFORM) && !defined(ARDUINO)

#include "espidf_system.h"

#include <esp_err.h>
#include <esp_heap_caps.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include <esp_task_wdt.h>

namespace fota {
fota_error_t EspIdfSystem::get_free_memory(size_t& bytes_out) const {
    bytes_out = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    return fota_error_t::ok;
}

fota_error_t EspIdfSystem::feed_watchdog() {
    const esp_err_t result = esp_task_wdt_reset();
    if (result == ESP_OK)
        return fota_error_t::ok;
    if (result == ESP_ERR_NOT_FOUND || result == ESP_ERR_INVALID_STATE) {
        return fota_error_t::not_supported;
    }
    return fota_error_t::timeout;
}

fota_error_t EspIdfSystem::reboot() {
    esp_restart();
    return fota_error_t::ok;
}

fota_error_t EspIdfSystem::mark_running_image_valid() {
    return esp_ota_mark_app_valid_cancel_rollback() == ESP_OK ? fota_error_t::ok
                                                              : fota_error_t::rollback;
}

fota_error_t EspIdfSystem::mark_running_image_invalid() {
    if (esp_ota_mark_app_invalid_rollback() != ESP_OK) {
        return fota_error_t::rollback;
    }
    esp_restart();
    return fota_error_t::rollback;
}

uint32_t EspIdfSystem::get_reset_reason() const {
    return static_cast<uint32_t>(esp_reset_reason());
}
} // namespace fota

#endif
