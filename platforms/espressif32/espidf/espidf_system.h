#pragma once

#include "fota/i_system.h"

#if defined(ESP_PLATFORM) && !defined(ARDUINO)
namespace fota {
/**
 * @brief ESP-IDF heap, task watchdog, reboot, and OTA rollback adapter.
 *
 * Calls are synchronous; reboot and rollback can terminate the current task.
 */
class EspIdfSystem : public ISystem {
  public:
    /** @brief Reports free internal heap bytes. */
    fota_error_t get_free_memory(size_t& bytes_out) const override;
    /** @brief Feeds the current task's watchdog subscription. */
    fota_error_t feed_watchdog() override;
    /** @brief Restarts the device; normally does not return. */
    fota_error_t reboot() override;
    /** @brief Marks the running OTA image valid. */
    fota_error_t mark_running_image_valid() override;
    /** @brief Marks the running OTA image invalid and requests rollback. */
    fota_error_t mark_running_image_invalid() override;
    /** @brief Returns the native ESP reset-reason value. */
    uint32_t get_reset_reason() const override;
};
} // namespace fota
#endif
