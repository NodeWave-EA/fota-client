#if defined(ESP8266) && defined(ARDUINO)

#include "esp8266_system.h"

#include <Arduino.h>

namespace fota {
fota_error_t Esp8266System::get_free_memory(size_t &bytes_out) const {
    bytes_out = ESP.getFreeHeap();
    return fota_error_t::ok;
}

fota_error_t Esp8266System::feed_watchdog() {
    yield();
    return fota_error_t::ok;
}

fota_error_t Esp8266System::reboot() {
    ESP.restart();
    return fota_error_t::ok;
}

fota_error_t Esp8266System::mark_running_image_valid() {
    return fota_error_t::not_supported;
}

fota_error_t Esp8266System::mark_running_image_invalid() {
    return fota_error_t::not_supported;
}

uint32_t Esp8266System::get_reset_reason() const {
    return 0U;
}
} // namespace fota

#endif
