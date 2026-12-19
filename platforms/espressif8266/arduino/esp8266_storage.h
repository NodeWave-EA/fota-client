#pragma once

#include "fota/i_storage.h"

#if defined(ESP8266) && defined(ARDUINO)
namespace fota {
/**
 * @brief ESP8266 staging stub; direct streaming OTA is supported instead.
 *
 * All storage operations return not_supported. Do not inject this adapter when
 * staging is required.
 */
class Esp8266Storage : public IStorage {
  public:
    /** @brief Reports no staged image support. */
    fota_error_t get_size(const char* name, size_t& size_out) override;
    /** @brief Reports no staged image support. */
    fota_error_t open(const char* name, bool append) override;
    /** @brief Reports no staged image support. */
    fota_error_t write(fota_byte_span_t data) override;
    /** @brief Reports no staged image support. */
    fota_error_t close() override;
    /** @brief Reports no staged image support. */
    fota_error_t remove(const char* name) override;
};
} // namespace fota
#endif
