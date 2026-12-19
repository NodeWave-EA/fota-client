#pragma once

#include "fota/i_logger.h"

#if defined(ESP8266) && defined(ARDUINO)
namespace fota {
/** @brief ESP8266 Serial logger that suppresses unstructured message contents. */
class Esp8266Logger : public ILogger {
public:
    /** @brief Emits a fixed, non-secret marker for enabled log levels. */
    fota_error_t log(fota_log_level_t level,
                     const char *tag,
                     const char *message) override;
};
} // namespace fota
#endif
