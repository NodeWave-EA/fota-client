#include "fota/fota_transport.h"

#include "fota/i_transport.h"

#include <cstdio>
#include <cstring>

namespace fota {
namespace {
bool valid_method(const char* method) {
    return method && (std::strcmp(method, "GET") == 0 || std::strcmp(method, "POST") == 0 ||
                      std::strcmp(method, "HEAD") == 0);
}

bool header_name_equal(const char* left, size_t left_length, const char* right,
                       size_t right_length) {
    if (left_length != right_length)
        return false;
    for (size_t i = 0; i < left_length; ++i) {
        char a = left[i];
        char b = right[i];
        if (a >= 'A' && a <= 'Z')
            a = static_cast<char>(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z')
            b = static_cast<char>(b - 'A' + 'a');
        if (a != b)
            return false;
    }
    return true;
}

bool header_value_equal(const char* left, size_t left_length, const char* right) {
    if (left_length != std::strlen(right))
        return false;
    for (size_t i = 0; i < left_length; ++i) {
        char a = left[i];
        char b = right[i];
        if (a >= 'A' && a <= 'Z')
            a = static_cast<char>(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z')
            b = static_cast<char>(b - 'A' + 'a');
        if (a != b)
            return false;
    }
    return true;
}

bool parse_decimal(const char* text, size_t length, uint32_t& value) {
    if (!text || length == 0U)
        return false;
    uint64_t parsed = 0;
    for (size_t i = 0; i < length; ++i) {
        if (text[i] < '0' || text[i] > '9')
            return false;
        parsed = parsed * 10U + static_cast<uint32_t>(text[i] - '0');
        if (parsed > UINT32_MAX)
            return false;
    }
    value = static_cast<uint32_t>(parsed);
    return true;
}
} // namespace

fota_error_t fota_transport_parse_url(const char* url, char* host, size_t host_size, char* path,
                                      size_t path_size, uint16_t& port, bool& is_https) {
    if (!url || !host || !path || host_size == 0U || path_size == 0U) {
        return fota_error_t::invalid_argument;
    }
    host[0] = '\0';
    path[0] = '\0';

    const char* authority;
    if (std::strncmp(url, "https://", 8U) == 0) {
        is_https = true;
        port = 443U;
        authority = url + 8U;
    } else if (std::strncmp(url, "http://", 7U) == 0) {
        is_https = false;
        port = 80U;
        authority = url + 7U;
    } else {
        return fota_error_t::invalid_argument;
    }

    const char* slash = std::strchr(authority, '/');
    const size_t authority_length =
        slash ? static_cast<size_t>(slash - authority) : std::strlen(authority);
    if (authority_length == 0U)
        return fota_error_t::invalid_argument;

    size_t colon_offset = 0U;
    while (colon_offset < authority_length && authority[colon_offset] != ':')
        ++colon_offset;
    const size_t host_length = colon_offset;
    if (host_length == 0U || host_length >= host_size)
        return fota_error_t::invalid_argument;
    std::memcpy(host, authority, host_length);
    host[host_length] = '\0';

    if (colon_offset < authority_length) {
        const char* port_text = authority + colon_offset + 1U;
        const size_t port_length = authority_length - colon_offset - 1U;
        uint32_t parsed_port = 0U;
        if (!parse_decimal(port_text, port_length, parsed_port) || parsed_port == 0U ||
            parsed_port > 65535U) {
            return fota_error_t::invalid_argument;
        }
        port = static_cast<uint16_t>(parsed_port);
    }

    if (slash) {
        const size_t path_length = std::strlen(slash);
        if (path_length + 1U > path_size)
            return fota_error_t::invalid_argument;
        std::memcpy(path, slash, path_length + 1U);
    } else {
        if (path_size < 2U)
            return fota_error_t::invalid_argument;
        path[0] = '/';
        path[1] = '\0';
    }
    return fota_error_t::ok;
}

fota_error_t fota_transport_build_request(ITransport& transport, fota_http_request_t& request,
                                          char* wire, size_t wire_size) {
    if (!wire || wire_size == 0U || !valid_method(request.method) || request.timeout_ms == 0U) {
        return fota_error_t::invalid_argument;
    }

    char host[128];
    char path[512];
    uint16_t port = 0U;
    bool is_https = false;
    fota_error_t url_result = fota_transport_parse_url(request.url, host, sizeof(host), path,
                                                       sizeof(path), port, is_https);
    if (url_result != fota_error_t::ok)
        return url_result;
    if (is_https && !transport.tls_verification_configured()) {
        return fota_error_t::unauthorized;
    }

    size_t used = 0;
    const int head = std::snprintf(wire, wire_size, "%s %s HTTP/1.1\r\nHost: %s\r\n",
                                   request.method, path, host);
    if (head < 0 || static_cast<size_t>(head) >= wire_size) {
        return fota_error_t::invalid_argument;
    }
    used = static_cast<size_t>(head);

    if (request.authorization[0] != '\0') {
        const int authorization = std::snprintf(wire + used, wire_size - used,
                                                "Authorization: %s\r\n", request.authorization);
        if (authorization < 0 || static_cast<size_t>(authorization) >= wire_size - used) {
            return fota_error_t::invalid_argument;
        }
        used += static_cast<size_t>(authorization);
    }

    if (request.body.data && request.body.length > 0U) {
        const int body_headers =
            std::snprintf(wire + used, wire_size - used,
                          "Content-Type: application/json\r\nContent-Length: %u\r\n",
                          static_cast<unsigned>(request.body.length));
        if (body_headers < 0 || static_cast<size_t>(body_headers) >= wire_size - used) {
            return fota_error_t::invalid_argument;
        }
        used += static_cast<size_t>(body_headers);
    }

    if (wire_size - used < 3U)
        return fota_error_t::invalid_argument;
    std::memcpy(wire + used, "\r\n", 2U);
    used += 2U;
    wire[used] = '\0';
    return fota_error_t::ok;
}

fota_error_t fota_transport_read_response(ITransport& transport, fota_mutable_span_t out,
                                          fota_http_response_t& response, size_t& bytes_read) {
    if (!out.data || out.length == 0U)
        return fota_error_t::invalid_argument;
    bytes_read = 0U;

    fota_error_t result = transport.read(out, bytes_read);
    if (result != fota_error_t::ok) {
        (void)transport.close();
        if (result == fota_error_t::timeout)
            return fota_error_t::timeout;
        return fota_error_t::transport;
    }

    if (response.content_length_present &&
        response.body_length + bytes_read > response.content_length) {
        response.truncated = true;
        (void)transport.close();
        return fota_error_t::invalid_argument;
    }
    response.body_length += bytes_read;
    if (response.content_length_present && response.body_length > response.content_length) {
        response.truncated = true;
        (void)transport.close();
        return fota_error_t::invalid_argument;
    }
    return fota_error_t::ok;
}

fota_error_t fota_transport_validate_status(const fota_http_response_t& response) {
    if (response.status < 100 || response.status > 599) {
        return fota_error_t::transport;
    }
    if (response.status == 401 || response.status == 403) {
        return fota_error_t::unauthorized;
    }
    if (response.status >= 200 && response.status < 300)
        return fota_error_t::ok;
    if (response.status >= 400)
        return fota_error_t::transport;
    return fota_error_t::transport;
}

fota_error_t fota_transport_parse_headers(const char* headers, size_t headers_length,
                                          fota_http_response_t& response) {
    if (!headers || headers_length == 0U)
        return fota_error_t::invalid_argument;
    response.status = -1;
    response.content_length = 0U;
    response.content_length_present = false;
    response.chunked = false;
    response.truncated = false;
    response.body_length = 0U;

    size_t line_end = 0U;
    while (line_end < headers_length && headers[line_end] != '\r' && headers[line_end] != '\n')
        ++line_end;
    if (line_end + 12U > headers_length)
        return fota_error_t::transport;

    const char* space1 = nullptr;
    for (size_t i = 0; i < line_end; ++i) {
        if (headers[i] == ' ') {
            space1 = headers + i;
            break;
        }
    }
    if (!space1)
        return fota_error_t::transport;
    char status_text[4] = {0};
    if (line_end - static_cast<size_t>(space1 - headers) < 5U) {
        return fota_error_t::transport;
    }
    const char* status = space1 + 1U;
    if (status[0] < '0' || status[0] > '9' || status[1] < '0' || status[1] > '9' ||
        status[2] < '0' || status[2] > '9') {
        return fota_error_t::transport;
    }
    std::memcpy(status_text, status, 3U);
    uint32_t status_value = 0U;
    if (!parse_decimal(status_text, 3U, status_value))
        return fota_error_t::transport;
    response.status = static_cast<int32_t>(status_value);

    size_t offset = line_end;
    while (offset < headers_length) {
        if (headers[offset] == '\r' && offset + 1U < headers_length && headers[offset + 1U] == '\n')
            offset += 2U;
        else if (headers[offset] == '\n')
            ++offset;
        else
            break;

        size_t line_start = offset;
        while (offset < headers_length && headers[offset] != '\r' && headers[offset] != '\n')
            ++offset;
        if (offset == line_start)
            break;

        const char* colon = nullptr;
        for (size_t i = line_start; i < offset; ++i) {
            if (headers[i] == ':') {
                colon = headers + i;
                break;
            }
        }
        if (!colon)
            return fota_error_t::transport;

        size_t name_length = static_cast<size_t>(colon - (headers + line_start));
        const char* value = colon + 1U;
        while (value < headers + offset && (*value == ' ' || *value == '\t'))
            ++value;
        size_t value_length = static_cast<size_t>((headers + offset) - value);

        if (header_name_equal(headers + line_start, name_length, "Content-Length", 14U)) {
            uint32_t length = 0U;
            if (!parse_decimal(value, value_length, length)) {
                return fota_error_t::transport;
            }
            response.content_length = length;
            response.content_length_present = true;
        } else if (header_name_equal(headers + line_start, name_length, "Transfer-Encoding", 17U)) {
            if (header_value_equal(value, value_length, "chunked")) {
                response.chunked = true;
            } else {
                return fota_error_t::transport;
            }
        }
    }
    if (response.content_length_present && response.chunked) {
        return fota_error_t::transport;
    }
    return fota_error_t::ok;
}
} // namespace fota
