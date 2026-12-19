#if defined(ESP8266) && defined(ARDUINO)

#include "esp8266_logger.h"

#include <Arduino.h>

namespace fota {
fota_error_t Esp8266Logger::log(fota_log_level_t level, const char* tag, const char* message) {
    if (!tag || !message)
        return fota_error_t::invalid_argument;
    if (level == fota_log_level_t::disabled)
        return fota_error_t::ok;

    Serial.print("[FOTA ");
    switch (level) {
    case fota_log_level_t::error:
        Serial.print("ERROR");
        break;
    case fota_log_level_t::warn:
        Serial.print("WARN");
        break;
    case fota_log_level_t::info:
        Serial.print("INFO");
        break;
    case fota_log_level_t::debug:
        Serial.print("DEBUG");
        break;
    case fota_log_level_t::verbose:
        Serial.print("VERBOSE");
        break;
    case fota_log_level_t::disabled:
        return fota_error_t::ok;
    }
    Serial.println("] message suppressed");
    return fota_error_t::ok;
}
} // namespace fota

#endif
