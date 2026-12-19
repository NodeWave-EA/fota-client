#pragma once

#include <stdint.h>

#include "fota/fota_error.h"

namespace fota {
/** @brief Compile-time filterable log severity. */
enum class fota_log_level_t : uint8_t {
    error,
    warn,
    info,
    debug,
    verbose,
    disabled
};

/**
 * @brief Optional logging sink.
 *
 * Implementations must not retain message pointers. Calls are synchronous and
 * must return quickly; the core must remain functional if logging fails.
 */
class ILogger {
public:
    virtual ~ILogger() {}

    /** @brief Emits a preformatted, null-terminated message. @param tag Borrowed. */
    virtual fota_error_t log(fota_log_level_t level, const char *tag,
                             const char *message) = 0;
};
} // namespace fota
