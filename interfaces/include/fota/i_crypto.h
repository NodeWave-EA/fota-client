#pragma once

#include <stddef.h>
#include <stdint.h>

#include "fota/fota_error.h"
#include "fota/fota_types.h"

namespace fota {
/** @brief Native cryptographic hash and verification contract. */
class ICrypto {
public:
    virtual ~ICrypto() {}

    /** @brief Initializes a SHA-256 streaming context. */
    virtual fota_error_t hash_sha256_init() = 0;

    /** @brief Adds caller-owned bytes to the active SHA-256 context. */
    virtual fota_error_t hash_sha256_update(fota_byte_span_t data) = 0;

    /** @brief Finalizes SHA-256 into a caller-provided 32-byte buffer. */
    virtual fota_error_t hash_sha256_finish(uint8_t digest[32]) = 0;

    /**
     * @brief Verifies a signature using native platform crypto.
     * @param digest Caller-owned 32-byte SHA-256 digest.
     * @param signature Caller-owned encoded signature bytes.
     * @param public_key Caller-owned encoded public key bytes.
     * @param algorithm Null-terminated algorithm identifier.
     * @return ok or signature_invalid/invalid_argument/crypto/not_supported.
     * @threadsafe Adapter-dependent; callers must not mutate public_key/signature during call.
     */
    virtual fota_error_t verify_signature(fota_byte_span_t digest,
                                          fota_byte_span_t signature,
                                          fota_byte_span_t public_key,
                                          const char *algorithm) = 0;

    /**
     * @brief Signs a caller-owned digest with a platform-resident private key.
     *
     * @param digest Caller-owned SHA-256 digest.
     * @param key_id Platform opaque key identifier; not a PEM or private-key pointer.
     * @param signature_out Caller-owned fixed-size output.
     * @param signature_length Receives encoded signature length.
     * @return ok, invalid_argument, crypto, or not_supported.
     * @pre key_id names a provisioned key owned by the platform.
     * @post No private-key material is copied into core memory.
     */
    virtual fota_error_t sign_sha256(fota_byte_span_t digest,
                                     const char *key_id,
                                     fota_mutable_span_t signature_out,
                                     size_t &signature_length) = 0;
};
} // namespace fota
