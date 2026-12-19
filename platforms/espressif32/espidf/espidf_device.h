#pragma once

#include "fota/i_device.h"

#if defined(ESP_PLATFORM) && !defined(ARDUINO)
namespace fota {
/**
 * @brief ESP-IDF device metadata and NVS credential adapter.
 *
 * Metadata strings are copied into instance-owned fixed buffers. NVS must be
 * initialized by the application before credential methods are called.
 * Credential operations are synchronous and not safe for concurrent calls on
 * the same instance; output buffers remain caller-owned.
 */
class EspIdfDevice : public IDevice {
public:
    /** @brief Copies metadata; null or oversized strings leave that field empty. */
    EspIdfDevice(const char *device_id, const char *hardware_model,
                 const char *current_version);

    /** @brief Stores a provisioned API key; never stores signing private keys. */
    fota_error_t store_api_key(const char *api_key);
    /** @brief Stores a provisioned device secret in NVS. */
    fota_error_t store_device_secret(const char *device_secret);
    /** @brief Stores a public PEM trust anchor; private-key PEM is rejected. */
    fota_error_t store_trust_anchor(const char *public_pem);

    /** @brief Copies device ID to caller storage; returns invalid_argument if too small. */
    fota_error_t get_device_id(char *out, size_t out_size) const override;
    /** @brief Copies model to caller storage; returns invalid_argument if too small. */
    fota_error_t get_hardware_model(char *out, size_t out_size) const override;
    /** @brief Copies version to caller storage; returns invalid_argument if too small. */
    fota_error_t get_current_version(char *out, size_t out_size) const override;
    /** @brief Copies the NVS auth credential; may return unauthorized/not_supported. */
    fota_error_t get_auth_credential(fota_mutable_span_t out) const override;
    /** @brief Reports whether an API key or device secret is provisioned. */
    fota_error_t get_auth_mode(bool &uses_api_key) const override;
    /** @brief Copies the public trust anchor; private keys are never returned. */
    fota_error_t get_trust_anchor(fota_mutable_span_t out) const override;

private:
    char device_id_[64];
    char hardware_model_[64];
    char current_version_[32];
};
} // namespace fota
#endif
