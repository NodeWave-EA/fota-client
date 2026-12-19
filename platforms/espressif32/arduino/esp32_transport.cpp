#if defined(ESP32) && defined(ARDUINO)

#include "esp32_transport.h"

#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <cstring>

namespace fota {
Esp32Transport::Esp32Transport()
    : use_builtin_ca_(false), request_open_(false), http_(nullptr), secure_(nullptr) {
    std::memset(ca_pem_, 0, sizeof(ca_pem_));
}

Esp32Transport::~Esp32Transport() {
    (void)close();
}

fota_error_t Esp32Transport::set_ca_pem(const char *pem) {
    if (!pem || pem[0] == '\0') return fota_error_t::invalid_argument;
    const size_t length = std::strlen(pem);
    if (length + 1U > sizeof(ca_pem_) ||
        std::strstr(pem, "-----BEGIN CERTIFICATE-----") == nullptr) {
        return fota_error_t::invalid_argument;
    }
    std::memcpy(ca_pem_, pem, length + 1U);
    use_builtin_ca_ = false;
    return fota_error_t::ok;
}

fota_error_t Esp32Transport::use_builtin_ca_bundle() {
    ca_pem_[0] = '\0';
    use_builtin_ca_ = true;
    return fota_error_t::ok;
}

bool Esp32Transport::tls_verification_configured() const {
    return ca_pem_[0] != '\0' || use_builtin_ca_;
}

fota_error_t Esp32Transport::open(const char *method, const char *url,
                                  fota_byte_span_t body,
                                  uint32_t timeout_ms,
                                  int32_t &status_out) {
    if (!method || !url || timeout_ms == 0U) return fota_error_t::invalid_argument;
    if (request_open_) (void)close();

    const bool is_https = std::strncmp(url, "https://", 8U) == 0;
    if (is_https && !tls_verification_configured()) {
        status_out = -1;
        return fota_error_t::unauthorized;
    }

    (void)close();
    http_ = new HTTPClient();
    if (!http_) return fota_error_t::transport;

    if (is_https) {
        secure_ = new WiFiClientSecure();
        if (!secure_) {
            delete http_;
            http_ = nullptr;
            return fota_error_t::transport;
        }
        if (ca_pem_[0] != '\0') {
            secure_->setCACert(ca_pem_);
        } else {
            secure_->useBuiltinCACertBundle();
        }
        if (!http_->begin(*secure_, url)) {
            delete secure_;
            secure_ = nullptr;
            delete http_;
            http_ = nullptr;
            status_out = -1;
            return fota_error_t::transport;
        }
        request_open_ = true;
    } else {
        if (!http_->begin(url)) {
            delete http_;
            http_ = nullptr;
            status_out = -1;
            return fota_error_t::transport;
        }
        request_open_ = true;
    }

    http_->setTimeout(timeout_ms);
    int status = -1;
    if (std::strcmp(method, "GET") == 0) status = http_->GET();
    else if (std::strcmp(method, "POST") == 0) {
        status = http_->POST(const_cast<uint8_t *>(body.data),
                             body.data ? body.length : 0U);
    } else if (std::strcmp(method, "HEAD") == 0) {
        (void)close();
        return fota_error_t::not_supported;
    }
    else {
        (void)close();
        return fota_error_t::invalid_argument;
    }
    status_out = status;
    if (status < 0) {
        (void)close();
        return fota_error_t::transport;
    }
    if (status == 401 || status == 403) {
        (void)close();
        return fota_error_t::unauthorized;
    }
    return fota_error_t::ok;
}

fota_error_t Esp32Transport::read(fota_mutable_span_t out,
                                  size_t &bytes_read) {
    if (!out.data || out.length == 0U) return fota_error_t::invalid_argument;
    bytes_read = 0U;
    if (!request_open_ || !http_) return fota_error_t::invalid_argument;
    Stream *stream = http_->getStreamPtr();
    if (!stream) return fota_error_t::transport;
    const size_t available = stream->available();
    if (available == 0U) {
        if (!http_->connected()) return fota_error_t::transport;
        return fota_error_t::timeout;
    }
    const size_t read_size = available < out.length ? available : out.length;
    const size_t got = stream->readBytes(reinterpret_cast<char *>(out.data),
                                         read_size);
    if (got != read_size) return fota_error_t::timeout;
    bytes_read = got;
    return fota_error_t::ok;
}

fota_error_t Esp32Transport::close() {
    request_open_ = false;
    if (http_) {
        http_->end();
        delete http_;
        http_ = nullptr;
    }
    if (secure_) {
        delete secure_;
        secure_ = nullptr;
    }
    return fota_error_t::ok;
}
} // namespace fota

#endif
