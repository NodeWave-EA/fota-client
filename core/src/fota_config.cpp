#include "fota/fota_config.h"

namespace fota {
fota_config_t fota_config_defaults() {
    fota_config_t config = {FOTA_CHUNK_SIZE,
                            FOTA_MAX_IMAGE_SIZE,
                            FOTA_HTTP_TIMEOUT_MS,
                            FOTA_DOWNLOAD_TIMEOUT_MS,
                            FOTA_CHECK_INTERVAL_MS,
                            FOTA_RETRY_COUNT,
#if FOTA_REQUIRE_SIGNATURE
                            true,
#else
                            false,
#endif
#if FOTA_ENABLE_STAGING
                            true,
#else
                            false,
#endif
#if FOTA_ENABLE_ROLLBACK
                            true
#else
                            false
#endif
    };
    return config;
}

fota_error_t fota_config_validate(const fota_config_t& config) {
    if (config.chunk_size == 0 || (config.chunk_size & (config.chunk_size - 1U)) != 0U) {
        return fota_error_t::invalid_config;
    }
    if (config.max_image_size == 0 || config.http_timeout_ms == 0 ||
        config.download_timeout_ms == 0 || config.check_interval_ms == 0) {
        return fota_error_t::invalid_config;
    }
    if (config.require_signature == false) {
        return fota_error_t::invalid_config;
    }
    if (config.chunk_size > config.max_image_size) {
        return fota_error_t::invalid_config;
    }
    return fota_error_t::ok;
}
} // namespace fota
