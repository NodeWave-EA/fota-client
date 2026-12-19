#if defined(ESP_PLATFORM) && !defined(ARDUINO)

#include "espidf_clock.h"

#include <ctime>
#include <esp_timer.h>

namespace fota {
uint64_t EspIdfClock::now_ms() const {
    const int64_t now_us = esp_timer_get_time();
    return now_us < 0 ? 0U : static_cast<uint64_t>(now_us / 1000);
}

fota_error_t EspIdfClock::wall_time_seconds(uint64_t& out) const {
    const std::time_t now = std::time(nullptr);
    if (now <= 0)
        return fota_error_t::timeout;
    out = static_cast<uint64_t>(now);
    return fota_error_t::ok;
}
} // namespace fota

#endif
