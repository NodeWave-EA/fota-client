#include "fota/fota_transport.h"
#include "fota/i_transport.h"

#include <cstdio>
#include <cstring>

namespace {
int failures = 0;

void expect(bool condition, const char *message) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        ++failures;
    }
}

class MockTransport : public fota::ITransport {
public:
    bool tls_configured;
    fota::fota_error_t open_result;
    fota::fota_error_t read_result;
    int32_t mock_status;
    size_t mock_read_size;
    uint8_t mock_bytes[64];
    bool closed;

    MockTransport()
        : tls_configured(true),
          open_result(fota::fota_error_t::ok),
          read_result(fota::fota_error_t::ok),
          mock_status(200),
          mock_read_size(0),
          closed(false) {
        std::memset(mock_bytes, 0, sizeof(mock_bytes));
    }

    fota::fota_error_t open(const char *, const char *,
                            fota::fota_byte_span_t,
                            uint32_t,
                            int32_t &status_out) override {
        if (open_result != fota::fota_error_t::ok) return open_result;
        status_out = mock_status;
        return fota::fota_error_t::ok;
    }

    fota::fota_error_t read(fota::fota_mutable_span_t out,
                            size_t &bytes_read) override {
        if (read_result != fota::fota_error_t::ok) return read_result;
        bytes_read = mock_read_size > out.length ? out.length : mock_read_size;
        std::memcpy(out.data, mock_bytes, bytes_read);
        return fota::fota_error_t::ok;
    }

    fota::fota_error_t close() override {
        closed = true;
        return fota::fota_error_t::ok;
    }

    bool tls_verification_configured() const override {
        return tls_configured;
    }
};

void test_url_and_request_building() {
    MockTransport transport;
    char host[128];
    char path[512];
    uint16_t port = 0;
    bool is_https = false;

    expect(fota::fota_transport_parse_url(
               "https://example.com:8443/api/v1/ota/check",
               host, sizeof(host), path, sizeof(path), port, is_https) ==
               fota::fota_error_t::ok,
           "valid HTTPS URL must parse");
    expect(std::strcmp(host, "example.com") == 0 &&
               std::strcmp(path, "/api/v1/ota/check") == 0 &&
               port == 8443 && is_https,
           "HTTPS URL components must be preserved");

    expect(fota::fota_transport_parse_url(
               "ftp://example.com/file",
               host, sizeof(host), path, sizeof(path), port, is_https) ==
               fota::fota_error_t::invalid_argument,
           "unsupported URL scheme must be rejected");

    fota::fota_http_request_t request = {
        "POST",
        "https://example.com/api/v1/devices/authenticate",
        "Bearer test",
        {reinterpret_cast<const uint8_t *>("{\"ok\":true}"), 11U},
        5000U
    };
    char wire[1024];
    expect(fota::fota_transport_build_request(
               transport, request, wire, sizeof(wire)) ==
               fota::fota_error_t::ok,
           "valid HTTPS request must build");
    expect(std::strstr(wire, "POST /api/v1/devices/authenticate HTTP/1.1") != nullptr &&
               std::strstr(wire, "Authorization: Bearer test") != nullptr &&
               std::strstr(wire, "Content-Length: 11") != nullptr,
           "request line and bounded headers must be emitted");

    transport.tls_configured = false;
    expect(fota::fota_transport_build_request(
               transport, request, wire, sizeof(wire)) ==
               fota::fota_error_t::unauthorized,
           "HTTPS without configured trust must fail closed");
}

void test_headers_status_and_reads() {
    fota::fota_http_response_t response = {-1, 0U, false, false, false, 0U};
    const char *headers =
        "HTTP/1.1 200 OK\r\n"
        "Content-Length: 64\r\n"
        "Transfer-Encoding: chunked\r\n"
        "\r\n";
    expect(fota::fota_transport_parse_headers(headers, std::strlen(headers),
                                               response) ==
               fota::fota_error_t::transport,
           "content length plus chunked transfer must be rejected");

    response.status = -1;
    const char *valid_headers =
        "HTTP/1.1 200 OK\r\n"
        "Content-Length: 4\r\n"
        "\r\n";
    expect(fota::fota_transport_parse_headers(valid_headers,
                                               std::strlen(valid_headers),
                                               response) ==
               fota::fota_error_t::ok,
           "bounded valid headers must parse");
    expect(response.status == 200 && response.content_length == 4U &&
               response.content_length_present,
           "status and content length must be preserved");
    expect(fota::fota_transport_validate_status(response) ==
               fota::fota_error_t::ok,
           "2xx status must validate");

    response.status = 401;
    expect(fota::fota_transport_validate_status(response) ==
               fota::fota_error_t::unauthorized,
           "401 must propagate unauthorized");
    response.status = 503;
    expect(fota::fota_transport_validate_status(response) ==
               fota::fota_error_t::transport,
           "5xx must propagate transport failure");

    MockTransport transport;
    transport.mock_read_size = 3U;
    std::memcpy(transport.mock_bytes, "abc", 3U);
    uint8_t output[8];
    fota::fota_mutable_span_t out = {output, sizeof(output)};
    size_t bytes = 0U;
    fota::fota_http_response_t bounded = {200, 2U, true, false, false, 0U};
    expect(fota::fota_transport_read_response(
               transport, out, bounded, bytes) ==
               fota::fota_error_t::invalid_argument &&
               bounded.truncated && transport.closed,
           "response exceeding content length must close and fail");

    bounded = {200, 64U, true, false, false, 0U};
    transport.closed = false;
    transport.mock_read_size = 3U;
    expect(fota::fota_transport_read_response(
               transport, out, bounded, bytes) ==
               fota::fota_error_t::ok &&
               bytes == 3U,
           "bounded reads must return exact copied length");

    transport.read_result = fota::fota_error_t::timeout;
    expect(fota::fota_transport_read_response(
               transport, out, bounded, bytes) ==
               fota::fota_error_t::timeout &&
               transport.closed,
           "timeouts must close and propagate");

    transport.read_result = fota::fota_error_t::transport;
    expect(fota::fota_transport_read_response(
               transport, out, bounded, bytes) ==
               fota::fota_error_t::transport &&
               transport.closed,
           "transport errors must close and propagate");
}

void test_malformed_headers() {
    fota::fota_http_response_t response = {-1, 0U, false, false, false, 0U};
    const char *bad_status = "garbage\r\nContent-Length: 4\r\n\r\n";
    expect(fota::fota_transport_parse_headers(bad_status,
                                               std::strlen(bad_status),
                                               response) ==
               fota::fota_error_t::transport,
           "malformed status line must fail");

    const char *bad_length =
        "HTTP/1.1 200 OK\r\nContent-Length: nope\r\n\r\n";
    expect(fota::fota_transport_parse_headers(bad_length,
                                               std::strlen(bad_length),
                                               response) ==
               fota::fota_error_t::transport,
           "malformed content length must fail");

    const char *bad_header =
        "HTTP/1.1 200 OK\r\nBrokenHeader\r\n\r\n";
    expect(fota::fota_transport_parse_headers(bad_header,
                                               std::strlen(bad_header),
                                               response) ==
               fota::fota_error_t::transport,
           "header without colon must fail");
}
} // namespace

int main() {
    test_url_and_request_building();
    test_headers_status_and_reads();
    test_malformed_headers();
    if (failures != 0) return 1;
    std::printf("PASS: fota transport tests\n");
    return 0;
}
