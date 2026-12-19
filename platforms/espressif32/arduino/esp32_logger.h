#pragma once

#include "fota/i_logger.h"

namespace fota {
#if defined(ESP32) && defined(ARDUINO)
/** @brief ESP32 Arduino serial logger adapter. */
class Esp32Logger : public ILogger {
public:
    fota_error_t log(fota_log_level_t level,
                     const char *tag,
                     const char *message) override;
};
#endif
} // namespace fota
