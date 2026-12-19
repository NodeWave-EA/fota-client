#pragma once

#include "fota/i_clock.h"

#if defined(ESP_PLATFORM) && !defined(ARDUINO)
namespace fota {
/**
 * @brief ESP-IDF monotonic timer and optional synchronized wall-clock adapter.
 *
 * Reads are synchronous and thread-safe; wall time is unavailable until set.
 */
class EspIdfClock : public IClock {
  public:
    /** @brief Returns monotonic milliseconds since boot. */
    uint64_t now_ms() const override;
    /** @brief Returns synchronized Unix seconds or timeout if unavailable. */
    fota_error_t wall_time_seconds(uint64_t& out) const override;
};
} // namespace fota
#endif
