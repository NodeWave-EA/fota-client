#if defined(ESP8266) && defined(ARDUINO)

#include "esp8266_device.h"

#include <Arduino.h>
#include <cstring>
#include <cstdio>

namespace fota {
namespace {
fota_error_t copy_text(const char *text, char *out, size_t out_size) {
    if (!text || !out || out_size == 0U) {
        return fota_error_t::invalid_argument;
    }
    const size_t length = std::strlen(text);
    if (length >= out_size) return fota_error_t::invalid_argument;
    std::memcpy(out, text, length + 1U);
    return fota_error_t::ok;
}

fota_error_t copy_bytes(const char *text, fota_mutable_span_t out) {
    if (!text || text[0] == '\0') return fota_error_t::not_supported;
    if (!out.data) return fota_error_t::invalid_argument;
    const size_t length = std::strlen(text);
    if (length > out.length) return fota_error_t::invalid_argument;
    std::memcpy(out.data, text, length);
    return fota_error_t::ok;
}
} // namespace

Esp8266Device::Esp8266Device(const char *hardware_model,
                             const char *current_version,
                             const char *auth_credential,
                             bool uses_api_key,
                             const char *trust_anchor_pem)
    : hardware_model_(hardware_model),
      current_version_(current_version),
      auth_credential_(auth_credential),
      trust_anchor_pem_(trust_anchor_pem),
      uses_api_key_(uses_api_key) {}

fota_error_t Esp8266Device::get_device_id(char *out, size_t out_size) const {
    if (!out || out_size < 7U) return fota_error_t::invalid_argument;
    const int written = std::snprintf(
        out, out_size, "%06lx",
        static_cast<unsigned long>(ESP.getChipId()));
    return written == 6 ? fota_error_t::ok : fota_error_t::invalid_argument;
}

fota_error_t Esp8266Device::get_hardware_model(char *out,
                                                size_t out_size) const {
    return copy_text(hardware_model_, out, out_size);
}

fota_error_t Esp8266Device::get_current_version(char *out,
                                                 size_t out_size) const {
    return copy_text(current_version_, out, out_size);
}

fota_error_t Esp8266Device::get_auth_credential(
    fota_mutable_span_t out) const {
    return copy_bytes(auth_credential_, out);
}

fota_error_t Esp8266Device::get_auth_mode(bool &uses_api_key) const {
    uses_api_key = uses_api_key_;
    return fota_error_t::ok;
}

fota_error_t Esp8266Device::get_trust_anchor(fota_mutable_span_t out) const {
    return copy_bytes(trust_anchor_pem_, out);
}
} // namespace fota

#endif
