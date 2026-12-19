#pragma once

#include <stddef.h>
#include <stdint.h>

#include "fota/fota_error.h"
#include "fota/fota_types.h"

namespace fota {
class ITransport;

/** @brief Fixed-size HTTP request description; no body ownership transfer. */
struct fota_http_request_t {
    char method[8];
    char url[512];
    char authorization[640];
    fota_byte_span_t body;
    uint32_t timeout_ms;
};

/** @brief Fixed-size response metadata and bounded body. */
struct fota_http_response_t {
    int32_t status;
    uint32_t content_length;
    bool content_length_present;
    bool chunked;
    bool truncated;
    size_t body_length;
};

/**
 * @brief Parses an absolute http/https URL with bounded fixed fields.
 * @return ok, invalid_argument, or not_supported.
 * @post out is unchanged on failure.
 */
fota_error_t fota_transport_parse_url(const char *url,
                                      char *host, size_t host_size,
                                      char *path, size_t path_size,
                                      uint16_t &port,
                                      bool &is_https);

/**
 * @brief Builds and validates a GET/POST request.
 *
 * The body is borrowed for the duration of ITransport::open() and is never
 * retained by core. Unsupported methods, malformed URLs, or missing HTTPS
 * trust configuration are rejected before open().
 */
fota_error_t fota_transport_build_request(
    ITransport &transport,
    fota_http_request_t &request,
    char *wire, size_t wire_size);

/**
 * @brief Performs a bounded response-body read.
 *
 * Reads at most out.length bytes. On timeout/truncation/connection loss,
 * close() is called and a typed error is returned. Firmware payloads must use
 * chunk-sized reads and never call this with an image-sized output buffer.
 */
fota_error_t fota_transport_read_response(
    ITransport &transport,
    fota_mutable_span_t out,
    fota_http_response_t &response,
    size_t &bytes_read);

/**
 * @brief Validates response status and metadata before callers consume it.
 * @return unauthorized for 401/403, timeout for configured timeout state,
 * transport for malformed/empty status, or ok for 2xx.
 */
fota_error_t fota_transport_validate_status(const fota_http_response_t &response);

/** @brief Parses CRLF status/header data into bounded response metadata. */
fota_error_t fota_transport_parse_headers(
    const char *headers,
    size_t headers_length,
    fota_http_response_t &response);
} // namespace fota
