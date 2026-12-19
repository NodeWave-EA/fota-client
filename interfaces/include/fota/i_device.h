#pragma once

#include "fota/fota_error.h"
#include "fota/fota_types.h"

#include <stddef.h>

namespace fota {
/** @brief Device identity and credential access contract. */
class IDevice {
  public:
    virtual ~IDevice() {}

    /** @brief Copies the unique device ID into caller-owned output. */
    virtual fota_error_t get_device_id(char* out, size_t out_size) const = 0;

    /** @brief Copies the hardware model into caller-owned output. */
    virtual fota_error_t get_hardware_model(char* out, size_t out_size) const = 0;

    /** @brief Copies the current firmware SemVer into caller-owned output. */
    virtual fota_error_t get_current_version(char* out, size_t out_size) const = 0;

    /** @brief Copies a private credential or authorization value into caller-owned output. */
    virtual fota_error_t get_auth_credential(fota_mutable_span_t out) const = 0;

    /**
     * @brief Reports whether the installed auth credential is an API key or a
     * Device-JWT secret.
     */
    virtual fota_error_t get_auth_mode(bool& uses_api_key) const = 0;

    /**
     * @brief Copies a trust anchor or public key into caller-owned output.
     * @return ok or not_supported when secure device storage is unavailable.
     */
    virtual fota_error_t get_trust_anchor(fota_mutable_span_t out) const = 0;
};
} // namespace fota
