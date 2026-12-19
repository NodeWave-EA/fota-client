#if defined(ESP8266) && defined(ARDUINO)

#include "esp8266_storage.h"

namespace fota {
fota_error_t Esp8266Storage::get_size(const char *, size_t &) {
    return fota_error_t::not_supported;
}

fota_error_t Esp8266Storage::open(const char *, bool) {
    return fota_error_t::not_supported;
}

fota_error_t Esp8266Storage::write(fota_byte_span_t) {
    return fota_error_t::not_supported;
}

fota_error_t Esp8266Storage::close() {
    return fota_error_t::not_supported;
}

fota_error_t Esp8266Storage::remove(const char *) {
    return fota_error_t::not_supported;
}
} // namespace fota

#endif
