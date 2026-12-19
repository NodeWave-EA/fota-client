#pragma once

#include "fota_error.h"

#include <stddef.h>
#include <stdint.h>

namespace fota {
/** @brief Parsed strict SemVer value with no suffix or heap-backed representation. */
struct fota_semver_t {
    uint32_t major;
    uint32_t minor;
    uint32_t patch;
};

/**
 * @brief Parses an exact `major.minor.patch` SemVer string.
 *
 * Leading `v` is rejected. Prerelease/build suffixes are rejected. Leading
 * zeroes are rejected except the single digit zero. Overflow and malformed
 * separators are rejected.
 *
 * @param text Null-terminated input string.
 * @param length Length of text, excluding a terminator.
 * @param out Parsed result; unmodified on failure.
 * @return ok only for a strict valid version.
 */
fota_error_t fota_version_parse(const char* text, size_t length, fota_semver_t& out);

/**
 * @brief Compares two already parsed versions.
 * @return negative if left is older, zero if equal, positive if left is newer.
 */
int fota_version_compare(const fota_semver_t& left, const fota_semver_t& right);
} // namespace fota
