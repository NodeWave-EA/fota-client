#pragma once

#include "fota/fota_error.h"
#include "fota/fota_identity.h"
#include "fota/fota_types.h"

#include <stddef.h>
#include <stdint.h>

namespace fota {
class IDevice;
class ICrypto;

/** @brief Device-authenticate request matching POST /api/v1/devices/authenticate. */
struct fota_auth_request_t {
    char device_id[64];
    char device_secret[65];
};

/** @brief Device-authenticate response matching OpenAPI DeviceAuthTokenResponseDto. */
struct fota_auth_response_t {
    char token[512];
    char token_type[16];
    uint64_t expires_in;
};

/**
 * @brief Builds a fixed-size JSON request for the existing device-authenticate endpoint.
 * @param request Validated secret-based identity.
 * @param out Caller-owned output buffer.
 * @param out_size Available output bytes.
 * @pre out is non-null and out_size is nonzero.
 * @post out is modified only on success.
 */
fota_error_t fota_auth_build_request(const fota_auth_request_t& request, char* out,
                                     size_t out_size);

/**
 * @brief Parses the fixed fields returned by POST /api/v1/devices/authenticate.
 *
 * Unknown fields are ignored. The token_type must be exactly "Bearer".
 * expires_in must be 1..2592000 seconds.
 *
 * @param json Null-terminated response body; borrowed.
 * @param out Caller-owned parsed response.
 */
fota_error_t fota_auth_parse_response(const char* json, fota_auth_response_t& out);

/**
 * @brief Resolves an authorization header for the selected credential mode.
 *
 * Static API-key mode creates `Bearer <api_key>`.
 * Device-secret mode requires device JWT exchange outside this Phase 2 helper.
 *
 * @param device Identity/credential provider; borrowed.
 * @param out Caller-owned fixed-size header buffer.
 * @param out_size Available output bytes.
 */
fota_error_t fota_auth_resolve_header(const IDevice& device, char* out, size_t out_size);

/**
 * @brief Pins or rejects an auto-fetched signing public key by key ID.
 *
 * When no trusted key ID is configured, auto-fetch is rejected. A fetched
 * key ID must exactly match the provisioned trust anchor.
 */
fota_error_t fota_auth_validate_signing_key(const fota_signing_trust_t& trusted,
                                            const char* fetched_key_id,
                                            const char* fetched_algorithm);
} // namespace fota
