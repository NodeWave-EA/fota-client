#if defined(ESP8266) && defined(ARDUINO)

#include "esp8266_clock.h"

#include <Arduino.h>
#include <time.h>

namespace fota {
Esp8266Clock::Esp8266Clock()
    : last_millis_(millis()), elapsed_epochs_(0U) {}

uint64_t Esp8266Clock::now_ms() const {
    const uint32_t current_millis = millis();
    if (current_millis < last_millis_) {
        elapsed_epochs_ += (static_cast<uint64_t>(1U) << 32U);
    }
    last_millis_ = current_millis;
    return elapsed_epochs_ + current_millis;
}

fota_error_t Esp8266Clock::wall_time_seconds(uint64_t &out) const {
    const time_t current_time = time(nullptr);
    if (current_time < static_cast<time_t>(1609459200)) {
        return fota_error_t::not_supported;
    }
    out = static_cast<uint64_t>(current_time);
    return fota_error_t::ok;
}
} // namespace fota

#endif
