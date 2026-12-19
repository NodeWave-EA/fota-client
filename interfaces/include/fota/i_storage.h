#pragma once

#include "fota/fota_error.h"
#include "fota/fota_types.h"

#include <stddef.h>
#include <stdint.h>

namespace fota {
/** @brief Optional staged-firmware storage contract. */
class IStorage {
  public:
    virtual ~IStorage() {}

    /** @brief Returns whether a named staged image exists and fits in @p size_out. */
    virtual fota_error_t get_size(const char* name, size_t& size_out) = 0;

    /** @brief Opens or creates a staged image for append or replacement. */
    virtual fota_error_t open(const char* name, bool append) = 0;

    /** @brief Appends data to the active staging file. */
    virtual fota_error_t write(fota_byte_span_t data) = 0;

    /** @brief Flushes and closes the active staged image. */
    virtual fota_error_t close() = 0;

    /** @brief Removes a staged image. @pre name is valid and caller-owned. */
    virtual fota_error_t remove(const char* name) = 0;
};
} // namespace fota
