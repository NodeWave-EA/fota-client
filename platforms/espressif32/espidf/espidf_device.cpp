#if defined(ESP_PLATFORM) && !defined(ARDUINO)

#include "espidf_device.h"

#include <nvs.h>
#include <cstring>

namespace fota {
namespace {
const char kNamespace[] = "fota_sec";

bool is_hex_string(const char *value, size_t expected_length) {
    if (!value || std::strlen(value) != expected_length) return false;
    for (size_t i = 0; i < expected_length; ++i) {
        const char c = value[i];
        if (!((c >= '0' && c <= '9') ||
              (c >= 'a' && c <= 'f') ||
              (c >= 'A' && c <= 'F'))) {
            return false;
        }
    }
    return true;
}

bool valid_api_key(const char *value) {
    return value && std::strlen(value) == 71U &&
           std::memcmp(value, "fota_d_", 7U) == 0 &&
           is_hex_string(value + 7U, 64U);
}

fota_error_t copy_string(const char *source, char *out, size_t out_size) {
    if (!source || !out || out_size == 0U) return fota_error_t::invalid_argument;
    const size_t length = std::strlen(source);
    if (length + 1U > out_size) return fota_error_t::invalid_argument;
    std::memcpy(out, source, length + 1U);
    return fota_error_t::ok;
}

fota_error_t write_nvs_string(const char *key, const char *value) {
    if (!key || !value || value[0] == '\0') return fota_error_t::invalid_argument;
    nvs_handle_t handle;
    if (nvs_open(kNamespace, NVS_READWRITE, &handle) != ESP_OK) {
        return fota_error_t::storage;
    }
    esp_err_t result = nvs_set_str(handle, key, value);
    if (result == ESP_OK) result = nvs_commit(handle);
    nvs_close(handle);
    return result == ESP_OK ? fota_error_t::ok : fota_error_t::storage;
}

fota_error_t read_nvs_string(const char *key, char *out, size_t out_size) {
    if (!key || !out || out_size == 0U) return fota_error_t::invalid_argument;
    out[0] = '\0';
    nvs_handle_t handle;
    if (nvs_open(kNamespace, NVS_READONLY, &handle) != ESP_OK) {
        return fota_error_t::storage;
    }
    size_t required = 0U;
    esp_err_t result = nvs_get_str(handle, key, nullptr, &required);
    if (result == ESP_OK && required > out_size) {
        result = ESP_ERR_NVS_INVALID_LENGTH;
    }
    if (result == ESP_OK) result = nvs_get_str(handle, key, out, &required);
    nvs_close(handle);
    if (result == ESP_ERR_NVS_NOT_FOUND) return fota_error_t::not_supported;
    if (result != ESP_OK) return fota_error_t::storage;
    return fota_error_t::ok;
}

} // namespace

EspIdfDevice::EspIdfDevice(const char *device_id,
                           const char *hardware_model,
                           const char *current_version)
    : device_id_{0}, hardware_model_{0}, current_version_{0} {
    (void)copy_string(device_id, device_id_, sizeof(device_id_));
    (void)copy_string(hardware_model, hardware_model_, sizeof(hardware_model_));
    (void)copy_string(current_version, current_version_,
                      sizeof(current_version_));
}

fota_error_t EspIdfDevice::store_api_key(const char *api_key) {
    if (!valid_api_key(api_key)) return fota_error_t::invalid_argument;
    return write_nvs_string("api_key", api_key);
}

fota_error_t EspIdfDevice::store_device_secret(const char *device_secret) {
    if (!is_hex_string(device_secret, 64U)) {
        return fota_error_t::invalid_argument;
    }
    return write_nvs_string("device_secret", device_secret);
}

fota_error_t EspIdfDevice::store_trust_anchor(const char *public_pem) {
    if (!public_pem ||
        std::strstr(public_pem, "-----BEGIN PUBLIC KEY-----") == nullptr ||
        std::strstr(public_pem, "PRIVATE KEY") != nullptr) {
        return fota_error_t::invalid_argument;
    }
    return write_nvs_string("trust_anchor", public_pem);
}

fota_error_t EspIdfDevice::get_device_id(char *out, size_t out_size) const {
    return copy_string(device_id_, out, out_size);
}

fota_error_t EspIdfDevice::get_hardware_model(char *out,
                                               size_t out_size) const {
    return copy_string(hardware_model_, out, out_size);
}

fota_error_t EspIdfDevice::get_current_version(char *out,
                                                size_t out_size) const {
    return copy_string(current_version_, out, out_size);
}

fota_error_t EspIdfDevice::get_auth_credential(fota_mutable_span_t out) const {
    if (!out.data || out.length == 0U) return fota_error_t::invalid_argument;
    char *value = reinterpret_cast<char *>(out.data);
    fota_error_t result =
        read_nvs_string("api_key", value, out.length);
    if (result == fota_error_t::ok) {
        if (valid_api_key(value)) return fota_error_t::ok;
        std::memset(value, 0, out.length);
        return fota_error_t::unauthorized;
    }
    if (result == fota_error_t::not_supported) {
        result = read_nvs_string("device_secret", value, out.length);
        if (result == fota_error_t::ok && !is_hex_string(value, 64U)) {
            std::memset(value, 0, out.length);
            return fota_error_t::unauthorized;
        }
    }
    if (result == fota_error_t::not_supported) return fota_error_t::unauthorized;
    return result;
}

fota_error_t EspIdfDevice::get_auth_mode(bool &uses_api_key) const {
    char credential[72];
    fota_error_t result =
        read_nvs_string("api_key", credential, sizeof(credential));
    if (result == fota_error_t::ok) {
        if (!valid_api_key(credential)) return fota_error_t::unauthorized;
        uses_api_key = true;
        return fota_error_t::ok;
    }
    if (result != fota_error_t::not_supported) return result;
    result = read_nvs_string("device_secret", credential, sizeof(credential));
    if (result == fota_error_t::ok && is_hex_string(credential, 64U)) {
        uses_api_key = false;
        return fota_error_t::ok;
    }
    if (result != fota_error_t::not_supported &&
        result != fota_error_t::ok) return result;
    return fota_error_t::unauthorized;
}

fota_error_t EspIdfDevice::get_trust_anchor(fota_mutable_span_t out) const {
    if (!out.data || out.length == 0U) return fota_error_t::invalid_argument;
    return read_nvs_string(
        "trust_anchor", reinterpret_cast<char *>(out.data), out.length);
}
} // namespace fota

#endif
