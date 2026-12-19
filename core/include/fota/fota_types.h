#pragma once

#include <stddef.h>
#include <stdint.h>

namespace fota {
/** @brief Borrowed read-only byte view; the caller retains ownership. */
struct fota_byte_span_t {
    const uint8_t *data;
    size_t length;
};

/** @brief Caller-provided mutable byte view; the caller retains ownership. */
struct fota_mutable_span_t {
    uint8_t *data;
    size_t length;
};

/** @brief Fixed-size image identity data used across core and platform code. */
struct fota_image_info_t {
    uint32_t major;
    uint32_t minor;
    uint32_t patch;
    uint32_t size;
};
} // namespace fota
