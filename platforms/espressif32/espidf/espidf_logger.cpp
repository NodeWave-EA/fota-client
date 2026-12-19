#if defined(ESP_PLATFORM) && !defined(ARDUINO)

#include "espidf_logger.h"

#include <esp_log.h>

namespace fota {
fota_error_t EspIdfLogger::log(fota_log_level_t level,
                               const char *tag,
                               const char *message) {
    if (!tag || !message) return fota_error_t::invalid_argument;
    esp_log_level_t native_level;
    switch (level) {
        case fota_log_level_t::error: native_level = ESP_LOG_ERROR; break;
        case fota_log_level_t::warn: native_level = ESP_LOG_WARN; break;
        case fota_log_level_t::info: native_level = ESP_LOG_INFO; break;
        case fota_log_level_t::debug: native_level = ESP_LOG_DEBUG; break;
        case fota_log_level_t::verbose: native_level = ESP_LOG_VERBOSE; break;
        case fota_log_level_t::disabled: return fota_error_t::ok;
        default: return fota_error_t::invalid_argument;
    }
    esp_log_write(native_level, "fota", "%s",
                  "[message suppressed by secret policy]");
    return fota_error_t::ok;
}
} // namespace fota

#endif
