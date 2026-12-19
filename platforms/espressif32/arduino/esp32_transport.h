#pragma once

#include "fota/i_transport.h"

#if defined(ESP32) && defined(ARDUINO)
#include <HTTPClient.h>
#include <WiFiClientSecure.h>

namespace fota {
/**
 * @brief ESP32 Arduino HTTPS transport with mandatory server verification.
 *
 * Configure either a pinned PEM CA with set_ca_pem() or explicitly enable the
 * public CA bundle with use_builtin_ca_bundle().
 */
class Esp32Transport : public ITransport {
public:
    Esp32Transport();
    ~Esp32Transport() override;

    fota_error_t set_ca_pem(const char *pem);
    fota_error_t use_builtin_ca_bundle();

    fota_error_t open(const char *method, const char *url,
                      fota_byte_span_t body, uint32_t timeout_ms,
                      int32_t &status_out) override;
    fota_error_t read(fota_mutable_span_t out, size_t &bytes_read) override;
    fota_error_t close() override;
    bool tls_verification_configured() const override;

private:
    char ca_pem_[2048];
    bool use_builtin_ca_;
    bool request_open_;
    HTTPClient *http_;
    WiFiClientSecure *secure_;
};
} // namespace fota
#endif
