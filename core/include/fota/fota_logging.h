#pragma once

#include <stddef.h>

#include "fota/fota_error.h"
#include "fota/i_logger.h"

namespace fota {
/**
 * @brief Produces a redacted fixed-size log line.
 *
 * Forbidden markers include Authorization headers, Bearer tokens, private-key
 * PEM, API keys, raw device secrets, and known secret assignment names.
 * This is a fail-safe display layer, not a format parser.
 */
fota_error_t fota_log_redact(const char *tag,
                             const char *message,
                             char *out,
                             size_t out_size);

/** @brief Filters and emits a redacted log line through ILogger. */
fota_error_t fota_log_emit(ILogger &logger,
                           fota_log_level_t current_level,
                           fota_log_level_t message_level,
                           const char *tag,
                           const char *message);
} // namespace fota
