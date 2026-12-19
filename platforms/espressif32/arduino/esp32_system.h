#pragma once

#include "fota/i_system.h"

namespace fota {
#if defined(ESP32) && defined(ARDUINO)
/** @brief ESP32 Arduino/ESP-IDF system, heap, watchdog, and reset adapter. */
class Esp32System : public ISystem {
  public:
    Esp32System();

    fota_error_t get_free_memory(size_t& bytes_out) const override;
    fota_error_t feed_watchdog() override;
    fota_error_t reboot() override;
    fota_error_t mark_running_image_valid() override;
    fota_error_t mark_running_image_invalid() override;
    uint32_t get_reset_reason() const override;

  private:
    bool watchdog_added_;
};
#endif
} // namespace fota
