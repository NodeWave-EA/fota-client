#if defined(ESP32) && defined(ARDUINO)

#include "esp32_device.h"

#include <Preferences.h>
#include <cstring>

namespace fota {
Esp32Device::Esp32Device() {
    std::memset(device_id_, 0, sizeof(device_id_));
    std::memset(hardware_model_, 0, sizeof(hardware_model_));
    std::memset(current_version_, 0, sizeof(current_version_));

    Preferences preferences;
    if (!preferences.begin("fota_sec", true)) return;
    preferences.getString("device_id", device_id_, sizeof(device_id_));
    preferences.getString("hardware", hardware_model_, sizeof(hardware_model_));
    preferences.getString("version", current_version_, sizeof(current_version_));
    preferences.end();
}

fota_error_t Esp32Device::store_api_key(const char *api_key) {
    if (!api_key) return fota_error_t::invalid_argument;
    Preferences preferences;
    if (!preferences.begin("fota_sec", false)) return fota_error_t::storage;
    const size_t written = preferences.putString("api_key", api_key);
    preferences.end();
    return written == std::strlen(api_key) ? fota_error_t::ok : fota_error_t::storage;
}

fota_error_t Esp32Device::store_device_secret(const char *device_secret) {
    if (!device_secret) return fota_error_t::invalid_argument;
    Preferences preferences;
    if (!preferences.begin("fota_sec", false)) return fota_error_t::storage;
    const size_t written = preferences.putString("device_secret", device_secret);
    preferences.end();
    return written == std::strlen(device_secret) ? fota_error_t::ok : fota_error_t::storage;
}

fota_error_t Esp32Device::store_device_token(const char *token) {
    if (!token) return fota_error_t::invalid_argument;
    Preferences preferences;
    if (!preferences.begin("fota_sec", false)) return fota_error_t::storage;
    const size_t written = preferences.putString("device_token", token);
    preferences.end();
    return written == std::strlen(token) ? fota_error_t::ok : fota_error_t::storage;
}

fota_error_t Esp32Device::store_signing_trust(const char *key_id,
                                               const char *algorithm,
                                               const char *public_pem) {
    if (!key_id || !algorithm || !public_pem) return fota_error_t::invalid_argument;
    Preferences preferences;
    if (!preferences.begin("fota_sec", false)) return fota_error_t::storage;
    const bool ok =
        preferences.putString("sign_key_id", key_id) == std::strlen(key_id) &&
        preferences.putString("sign_algo", algorithm) == std::strlen(algorithm) &&
        preferences.putString("sign_pubkey", public_pem) == std::strlen(public_pem);
    preferences.end();
    return ok ? fota_error_t::ok : fota_error_t::storage;
}

fota_error_t Esp32Device::get_device_id(char *out, size_t out_size) const {
    if (!out || out_size == 0U) return fota_error_t::invalid_argument;
    if (device_id_[0] == '\0') return fota_error_t::not_supported;
    const size_t length = std::strlen(device_id_);
    if (length + 1U > out_size) return fota_error_t::invalid_argument;
    std::memcpy(out, device_id_, length + 1U);
    return fota_error_t::ok;
}

fota_error_t Esp32Device::get_hardware_model(char *out, size_t out_size) const {
    if (!out || out_size == 0U) return fota_error_t::invalid_argument;
    if (hardware_model_[0] == '\0') return fota_error_t::not_supported;
    const size_t length = std::strlen(hardware_model_);
    if (length + 1U > out_size) return fota_error_t::invalid_argument;
    std::memcpy(out, hardware_model_, length + 1U);
    return fota_error_t::ok;
}

fota_error_t Esp32Device::get_current_version(char *out, size_t out_size) const {
    if (!out || out_size == 0U) return fota_error_t::invalid_argument;
    if (current_version_[0] == '\0') return fota_error_t::not_supported;
    const size_t length = std::strlen(current_version_);
    if (length + 1U > out_size) return fota_error_t::invalid_argument;
    std::memcpy(out, current_version_, length + 1U);
    return fota_error_t::ok;
}

fota_error_t Esp32Device::get_auth_credential(fota_mutable_span_t out) const {
    if (!out.data || out.length == 0U) return fota_error_t::invalid_argument;
    Preferences preferences;
    if (!preferences.begin("fota_sec", true)) return fota_error_t::storage;

    size_t length = preferences.getString("api_key",
                                          reinterpret_cast<char *>(out.data),
                                          out.length);
    if (length == 0U) {
        length = preferences.getString("device_secret",
                                       reinterpret_cast<char *>(out.data),
                                       out.length);
    }
    preferences.end();
    if (length == 0U) return fota_error_t::unauthorized;
    return fota_error_t::ok;
}

fota_error_t Esp32Device::get_auth_mode(bool &uses_api_key) const {
    Preferences preferences;
    if (!preferences.begin("fota_sec", true)) return fota_error_t::storage;
    const size_t api_key_length = preferences.getStringLength("api_key");
    const size_t secret_length = preferences.getStringLength("device_secret");
    preferences.end();
    if (api_key_length > 0U) {
        uses_api_key = true;
        return fota_error_t::ok;
    }
    if (secret_length > 0U) {
        uses_api_key = false;
        return fota_error_t::ok;
    }
    return fota_error_t::unauthorized;
}

fota_error_t Esp32Device::get_trust_anchor(fota_mutable_span_t out) const {
    if (!out.data || out.length == 0U) return fota_error_t::invalid_argument;
    Preferences preferences;
    if (!preferences.begin("fota_sec", true)) return fota_error_t::storage;
    const size_t length = preferences.getString("sign_pubkey",
                                                reinterpret_cast<char *>(out.data),
                                                out.length);
    preferences.end();
    if (length == 0U) return fota_error_t::not_supported;
    return fota_error_t::ok;
}
} // namespace fota

#endif
