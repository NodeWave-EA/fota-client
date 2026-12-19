#if defined(ESP_PLATFORM) && !defined(ARDUINO)

#include "espidf_transport.h"

#include <esp_crt_bundle.h>
#include <esp_err.h>
#include <cstring>
#include <limits>

namespace fota {
EspIdfTransport::EspIdfTransport()
    : client_(nullptr), ca_pem_{0}, content_remaining_(0U),
      content_length_known_(false), use_bundle_(false) {}

EspIdfTransport::~EspIdfTransport() {
    (void)close();
}

fota_error_t EspIdfTransport::set_ca_pem(const char *pem) {
    if (!pem || pem[0] == '\0') return fota_error_t::invalid_argument;
    const size_t length = std::strlen(pem);
    if (length + 1U > sizeof(ca_pem_) ||
        std::strstr(pem, "-----BEGIN CERTIFICATE-----") == nullptr) {
        return fota_error_t::invalid_argument;
    }
    std::memcpy(ca_pem_, pem, length + 1U);
    use_bundle_ = false;
    return fota_error_t::ok;
}

fota_error_t EspIdfTransport::use_builtin_ca_bundle() {
#if defined(CONFIG_MBEDTLS_CERTIFICATE_BUNDLE) && \
    CONFIG_MBEDTLS_CERTIFICATE_BUNDLE
    ca_pem_[0] = '\0';
    use_bundle_ = true;
    return fota_error_t::ok;
#else
    return fota_error_t::not_supported;
#endif
}

bool EspIdfTransport::tls_verification_configured() const {
    if (ca_pem_[0] != '\0') return true;
#if defined(CONFIG_MBEDTLS_CERTIFICATE_BUNDLE) && \
    CONFIG_MBEDTLS_CERTIFICATE_BUNDLE
    return use_bundle_;
#else
    return false;
#endif
}

fota_error_t EspIdfTransport::open(const char *method, const char *url,
                                   fota_byte_span_t body,
                                   uint32_t timeout_ms,
                                   int32_t &status_out) {
    status_out = -1;
    if (!method || !url || timeout_ms == 0U ||
        timeout_ms > static_cast<uint32_t>(std::numeric_limits<int>::max()) ||
        (!body.data && body.length != 0U) ||
        body.length > static_cast<size_t>(std::numeric_limits<int>::max())) {
        return fota_error_t::invalid_argument;
    }
    (void)close();
    if (std::strncmp(url, "https://", 8U) != 0 ||
        !tls_verification_configured()) {
        return fota_error_t::unauthorized;
    }

    esp_http_client_method_t http_method;
    if (std::strcmp(method, "GET") == 0) {
        http_method = HTTP_METHOD_GET;
    } else if (std::strcmp(method, "POST") == 0) {
        http_method = HTTP_METHOD_POST;
    } else if (std::strcmp(method, "HEAD") == 0) {
        http_method = HTTP_METHOD_HEAD;
    } else {
        return fota_error_t::not_supported;
    }

    esp_http_client_config_t config = {};
    config.url = url;
    config.method = http_method;
    config.timeout_ms = static_cast<int>(timeout_ms);
    config.disable_auto_redirect = true;
    if (ca_pem_[0] != '\0') {
        config.cert_pem = ca_pem_;
    } else {
        config.crt_bundle_attach = esp_crt_bundle_attach;
    }
    client_ = esp_http_client_init(&config);
    if (!client_) return fota_error_t::transport;

    esp_err_t result = esp_http_client_open(client_, body.length);
    if (result != ESP_OK) {
        (void)close();
        return result == ESP_ERR_TIMEOUT ? fota_error_t::timeout
                                         : fota_error_t::transport;
    }
    if (body.length > 0U) {
        const int written = esp_http_client_write(
            client_, reinterpret_cast<const char *>(body.data),
            static_cast<int>(body.length));
        if (written < 0 || static_cast<size_t>(written) != body.length) {
            (void)close();
            return fota_error_t::transport;
        }
    }

    const int64_t content_length = esp_http_client_fetch_headers(client_);
    if (content_length >= 0 &&
        static_cast<uint64_t>(content_length) >
            static_cast<uint64_t>(std::numeric_limits<size_t>::max())) {
        (void)close();
        return fota_error_t::transport;
    }
    content_length_known_ = content_length >= 0;
    content_remaining_ = content_length_known_
                             ? static_cast<size_t>(content_length)
                             : 0U;
    status_out = esp_http_client_get_status_code(client_);
    if (status_out == 401 || status_out == 403) {
        (void)close();
        return fota_error_t::unauthorized;
    }
    if (status_out < 100 || status_out > 599) {
        (void)close();
        return fota_error_t::transport;
    }
    return fota_error_t::ok;
}

fota_error_t EspIdfTransport::read(fota_mutable_span_t out,
                                   size_t &bytes_read) {
    bytes_read = 0U;
    if (!client_ || !out.data || out.length == 0U ||
        out.length > static_cast<size_t>(std::numeric_limits<int>::max())) {
        return fota_error_t::invalid_argument;
    }
    size_t target = out.length;
    if (content_length_known_ && content_remaining_ < target) {
        target = content_remaining_;
    }
    if (target == 0U) return fota_error_t::timeout;

    while (bytes_read < target) {
        const size_t request_size = target - bytes_read;
        const int received = esp_http_client_read(
            client_, reinterpret_cast<char *>(out.data + bytes_read),
            static_cast<int>(request_size));
        if (received < 0) {
            bytes_read = 0U;
            return fota_error_t::transport;
        }
        if (received == 0) {
            if (content_length_known_ && content_remaining_ == 0U) break;
            if (bytes_read == 0U) return fota_error_t::timeout;
            break;
        }
        const size_t count = static_cast<size_t>(received);
        bytes_read += count;
        if (content_length_known_) {
            if (count > content_remaining_) {
                bytes_read = 0U;
                return fota_error_t::transport;
            }
            content_remaining_ -= count;
            if (content_remaining_ == 0U) break;
        }
    }
    return bytes_read > 0U ? fota_error_t::ok : fota_error_t::timeout;
}

fota_error_t EspIdfTransport::close() {
    content_remaining_ = 0U;
    content_length_known_ = false;
    if (client_) {
        (void)esp_http_client_close(client_);
        (void)esp_http_client_cleanup(client_);
        client_ = nullptr;
    }
    return fota_error_t::ok;
}
} // namespace fota

#endif
