#pragma once

#include "fota/fota_error.h"

#include <stddef.h>
#include <stdint.h>

namespace fota {
/** @brief Reboot, watchdog, memory, and running-image validation contract. */
class ISystem {
  public:
    virtual ~ISystem() {}

    /** @brief Returns free heap/runtime memory in bytes. */
    virtual fota_error_t get_free_memory(size_t& bytes_out) const = 0;

    /** @brief Feeds a platform watchdog where supported. */
    virtual fota_error_t feed_watchdog() = 0;

    /** @brief Requests an application reboot. It may never return. */
    virtual fota_error_t reboot() = 0;

    /** @brief Marks the currently running image valid. */
    virtual fota_error_t mark_running_image_valid() = 0;

    /** @brief Marks the running image invalid and requests rollback. */
    virtual fota_error_t mark_running_image_invalid() = 0;

    /** @brief Returns a platform reset-reason code; 0 means unavailable/unknown. */
    virtual uint32_t get_reset_reason() const = 0;
};
} // namespace fota
