#include "CellularTransport.h"

#include <cstring>

namespace cellular_example {
namespace {
bool supported_method(const char* method) {
    return std::strcmp(method, "GET") == 0 || std::strcmp(method, "POST") == 0 ||
           std::strcmp(method, "HEAD") == 0;
}
} // namespace

CellularTransport::CellularTransport(CellularModemBackend& backend)
    : backend_(backend), content_remaining_(0U), timeout_ms_(0U), request_open_(false) {}

fota::fota_error_t CellularTransport::open(const char* method, const char* url,
                                           fota::fota_byte_span_t body, uint32_t timeout_ms,
                                           int32_t& status_out) {
    status_out = -1;
    if (request_open_) {
        const fota::fota_error_t close_result = close();
        if (close_result != fota::fota_error_t::ok) {
            return close_result;
        }
    }
    if (method == nullptr || url == nullptr || timeout_ms == 0U ||
        (body.data == nullptr && body.length != 0U)) {
        return fota::fota_error_t::invalid_argument;
    }
    if (!supported_method(method)) {
        return fota::fota_error_t::not_supported;
    }
    if (std::strncmp(url, "https://", 8U) != 0 || !tls_verification_configured()) {
        return fota::fota_error_t::unauthorized;
    }

    bool has_content_length = false;
    size_t content_length = 0U;
    int32_t response_status = -1;
    const fota::fota_error_t result = backend_.open_https(
        method, url, body, timeout_ms, response_status, has_content_length, content_length);
    if (result != fota::fota_error_t::ok) {
        return close_after_error(result);
    }
    if (!has_content_length || content_length > static_cast<size_t>(UINT32_MAX) ||
        response_status < 100 || response_status > 599) {
        return close_after_error(fota::fota_error_t::transport);
    }
    if (response_status == 401 || response_status == 403) {
        status_out = response_status;
        return close_after_error(fota::fota_error_t::unauthorized);
    }

    status_out = response_status;
    content_remaining_ = content_length;
    timeout_ms_ = timeout_ms;
    request_open_ = true;
    return fota::fota_error_t::ok;
}

fota::fota_error_t CellularTransport::read(fota::fota_mutable_span_t out, size_t& bytes_read) {
    bytes_read = 0U;
    if (!request_open_ || out.data == nullptr || out.length == 0U) {
        return fota::fota_error_t::invalid_argument;
    }
    if (content_remaining_ == 0U) {
        return fota::fota_error_t::timeout;
    }

    const size_t requested = out.length < content_remaining_ ? out.length : content_remaining_;
    fota::fota_mutable_span_t bounded_out = {out.data, requested};
    bool response_complete = false;
    size_t received = 0U;
    const fota::fota_error_t result =
        backend_.read_https(bounded_out, received, response_complete, timeout_ms_);
    if (result == fota::fota_error_t::timeout && received == 0U && !response_complete) {
        return result;
    }
    if (result != fota::fota_error_t::ok || received == 0U || received > requested ||
        received > content_remaining_) {
        return close_after_error(fota::fota_error_t::transport);
    }

    const size_t remaining_after_read = content_remaining_ - received;
    if (response_complete && remaining_after_read != 0U) {
        return close_after_error(fota::fota_error_t::transport);
    }
    content_remaining_ = remaining_after_read;
    bytes_read = received;
    return fota::fota_error_t::ok;
}

fota::fota_error_t CellularTransport::close() {
    const bool was_open = request_open_;
    request_open_ = false;
    content_remaining_ = 0U;
    timeout_ms_ = 0U;
    return was_open ? backend_.close() : fota::fota_error_t::ok;
}

bool CellularTransport::tls_verification_configured() const {
    return backend_.tls_verification_configured();
}

fota::fota_error_t CellularTransport::close_after_error(fota::fota_error_t error) {
    request_open_ = false;
    content_remaining_ = 0U;
    timeout_ms_ = 0U;
    const fota::fota_error_t close_result = backend_.close();
    return close_result == fota::fota_error_t::ok ? error : close_result;
}
} // namespace cellular_example
