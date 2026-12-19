#pragma once

#include "fota/i_storage.h"

#if defined(ESP_PLATFORM) && !defined(ARDUINO)
namespace fota {
/**
 * @brief Optional storage adapter stub; all operations report not_supported.
 *
 * No storage backend is mounted or owned by this adapter. Calls are
 * synchronous, have no retained buffers, and do not block on I/O.
 */
class EspIdfStorage : public IStorage {
  public:
    /** @brief Reports optional staging as unavailable. */
    fota_error_t get_size(const char* name, size_t& size_out) override;
    /** @brief Reports optional staging as unavailable. */
    fota_error_t open(const char* name, bool append) override;
    /** @brief Reports optional staging as unavailable. */
    fota_error_t write(fota_byte_span_t data) override;
    /** @brief Reports optional staging as unavailable. */
    fota_error_t close() override;
    /** @brief Reports optional staging as unavailable. */
    fota_error_t remove(const char* name) override;
};
} // namespace fota
#endif
