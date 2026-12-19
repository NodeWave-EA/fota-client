#if defined(ESP32) && defined(ARDUINO)

#include "esp32_system.h"

#include <Arduino.h>
#include <esp_err.h>
#include <esp_heap_caps.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include <esp_task_wdt.h>

namespace fota {
Esp32System::Esp32System() : watchdog_added_(false) {
    esp_task_wdt_config_t config = {
        .timeout_ms = 30000,
        .idle_core_mask = 0,
        .trigger_panic = false,
    };
    if (esp_task_wdt_reconfigure(&config) == ESP_OK &&
        esp_task_wdt_add(nullptr) == ESP_OK) {
        watchdog_added_ = true;
    }
}

fota_error_t Esp32System::get_free_memory(size_t &bytes_out) const {
    bytes_out = static_cast<size_t>(
        heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
    return fota_error_t::ok;
}

fota_error_t Esp32System::feed_watchdog() {
    if (!watchdog_added_) return fota_error_t::not_supported;
    return esp_task_wdt_reset() == ESP_OK
               ? fota_error_t::ok
               : fota_error_t::timeout;
}

fota_error_t Esp32System::reboot() {
    esp_restart();
    return fota_error_t::ok;
}

fota_error_t Esp32System::mark_running_image_valid() {
    return esp_ota_mark_app_valid_cancel_rollback() == ESP_OK
               ? fota_error_t::ok
               : fota_error_t::rollback;
}

fota_error_t Esp32System::mark_running_image_invalid() {
    esp_ota_mark_app_invalid_rollback_and_reboot();
    return fota_error_t::rollback;
}

uint32_t Esp32System::get_reset_reason() const {
    return static_cast<uint32_t>(esp_reset_reason());
}
} // namespace fota

#endif
