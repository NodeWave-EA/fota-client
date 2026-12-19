#pragma once

namespace fota {
/** @brief Compile-time capabilities available to a platform/core pairing. */
struct fota_capabilities_t {
    bool rollback;
    bool staging;
    bool secure_storage;
    bool signature_verification;
};

inline fota_capabilities_t fota_capabilities_default() {
    fota_capabilities_t capabilities = {false, false, false, false};
#if FOTA_ENABLE_ROLLBACK
    capabilities.rollback = true;
#endif
#if FOTA_ENABLE_STAGING
    capabilities.staging = true;
#endif
    capabilities.signature_verification = true;
    return capabilities;
}
} // namespace fota
