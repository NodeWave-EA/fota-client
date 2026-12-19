#if defined(ESP32) && defined(ARDUINO)

#include "esp32_storage.h"

#include <SD.h>
#include <cstring>

namespace fota {
Esp32Storage::Esp32Storage() : active_(false) {
    std::memset(active_name_, 0, sizeof(active_name_));
}

fota_error_t Esp32Storage::get_size(const char* name, size_t& size_out) {
    size_out = 0U;
    if (!name || name[0] == '\0')
        return fota_error_t::invalid_argument;
    if (!SD.exists(name))
        return fota_error_t::storage;
    File file = SD.open(name, FILE_READ);
    if (!file)
        return fota_error_t::storage;
    size_out = static_cast<size_t>(file.size());
    file.close();
    return fota_error_t::ok;
}

fota_error_t Esp32Storage::open(const char* name, bool append) {
    if (!name || name[0] == '\0')
        return fota_error_t::invalid_argument;
    if (active_)
        (void)close();
    if (!append && SD.exists(name) && !SD.remove(name)) {
        return fota_error_t::storage;
    }
    if (std::strlen(name) >= sizeof(active_name_)) {
        return fota_error_t::invalid_argument;
    }
    std::strcpy(active_name_, name);
    active_ = true;
    return fota_error_t::ok;
}

fota_error_t Esp32Storage::write(fota_byte_span_t data) {
    if (!active_ || !data.data || data.length == 0U) {
        return fota_error_t::invalid_argument;
    }
    File file = SD.open(active_name_, FILE_APPEND);
    if (!file)
        return fota_error_t::storage;
    const size_t written = file.write(data.data, data.length);
    file.close();
    if (written != data.length)
        return fota_error_t::storage;
    return fota_error_t::ok;
}

fota_error_t Esp32Storage::close() {
    active_ = false;
    active_name_[0] = '\0';
    return fota_error_t::ok;
}

fota_error_t Esp32Storage::remove(const char* name) {
    if (!name || name[0] == '\0')
        return fota_error_t::invalid_argument;
    if (active_ && std::strcmp(active_name_, name) == 0) {
        active_ = false;
        active_name_[0] = '\0';
    }
    return SD.remove(name) ? fota_error_t::ok : fota_error_t::storage;
}
} // namespace fota

#endif
