#pragma once

#include "fota/i_transport.h"

#if defined(ESP_PLATFORM) && !defined(ARDUINO)
#include <esp_http_client.h>
namespace fota {
/**
 * @brief ESP-IDF HTTPS transport; requests fail closed without an explicit CA.
 *
 * Request operations are bounded by the supplied timeout. CA and response
 * buffers are owned by this instance; no redirect is followed automatically.
 * Calls on one instance must be serialized; caller buffers are borrowed.
 */
class EspIdfTransport : public ITransport {
public:
    /** @brief Starts with TLS verification unconfigured. */
    EspIdfTransport();
    /** @brief Closes an active request and releases the HTTP client. */
    ~EspIdfTransport() override;

    /** @brief Copies a PEM CA certificate into instance-owned storage. */
    fota_error_t set_ca_pem(const char *pem);
    /** @brief Enables ESP-IDF's configured public CA certificate bundle. */
    fota_error_t use_builtin_ca_bundle();

    /** @brief Opens HTTPS only; bounded by timeout_ms and returns HTTP status. */
    fota_error_t open(const char *method, const char *url,
                      fota_byte_span_t body, uint32_t timeout_ms,
                      int32_t &status_out) override;
    /** @brief Reads response bytes into caller storage; may return timeout. */
    fota_error_t read(fota_mutable_span_t out, size_t &bytes_read) override;
    /** @brief Closes and releases the active HTTP request. */
    fota_error_t close() override;
    /** @brief True only when a pinned CA or compiled-in bundle is selected. */
    bool tls_verification_configured() const override;

private:
    esp_http_client_handle_t client_;
    char ca_pem_[2048];
    size_t content_remaining_;
    bool content_length_known_;
    bool use_bundle_;
};
} // namespace fota
#endif
