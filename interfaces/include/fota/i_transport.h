#pragma once

#include <stddef.h>
#include <stdint.h>

#include "fota/fota_error.h"
#include "fota/fota_types.h"

namespace fota {
/**
 * @brief Transport-agnostic network byte-stream contract.
 *
 * Implementations own socket/client resources and must close them on every
 * terminal or error path. Buffers passed to methods are borrowed and remain
 * owned by the caller. Methods are non-blocking or return within their timeout.
 */
class ITransport {
public:
    virtual ~ITransport() {}

    /**
     * @brief Opens a request and returns the final HTTP status.
     * @param method Null-terminated method string; borrowed.
     * @param url Null-terminated URL string; borrowed.
     * @param body Optional borrowed request body.
     * @param timeout_ms Maximum wait time; must be nonzero.
     * @param status_out Receives HTTP status; must be non-null.
     * @return ok, transport, timeout, unauthorized, or invalid_argument.
     * @post Any connection resources remain implementation-owned until close().
     * @threadsafe Not guaranteed; callers must serialize one request at a time.
     */
    virtual fota_error_t open(const char *method, const char *url,
                              fota_byte_span_t body, uint32_t timeout_ms,
                              int32_t &status_out) = 0;

    /**
     * @brief Reads available response bytes into a caller buffer.
     * @param out Caller-owned mutable buffer.
     * @param bytes_read Receives bytes copied into out.
     * @return ok for a successful read or timeout for no complete response.
     * @pre open() returned ok.
     * @post Returned bytes remain in out only; implementation performs no copy ownership transfer.
     */
    virtual fota_error_t read(fota_mutable_span_t out, size_t &bytes_read) = 0;

    /** @brief Closes the active request and releases implementation-owned resources. */
    virtual fota_error_t close() = 0;

    /**
     * @brief Reports whether this transport can verify the server identity.
     *
     * HTTPS implementations must return false until an explicit CA or an
     * explicitly selected public-CA bundle is configured. false is fail-closed.
     */
    virtual bool tls_verification_configured() const = 0;
};
} // namespace fota
