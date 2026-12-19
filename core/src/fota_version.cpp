#include "fota/fota_version.h"

#include <limits>

namespace fota {
namespace {
bool parse_component(const char* text, size_t length, size_t& position, uint32_t& value) {
    if (position >= length)
        return false;

    const size_t start = position;
    if (text[position] == '0') {
        ++position;
        if (position < length && text[position] >= '0' && text[position] <= '9') {
            return false;
        }
    }

    uint64_t parsed = 0;
    while (position < length && text[position] >= '0' && text[position] <= '9') {
        parsed = parsed * 10U + static_cast<uint32_t>(text[position] - '0');
        if (parsed > UINT32_MAX)
            return false;
        ++position;
    }
    if (position == start)
        return false;
    value = static_cast<uint32_t>(parsed);
    return true;
}
} // namespace

fota_error_t fota_version_parse(const char* text, size_t length, fota_semver_t& out) {
    if (!text || length == 0)
        return fota_error_t::invalid_version;

    size_t position = 0;
    fota_semver_t parsed = {0U, 0U, 0U};
    if (!parse_component(text, length, position, parsed.major))
        return fota_error_t::invalid_version;
    if (position >= length || text[position++] != '.')
        return fota_error_t::invalid_version;
    if (!parse_component(text, length, position, parsed.minor))
        return fota_error_t::invalid_version;
    if (position >= length || text[position++] != '.')
        return fota_error_t::invalid_version;
    if (!parse_component(text, length, position, parsed.patch))
        return fota_error_t::invalid_version;
    if (position != length)
        return fota_error_t::invalid_version;

    out = parsed;
    return fota_error_t::ok;
}

int fota_version_compare(const fota_semver_t& left, const fota_semver_t& right) {
    if (left.major != right.major)
        return left.major > right.major ? 1 : -1;
    if (left.minor != right.minor)
        return left.minor > right.minor ? 1 : -1;
    if (left.patch != right.patch)
        return left.patch > right.patch ? 1 : -1;
    return 0;
}
} // namespace fota
