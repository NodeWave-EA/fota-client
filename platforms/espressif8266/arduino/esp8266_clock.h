#pragma once

#include "fota/i_clock.h"

#if defined(ESP8266) && defined(ARDUINO)
namespace fota {
/** @brief ESP8266 Arduino monotonic and synchronized wall clock. */
class Esp8266Clock : public IClock {
  public:
    /** @brief Starts monotonic millisecond extension from the current uptime. */
    Esp8266Clock();

    /** @brief Returns extended millis(); calls must be serialized. */
    uint64_t now_ms() const override;

    /** @brief Returns synchronized Unix seconds or not_supported before NTP sync. */
    fota_error_t wall_time_seconds(uint64_t& out) const override;

  private:
    mutable uint32_t last_millis_;
    mutable uint64_t elapsed_epochs_;
};
} // namespace fota
#endif
