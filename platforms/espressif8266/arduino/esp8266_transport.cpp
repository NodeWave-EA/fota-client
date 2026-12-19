#if defined(ESP8266) && defined(ARDUINO)

#include "esp8266_transport.h"

#include <algorithm>
#include <cstring>
#include <new>

namespace fota {
Esp8266Transport::Esp8266Transport()
    : trust_anchor_(nullptr),
      response_size_(-1),
      response_read_(0U),
      active_(false) {}

Esp8266Transport::~Esp8266Transport() {
    (void)close();
    secure_client_.setTrustAnchors(nullptr);
    delete trust_anchor_;
}

fota_error_t Esp8266Transport::set_ca_pem(const char *ca_pem) {
    if (!ca_pem || ca_pem[0] == '\0') return fota_error_t::invalid_argument;
    if (active_) return fota_error_t::busy;

    BearSSL::X509List *candidate =
        new (std::nothrow) BearSSL::X509List(ca_pem);
    if (!candidate) return fota_error_t::crypto;
    if (candidate->getCount() == 0U) {
        delete candidate;
        return fota_error_t::crypto;
    }

    secure_client_.setTrustAnchors(candidate);
    delete trust_anchor_;
    trust_anchor_ = candidate;
    return fota_error_t::ok;
}

fota_error_t Esp8266Transport::open(const char *method,
                                    const char *url,
                                    fota_byte_span_t body,
                                    uint32_t timeout_ms,
                                    int32_t &status_out) {
    status_out = 0;
    if (!method || method[0] == '\0' || !url || timeout_ms == 0U ||
        (!body.data && body.length != 0U)) {
        return fota_error_t::invalid_argument;
    }
    if (active_) return fota_error_t::busy;
    if (!tls_verification_configured()) return fota_error_t::not_supported;
    if (std::strncmp(url, "https://", 8U) != 0) {
        return fota_error_t::transport;
    }

    secure_client_.setTrustAnchors(trust_anchor_);
    secure_client_.setBufferSizes(512, 512);
    const uint16_t bounded_timeout = static_cast<uint16_t>(
        std::min<uint32_t>(timeout_ms, UINT16_MAX));
    secure_client_.setTimeout(bounded_timeout);
    http_.setTimeout(bounded_timeout);
    http_.setReuse(false);
    http_.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);

    if (!http_.begin(secure_client_, String(url))) {
        http_.end();
        return fota_error_t::transport;
    }

    const int status =
        body.length == 0U
            ? http_.sendRequest(method)
            : http_.sendRequest(method, body.data, body.length);
    if (status < 0) {
        http_.end();
        return status == HTTPC_ERROR_READ_TIMEOUT ? fota_error_t::timeout
                                                   : fota_error_t::transport;
    }

    status_out = status;
    active_ = true;
    if (status == HTTP_CODE_UNAUTHORIZED || status == HTTP_CODE_FORBIDDEN) {
        (void)close();
        return fota_error_t::unauthorized;
    }
    response_size_ = http_.getSize();
    if (response_size_ < 0) {
        (void)close();
        return fota_error_t::not_supported;
    }
    return fota_error_t::ok;
}

fota_error_t Esp8266Transport::read(fota_mutable_span_t out,
                                    size_t &bytes_read) {
    bytes_read = 0U;
    if (!active_ || !out.data || out.length == 0U) {
        return fota_error_t::invalid_argument;
    }

    WiFiClient *stream = http_.getStreamPtr();
    if (!stream) return fota_error_t::transport;
    const size_t remaining =
        response_read_ < static_cast<size_t>(response_size_)
            ? static_cast<size_t>(response_size_) - response_read_
            : 0U;
    if (remaining == 0U) return fota_error_t::ok;

    const size_t requested = std::min(out.length, remaining);
    bytes_read = stream->readBytes(reinterpret_cast<char *>(out.data),
                                   requested);
    if (bytes_read != requested) {
        bytes_read = 0U;
        return stream->connected() ? fota_error_t::timeout
                                   : fota_error_t::transport;
    }
    response_read_ += bytes_read;
    return fota_error_t::ok;
}

fota_error_t Esp8266Transport::close() {
    if (active_) http_.end();
    response_size_ = -1;
    response_read_ = 0U;
    active_ = false;
    return fota_error_t::ok;
}

bool Esp8266Transport::tls_verification_configured() const {
    return trust_anchor_ && trust_anchor_->getCount() != 0U;
}
} // namespace fota

#endif
