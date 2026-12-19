#if defined(ESP32) && defined(ARDUINO)

#include "esp32_clock.h"

#include <Arduino.h>
#include <ctime>
#include <esp_timer.h>

namespace fota {
uint64_t Esp32Clock::now_ms() const {
    return static_cast<uint64_t>(esp_timer_get_time() / 1000LL);
}

fota_error_t Esp32Clock::wall_time_seconds(uint64_t& out) const {
    const time_t now = std::time(nullptr);
    if (now <= 0)
        return fota_error_t::timeout;
    out = static_cast<uint64_t>(now);
    return fota_error_t::ok;
}
} // namespace fota

#endif
