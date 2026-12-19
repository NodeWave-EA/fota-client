#pragma once

#include "fota/fota_error.h"

#include <stdint.h>

namespace fota {
/** @brief Monotonic timing and optional wall-clock contract. */
class IClock {
  public:
    virtual ~IClock() {}

    /** @brief Returns monotonic milliseconds without platform epoch assumptions. */
    virtual uint64_t now_ms() const = 0;

    /**
     * @brief Returns Unix seconds if the platform clock is synchronized.
     * @param out Receives seconds; unchanged on failure.
     */
    virtual fota_error_t wall_time_seconds(uint64_t& out) const = 0;
};
} // namespace fota
