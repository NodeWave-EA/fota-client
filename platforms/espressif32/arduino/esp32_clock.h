#pragma once

#include "fota/i_clock.h"

namespace fota {
#if defined(ESP32) && defined(ARDUINO)
/** @brief ESP32 monotonic clock and synchronized wall-clock adapter. */
class Esp32Clock : public IClock {
  public:
    uint64_t now_ms() const override;
    fota_error_t wall_time_seconds(uint64_t& out) const override;
};
#endif
} // namespace fota
