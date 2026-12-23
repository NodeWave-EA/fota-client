#pragma once

#include "fota/i_transport.h"

#include <stddef.h>
#include <stdint.h>

namespace cellular_example {
/**
 * UART-modem adapter boundary.
 *
 * A SIM7600/SIM7080G/BG95 integration supplies these operations using its AT
 * command or PPP implementation. `open_https` must enforce certificate
 * verification, reject plaintext URLs, and report a strictly parsed
 * Content-Length. `read_https` must never write beyond the supplied span and
 * must mark premature response termination.
 */
class CellularModemBackend {
  public:
    virtual ~CellularModemBackend() {}

    virtual fota::fota_error_t open_https(const char* method, const char* url,
                                          fota::fota_byte_span_t body, uint32_t timeout_ms,
                                          int32_t& status_out, bool& has_content_length,
                                          size_t& content_length_out) = 0;
    virtual fota::fota_error_t read_https(fota::fota_mutable_span_t out, size_t& bytes_read,
                                          bool& response_complete, uint32_t timeout_ms) = 0;
    virtual fota::fota_error_t close() = 0;
    virtual bool tls_verification_configured() const = 0;
};

/** ITransport adapter that bounds every response read by Content-Length. */
class CellularTransport final : public fota::ITransport {
  public:
    explicit CellularTransport(CellularModemBackend& backend);

    fota::fota_error_t open(const char* method, const char* url, fota::fota_byte_span_t body,
                            uint32_t timeout_ms, int32_t& status_out) override;
    fota::fota_error_t read(fota::fota_mutable_span_t out, size_t& bytes_read) override;
    fota::fota_error_t close() override;
    bool tls_verification_configured() const override;

  private:
    fota::fota_error_t close_after_error(fota::fota_error_t error);

    CellularModemBackend& backend_;
    size_t content_remaining_;
    uint32_t timeout_ms_;
    bool request_open_;
};
} // namespace cellular_example
