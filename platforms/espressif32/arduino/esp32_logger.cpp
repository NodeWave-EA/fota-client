#if defined(ESP32) && defined(ARDUINO)

#include "esp32_logger.h"

#include <Arduino.h>

namespace fota {
fota_error_t Esp32Logger::log(fota_log_level_t,
                              const char *tag,
                              const char *message) {
    if (!tag || !message) return fota_error_t::invalid_argument;
    Serial.printf("[%s] %s\n", tag, message);
    return fota_error_t::ok;
}
} // namespace fota

#endif
