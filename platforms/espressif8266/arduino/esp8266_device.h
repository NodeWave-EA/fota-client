#pragma once

#include "fota/i_device.h"

#if defined(ESP8266) && defined(ARDUINO)
namespace fota {
/**
 * @brief ESP8266 chip identity and borrowed provisioning metadata.
 *
 * Constructor strings remain caller-owned and must outlive this adapter.
 */
class Esp8266Device : public IDevice {
public:
    /** @brief Borrows device metadata, credential, and CA PEM strings. */
    Esp8266Device(const char *hardware_model,
                  const char *current_version,
                  const char *auth_credential,
                  bool uses_api_key,
                  const char *trust_anchor_pem);

    /** @brief Copies the ESP8266 chip ID as six lowercase hexadecimal digits. */
    fota_error_t get_device_id(char *out, size_t out_size) const override;
    /** @brief Copies the configured hardware model. */
    fota_error_t get_hardware_model(char *out, size_t out_size) const override;
    /** @brief Copies the configured firmware version. */
    fota_error_t get_current_version(char *out, size_t out_size) const override;
    /** @brief Copies the provisioned credential bytes into caller storage. */
    fota_error_t get_auth_credential(fota_mutable_span_t out) const override;
    /** @brief Returns the configured API-key versus device-secret mode. */
    fota_error_t get_auth_mode(bool &uses_api_key) const override;
    /** @brief Copies the configured public CA PEM into caller storage. */
    fota_error_t get_trust_anchor(fota_mutable_span_t out) const override;

private:
    const char *hardware_model_;
    const char *current_version_;
    const char *auth_credential_;
    const char *trust_anchor_pem_;
    bool uses_api_key_;
};
} // namespace fota
#endif
