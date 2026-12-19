#include "fota/fota_auth.h"

#include "fota/i_crypto.h"
#include "fota/i_device.h"

#include <cstdio>
#include <cstring>
#include <limits>

namespace fota {
namespace {
bool copy_json_string(const char* json, const char* key, char* out, size_t out_size) {
    if (!json || !key || !out || out_size == 0U)
        return false;

    char marker[96];
    if (std::snprintf(marker, sizeof(marker), "\"%s\"", key) < 0)
        return false;
    const char* key_pos = std::strstr(json, marker);
    if (!key_pos)
        return false;
    const char* colon = std::strchr(key_pos + std::strlen(marker), ':');
    if (!colon)
        return false;
    ++colon;
    while (*colon == ' ' || *colon == '\t')
        ++colon;
    if (*colon != '"')
        return false;
    ++colon;

    size_t length = 0;
    while (*colon && *colon != '"') {
        if (*colon == '\\')
            return false;
        if (length + 1U >= out_size)
            return false;
        out[length++] = *colon++;
    }
    if (*colon != '"')
        return false;
    out[length] = '\0';
    return length > 0U;
}

bool parse_unsigned_field(const char* json, const char* key, uint64_t& out) {
    char marker[96];
    if (std::snprintf(marker, sizeof(marker), "\"%s\"", key) < 0)
        return false;
    const char* key_pos = std::strstr(json, marker);
    if (!key_pos)
        return false;
    const char* colon = std::strchr(key_pos + std::strlen(marker), ':');
    if (!colon)
        return false;
    ++colon;
    while (*colon == ' ' || *colon == '\t')
        ++colon;
    if (*colon < '0' || *colon > '9')
        return false;

    uint64_t value = 0;
    do {
        if (value >
            (std::numeric_limits<uint64_t>::max() - static_cast<uint64_t>(*colon - '0')) / 10U) {
            return false;
        }
        value = value * 10U + static_cast<uint64_t>(*colon - '0');
        ++colon;
    } while (*colon >= '0' && *colon <= '9');
    out = value;
    return true;
}

void json_append_escaped(char* out, size_t out_size, size_t& used, const char* text) {
    if (!text)
        return;
    while (*text && used + 1U < out_size) {
        if (*text == '"' || *text == '\\') {
            if (used + 2U >= out_size) {
                used = out_size;
                return;
            }
            out[used++] = '\\';
        }
        out[used++] = *text++;
    }
}
} // namespace

fota_error_t fota_auth_build_request(const fota_auth_request_t& request, char* out,
                                     size_t out_size) {
    if (!out || out_size == 0U)
        return fota_error_t::invalid_argument;
    const size_t device_id_length = std::strlen(request.device_id);
    if (device_id_length == 0U || device_id_length >= sizeof(request.device_id)) {
        return fota_error_t::invalid_argument;
    }
    for (size_t i = 0; i < device_id_length; ++i) {
        const char value = request.device_id[i];
        if (value < 0x20 || value == '"' || value == '\\') {
            return fota_error_t::invalid_argument;
        }
    }

    char validated_secret[65];
    if (fota_validate_device_secret(request.device_secret, validated_secret,
                                    sizeof(validated_secret)) != fota_error_t::ok) {
        return fota_error_t::invalid_argument;
    }

    size_t used = 0;
    const char prefix[] = "{\"device_id\":\"";
    if (out_size <= sizeof(prefix) + 64U + 64U)
        return fota_error_t::invalid_argument;
    std::memcpy(out + used, prefix, sizeof(prefix) - 1U);
    used += sizeof(prefix) - 1U;
    json_append_escaped(out, out_size, used, request.device_id);
    const char middle[] = "\",\"device_secret\":\"";
    if (used + sizeof(middle) + sizeof(validated_secret) >= out_size) {
        return fota_error_t::invalid_argument;
    }
    std::memcpy(out + used, middle, sizeof(middle) - 1U);
    used += sizeof(middle) - 1U;
    std::memcpy(out + used, validated_secret, 64U);
    used += 64U;
    if (used + 3U > out_size)
        return fota_error_t::invalid_argument;
    out[used++] = '"';
    out[used++] = '}';
    out[used++] = '\0';
    return fota_error_t::ok;
}

fota_error_t fota_auth_parse_response(const char* json, fota_auth_response_t& out) {
    if (!json)
        return fota_error_t::invalid_argument;
    fota_auth_response_t parsed = {{0}, {0}, 0U};

    if (!copy_json_string(json, "token", parsed.token, sizeof(parsed.token))) {
        return fota_error_t::manifest;
    }
    if (!copy_json_string(json, "token_type", parsed.token_type, sizeof(parsed.token_type))) {
        return fota_error_t::manifest;
    }
    if (std::strcmp(parsed.token_type, "Bearer") != 0) {
        return fota_error_t::unauthorized;
    }
    if (!parse_unsigned_field(json, "expires_in", parsed.expires_in) || parsed.expires_in == 0U ||
        parsed.expires_in > 2592000U) {
        return fota_error_t::manifest;
    }
    out = parsed;
    return fota_error_t::ok;
}

fota_error_t fota_auth_resolve_header(const IDevice& device, char* out, size_t out_size) {
    if (!out || out_size == 0U)
        return fota_error_t::invalid_argument;
    bool uses_api_key = false;
    fota_error_t mode_result = device.get_auth_mode(uses_api_key);
    if (mode_result != fota_error_t::ok)
        return mode_result;

    char credential[72] = {0};
    fota_mutable_span_t span = {reinterpret_cast<uint8_t*>(credential), sizeof(credential)};
    fota_error_t credential_result = device.get_auth_credential(span);
    if (credential_result != fota_error_t::ok)
        return credential_result;

    if (uses_api_key) {
        char validated[72];
        fota_error_t result = fota_validate_api_key(credential, validated, sizeof(validated));
        if (result != fota_error_t::ok)
            return result;
        const int length = std::snprintf(out, out_size, "Bearer %s", validated);
        if (length < 0 || static_cast<size_t>(length) >= out_size) {
            return fota_error_t::invalid_argument;
        }
        return fota_error_t::ok;
    }
    return fota_error_t::unauthorized;
}

fota_error_t fota_auth_validate_signing_key(const fota_signing_trust_t& trusted,
                                            const char* fetched_key_id,
                                            const char* fetched_algorithm) {
    if (!fetched_key_id || !fetched_algorithm) {
        return fota_error_t::invalid_argument;
    }
    if (trusted.key_id[0] == '\0' || trusted.algorithm[0] == '\0') {
        return fota_error_t::unauthorized;
    }
    if (std::strcmp(trusted.key_id, fetched_key_id) != 0) {
        return fota_error_t::signature_invalid;
    }
    if (std::strcmp(trusted.algorithm, fetched_algorithm) != 0) {
        return fota_error_t::invalid_argument;
    }
    return fota_error_t::ok;
}
} // namespace fota
