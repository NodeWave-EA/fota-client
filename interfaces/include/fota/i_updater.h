#pragma once

#include "fota/fota_error.h"
#include "fota/fota_types.h"

#include <stddef.h>

namespace fota {
/** @brief Flash/partition update contract; platform-specific details stay hidden. */
class IUpdater {
  public:
    virtual ~IUpdater() {}

    /** @brief Checks that the target has capacity for @p image_size. */
    virtual fota_error_t check_capacity(size_t image_size) = 0;

    /** @brief Erases/prepares the update target. @pre image_size is nonzero. */
    virtual fota_error_t begin(size_t image_size) = 0;

    /** @brief Writes exactly the supplied image bytes. @post written is incremented only on
     * success. */
    virtual fota_error_t write(fota_byte_span_t data, size_t& written) = 0;

    /** @brief Validates and commits the prepared image without rebooting. */
    virtual fota_error_t finalize() = 0;

    /** @brief Selects the new image for the next boot. @pre finalize() returned ok. */
    virtual fota_error_t activate() = 0;

    /** @brief Aborts an in-progress update and releases the target. */
    virtual fota_error_t abort() = 0;

    /** @brief Confirms the active image as healthy and cancels rollback. */
    virtual fota_error_t confirm_healthy() = 0;

    /** @brief Requests rollback of an unconfirmed image. */
    virtual fota_error_t reject_and_rollback() = 0;
};
} // namespace fota
