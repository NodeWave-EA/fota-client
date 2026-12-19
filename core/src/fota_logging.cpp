#include "fota/fota_logging.h"

#include <cstdio>
#include <cstring>

namespace fota {
namespace {
bool contains_ci(const char *text, const char *needle) {
    if (!text || !needle) return false;
    const size_t text_length = std::strlen(text);
    const size_t needle_length = std::strlen(needle);
    if (needle_length == 0U || text_length < needle_length) return false;
    for (size_t i = 0; i <= text_length - needle_length; ++i) {
        bool match = true;
        for (size_t j = 0; j < needle_length; ++j) {
            char a = text[i + j];
            char b = needle[j];
            if (a >= 'A' && a <= 'Z') a = static_cast<char>(a - 'A' + 'a');
            if (b >= 'A' && b <= 'Z') b = static_cast<char>(b - 'A' + 'a');
            if (a != b) {
                match = false;
                break;
            }
        }
        if (match) return true;
    }
    return false;
}

bool secret_marker(const char *text) {
    return contains_ci(text, "authorization") ||
           contains_ci(text, "bearer ") ||
           contains_ci(text, "device_secret") ||
           contains_ci(text, "api_key") ||
           contains_ci(text, "private_key") ||
           contains_ci(text, "private key") ||
           contains_ci(text, "-----begin");
}
} // namespace

fota_error_t fota_log_redact(const char *tag,
                             const char *message,
                             char *out,
                             size_t out_size) {
    if (!out || out_size == 0U) return fota_error_t::invalid_argument;
    out[0] = '\0';
    if (!message) return fota_error_t::invalid_argument;

    if (secret_marker(tag) || secret_marker(message)) {
        if (out_size < 12U) return fota_error_t::invalid_argument;
        std::snprintf(out, out_size, "[REDACTED]");
        return fota_error_t::ok;
    }

    const size_t length = std::strlen(message);
    if (length + 1U > out_size) return fota_error_t::invalid_argument;
    std::memcpy(out, message, length + 1U);
    return fota_error_t::ok;
}

fota_error_t fota_log_emit(ILogger &logger,
                           fota_log_level_t current_level,
                           fota_log_level_t message_level,
                           const char *tag,
                           const char *message) {
    if (current_level == fota_log_level_t::disabled ||
        static_cast<uint8_t>(message_level) >
        static_cast<uint8_t>(current_level)) {
        return fota_error_t::ok;
    }

    char redacted[256];
    fota_error_t redacted_result =
        fota_log_redact(tag, message, redacted, sizeof(redacted));
    if (redacted_result != fota_error_t::ok) return redacted_result;
    return logger.log(message_level, tag, redacted);
}
} // namespace fota
