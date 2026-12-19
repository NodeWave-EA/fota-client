#pragma once

#include "fota/i_system.h"

#if defined(ESP8266) && defined(ARDUINO)
namespace fota {
/** @brief ESP8266 Arduino heap, watchdog, and reboot adapter. */
class Esp8266System : public ISystem {
  public:
    /** @brief Returns free heap bytes. */
    fota_error_t get_free_memory(size_t& bytes_out) const override;
    /** @brief Yields to the ESP8266 software watchdog. */
    fota_error_t feed_watchdog() override;
    /** @brief Requests a platform restart. */
    fota_error_t reboot() override;
    /** @brief Reports not_supported; eboot provides no image confirmation API. */
    fota_error_t mark_running_image_valid() override;
    /** @brief Reports not_supported; eboot provides no rollback API. */
    fota_error_t mark_running_image_invalid() override;
    /** @brief Returns zero because the Arduino core exposes no portable code. */
    uint32_t get_reset_reason() const override;
};
} // namespace fota
#endif
