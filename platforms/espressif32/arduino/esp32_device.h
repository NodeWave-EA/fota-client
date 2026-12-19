#pragma once

#include "fota/i_device.h"

namespace fota {
#if defined(ESP32) && defined(ARDUINO)
/**
 * @brief ESP32 Arduino NVS-backed IDevice adapter.
 *
 * Credentials are read from the `fota_sec` NVS namespace. Private signing keys
 * must remain platform-owned and are never copied by this interface. NVS must
 * be placed in an encrypted flash partition when secure storage is required.
 */
class Esp32Device : public IDevice {
public:
    Esp32Device();

    /** @brief Stores a one-time API key in read-only NVS namespace. */
    fota_error_t store_api_key(const char *api_key);

    /** @brief Stores a 64-hex device secret in read-only NVS namespace. */
    fota_error_t store_device_secret(const char *device_secret);

    /** @brief Stores an exchanged Device-JWT with a caller-chosen TTL. */
    fota_error_t store_device_token(const char *token);

    /** @brief Stores a provisioned firmware public-key ID and PEM trust anchor. */
    fota_error_t store_signing_trust(const char *key_id,
                                     const char *algorithm,
                                     const char *public_pem);

    fota_error_t get_device_id(char *out, size_t out_size) const override;
    fota_error_t get_hardware_model(char *out, size_t out_size) const override;
    fota_error_t get_current_version(char *out, size_t out_size) const override;
    fota_error_t get_auth_credential(fota_mutable_span_t out) const override;
    fota_error_t get_auth_mode(bool &uses_api_key) const override;
    fota_error_t get_trust_anchor(fota_mutable_span_t out) const override;

private:
    char device_id_[64];
    char hardware_model_[64];
    char current_version_[32];
};
#endif
} // namespace fota
