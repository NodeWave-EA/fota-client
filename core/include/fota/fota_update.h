#pragma once

#include <stddef.h>
#include <stdint.h>

#include "fota/fota_error.h"
#include "fota/fota_types.h"
#include "fota/fota_verify.h"

namespace fota {
class IUpdater;
class IStorage;
class ICrypto;
class IClock;

/** @brief Update-session state. Transitions are terminal on verification failure. */
enum class fota_update_state_t : uint8_t {
    idle,
    preparing,
    downloading,
    verifying,
    verified,
    finalized,
    activated,
    aborted,
    failed
};

/** @brief Caller-provided progress snapshot; no heap allocation. */
struct fota_update_progress_t {
    size_t bytes_received;
    uint32_t image_size;
    uint8_t percentage;
};

/** @brief A bounded update session owning no dependency objects. */
struct fota_update_session_t {
    fota_update_state_t state;
    uint32_t image_size;
    size_t bytes_received;
    char staging_name[128];
};

/**
 * @brief Starts a streaming OTA session.
 *
 * IStorage may be null. If supplied, it is opened in replace mode and each
 * chunk is staged only as an audit/recovery copy; staged data is never used
 * to activate an image before verification is complete.
 */
fota_error_t fota_update_begin(fota_update_session_t &session,
                               IUpdater &updater,
                               IStorage *storage,
                               ICrypto &crypto,
                               uint32_t image_size);

/**
 * @brief Processes one bounded chunk.
 *
 * Updates SHA-256, optional storage, and updater only after size/count checks.
 * Any write or truncation failure aborts through IUpdater.
 */
fota_error_t fota_update_write_chunk(fota_update_session_t &session,
                                     IUpdater &updater,
                                     IStorage *storage,
                                     ICrypto &crypto,
                                     fota_byte_span_t chunk,
                                     fota_update_progress_t &progress);

/**
 * @brief Verifies exact completion, SHA-256, and pinned signature.
 *
 * finalize() and activate() are called only after every check succeeds.
 * On failure abort() is called and no boot partition is activated.
 */
fota_error_t fota_update_verify_finalize_activate(
    fota_update_session_t &session,
    IUpdater &updater,
    IStorage *storage,
    ICrypto &crypto,
    const char *current_version,
    const fota_verification_manifest_t &manifest,
    const fota_pinned_signing_key_t &trusted_key,
    bool activate);

/**
 * @brief Verifies, finalizes, and activates only while the manifest is unexpired.
 *
 * The monotonic deadline is checked before finalization and immediately before
 * activation. On expiry the session is aborted and activation is not requested.
 */
fota_error_t fota_update_verify_finalize_activate_until(
    fota_update_session_t &session,
    IUpdater &updater,
    IStorage *storage,
    ICrypto &crypto,
    const char *current_version,
    const fota_verification_manifest_t &manifest,
    const fota_pinned_signing_key_t &trusted_key,
    bool activate,
    IClock &clock,
    uint64_t expires_at_ms);

/** @brief Aborts an update and closes optional storage. */
fota_error_t fota_update_abort(fota_update_session_t &session,
                               IUpdater &updater,
                               IStorage *storage);

/** @brief Confirms or rejects the running image through IUpdater. */
fota_error_t fota_update_confirm_healthy(IUpdater &updater);
fota_error_t fota_update_reject_and_rollback(IUpdater &updater);
} // namespace fota
