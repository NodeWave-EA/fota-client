#pragma once

#include <stdint.h>

namespace fota {
/**
 * @brief Typed SDK result code.
 *
 * Values with a negative value denote failure. No error code contains
 * platform-specific meaning; adapters translate native errors to these values.
 */
enum class fota_error_t : int16_t {
    ok = 0,
    no_update = 1,
    cancelled = 2,
    invalid_argument = -1,
    invalid_version = -2,
    invalid_config = -3,
    invalid_state = -4,
    transport = -5,
    timeout = -6,
    unauthorized = -7,
    manifest = -8,
    hash_mismatch = -9,
    signature_invalid = -10,
    crypto = -11,
    storage = -12,
    flash = -13,
    insufficient_capacity = -14,
    rollback = -15,
    busy = -16,
    not_supported = -17,
    internal = -18
};

/** @brief Returns true only for negative typed failure codes. */
inline bool fota_error_is_failure(fota_error_t error) {
    return static_cast<int16_t>(error) < 0;
}
} // namespace fota
