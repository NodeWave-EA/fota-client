#include "fota/fota_identity.h"

#include <cstring>

namespace fota {
namespace {
bool is_hex(char value) {
    return (value >= '0' && value <= '9') || (value >= 'a' && value <= 'f') ||
           (value >= 'A' && value <= 'F');
}

bool copy_if_valid(const char* input, char* out, size_t out_size, size_t input_length,
                   size_t required_length) {
    if (!input || !out || out_size < required_length || input_length != required_length - 1U) {
        return false;
    }
    for (size_t i = 0; i < input_length; ++i) {
        if (!is_hex(input[i]))
            return false;
    }
    std::memcpy(out, input, input_length);
    out[input_length] = '\0';
    return true;
}
} // namespace

fota_error_t fota_validate_device_secret(const char* secret, char* out, size_t out_size) {
    if (!secret)
        return fota_error_t::invalid_argument;
    const size_t length = std::strlen(secret);
    if (length != 64U)
        return fota_error_t::invalid_argument;
    if (!copy_if_valid(secret, out, out_size, length, 65U)) {
        return fota_error_t::invalid_argument;
    }
    return fota_error_t::ok;
}

fota_error_t fota_validate_api_key(const char* api_key, char* out, size_t out_size) {
    if (!api_key)
        return fota_error_t::invalid_argument;
    const size_t length = std::strlen(api_key);
    if (length < 7U || std::memcmp(api_key, "fota_d_", 7U) != 0) {
        return fota_error_t::invalid_argument;
    }
    if (length != 71U || out_size < 72U)
        return fota_error_t::invalid_argument;
    for (size_t i = 7U; i < length; ++i) {
        if (!is_hex(api_key[i]))
            return fota_error_t::invalid_argument;
    }
    std::memcpy(out, api_key, length);
    out[length] = '\0';
    return fota_error_t::ok;
}

fota_error_t fota_validate_identity(const fota_device_identity_t& identity) {
    if (identity.device_id[0] == '\0' || identity.hardware_model[0] == '\0' ||
        identity.current_version[0] == '\0') {
        return fota_error_t::invalid_argument;
    }
    return fota_error_t::ok;
}
} // namespace fota
