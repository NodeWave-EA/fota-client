#pragma once

#include "fota/i_logger.h"

#if defined(ESP_PLATFORM) && !defined(ARDUINO)
namespace fota {
/**
 * @brief ESP-IDF logger that never emits caller-controlled tag or message text.
 *
 * The interface is unstructured, so caller strings cannot be proven secret-free.
 * Calls are synchronous; input pointers are borrowed and never retained.
 */
class EspIdfLogger : public ILogger {
public:
    /** @brief Emits a fixed marker without logging caller-provided strings. */
    fota_error_t log(fota_log_level_t level,
                     const char *tag,
                     const char *message) override;
};
} // namespace fota
#endif
