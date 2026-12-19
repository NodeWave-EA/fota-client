#pragma once

#include "fota/i_transport.h"

#if defined(ESP8266) && defined(ARDUINO)
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecureBearSSL.h>
namespace fota {
/**
 * @brief HTTPS transport using ESP8266 HTTPClient and BearSSL.
 *
 * Requires a parsed CA trust anchor before opening requests; redirects and
 * non-HTTPS URLs are rejected. The trust anchor is owned by this instance.
 */
class Esp8266Transport : public ITransport {
public:
    /** @brief Creates a transport with no trust anchor configured. */
    Esp8266Transport();
    /** @brief Releases the owned BearSSL trust anchor and active request. */
    ~Esp8266Transport() override;

    /** @brief Parses and installs a PEM CA trust anchor; no insecure fallback. */
    fota_error_t set_ca_pem(const char *ca_pem);
    /** @brief Opens a verified HTTPS request. */
    fota_error_t open(const char *method,
                      const char *url,
                      fota_byte_span_t body,
                      uint32_t timeout_ms,
                      int32_t &status_out) override;
    /** @brief Reads currently available response bytes without waiting. */
    fota_error_t read(fota_mutable_span_t out, size_t &bytes_read) override;
    /** @brief Ends the active HTTP request. */
    fota_error_t close() override;
    /** @brief Returns true only for a parsed, installed CA trust anchor. */
    bool tls_verification_configured() const override;

private:
    BearSSL::WiFiClientSecure secure_client_;
    HTTPClient http_;
    BearSSL::X509List *trust_anchor_;
    int response_size_;
    size_t response_read_;
    bool active_;
};
} // namespace fota
#endif
