#if defined(ESP_PLATFORM) && !defined(ARDUINO)

#include "espidf_storage.h"

namespace fota {
fota_error_t EspIdfStorage::get_size(const char* name, size_t& size_out) {
    size_out = 0U;
    if (!name || name[0] == '\0')
        return fota_error_t::invalid_argument;
    return fota_error_t::not_supported;
}

fota_error_t EspIdfStorage::open(const char* name, bool) {
    if (!name || name[0] == '\0')
        return fota_error_t::invalid_argument;
    return fota_error_t::not_supported;
}

fota_error_t EspIdfStorage::write(fota_byte_span_t data) {
    if (!data.data || data.length == 0U)
        return fota_error_t::invalid_argument;
    return fota_error_t::not_supported;
}

fota_error_t EspIdfStorage::close() {
    return fota_error_t::not_supported;
}

fota_error_t EspIdfStorage::remove(const char* name) {
    if (!name || name[0] == '\0')
        return fota_error_t::invalid_argument;
    return fota_error_t::not_supported;
}
} // namespace fota

#endif
