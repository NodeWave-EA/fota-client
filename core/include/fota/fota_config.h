#pragma once

#include <stddef.h>
#include <stdint.h>

#include "fota_error.h"

#ifndef FOTA_CHUNK_SIZE
#define FOTA_CHUNK_SIZE 4096
#endif

#ifndef FOTA_MAX_IMAGE_SIZE
#define FOTA_MAX_IMAGE_SIZE (4U * 1024U * 1024U)
#endif

#ifndef FOTA_HTTP_TIMEOUT_MS
#define FOTA_HTTP_TIMEOUT_MS 10000U
#endif

#ifndef FOTA_DOWNLOAD_TIMEOUT_MS
#define FOTA_DOWNLOAD_TIMEOUT_MS 60000U
#endif

#ifndef FOTA_CHECK_INTERVAL_MS
#define FOTA_CHECK_INTERVAL_MS 3600000U
#endif

#ifndef FOTA_RETRY_COUNT
#define FOTA_RETRY_COUNT 3U
#endif

#ifndef FOTA_REQUIRE_SIGNATURE
#define FOTA_REQUIRE_SIGNATURE 1
#endif

#ifndef FOTA_ENABLE_STAGING
#define FOTA_ENABLE_STAGING 0
#endif

#ifndef FOTA_ENABLE_ROLLBACK
#define FOTA_ENABLE_ROLLBACK 1
#endif

namespace fota {
/**
 * @brief Runtime-validated, heap-free SDK configuration.
 *
 * Instances are caller-owned and may be stack or static storage. Pointer fields
 * are not owned or modified by core functions.
 */
struct fota_config_t {
    size_t chunk_size;
    uint32_t max_image_size;
    uint32_t http_timeout_ms;
    uint32_t download_timeout_ms;
    uint32_t check_interval_ms;
    uint32_t retry_count;
    bool require_signature;
    bool enable_staging;
    bool enable_rollback;
};

/** @brief Builds a configuration from compile-time defaults. */
fota_config_t fota_config_defaults();

/**
 * @brief Validates configuration before it can reach FOTA operations.
 * @param config Configuration to validate; must be non-const to remain caller-owned.
 * @return ok if all invariants hold; invalid_config otherwise.
 * @pre `chunk_size` and limits are caller-initialized.
 * @post No fields are modified.
 * @threadsafe Reading only; safe for concurrent calls.
 */
fota_error_t fota_config_validate(const fota_config_t &config);
} // namespace fota
