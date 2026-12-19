#pragma once

#include "fota/i_storage.h"

namespace fota {
#if defined(ESP32) && defined(ARDUINO)
/** @brief Optional SD staging adapter using native ESP32 FS/SD APIs. */
class Esp32Storage : public IStorage {
  public:
    Esp32Storage();

    fota_error_t get_size(const char* name, size_t& size_out) override;
    fota_error_t open(const char* name, bool append) override;
    fota_error_t write(fota_byte_span_t data) override;
    fota_error_t close() override;
    fota_error_t remove(const char* name) override;

  private:
    char active_name_[128];
    bool active_;
};
#endif
} // namespace fota
