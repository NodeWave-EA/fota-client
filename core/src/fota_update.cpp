#include "fota/fota_update.h"

#include "fota/i_crypto.h"
#include "fota/i_clock.h"
#include "fota/i_storage.h"
#include "fota/i_updater.h"

#include <cstdio>
#include <cstring>

namespace fota {
namespace {
fota_error_t abort_session(fota_update_session_t &session,
                           IUpdater &updater,
                           IStorage *storage) {
    session.state = fota_update_state_t::aborted;
    fota_error_t storage_result = fota_error_t::ok;
    if (storage) storage_result = storage->close();
    fota_error_t updater_result = updater.abort();
    if (storage_result != fota_error_t::ok) return storage_result;
    return updater_result;
}
} // namespace

fota_error_t fota_update_begin(fota_update_session_t &session,
                               IUpdater &updater,
                               IStorage *storage,
                               ICrypto &crypto,
                               uint32_t image_size) {
    session.state = fota_update_state_t::idle;
    session.image_size = image_size;
    session.bytes_received = 0U;
    session.staging_name[0] = '\0';

    if (image_size == 0U) return fota_error_t::invalid_argument;
    fota_error_t capacity = updater.check_capacity(image_size);
    if (capacity != fota_error_t::ok) return capacity;
    fota_error_t hashing = crypto.hash_sha256_init();
    if (hashing != fota_error_t::ok) return hashing;
    fota_error_t begun = updater.begin(image_size);
    if (begun != fota_error_t::ok) return begun;

    if (storage) {
        std::snprintf(session.staging_name, sizeof(session.staging_name),
                      "firmware-%u.bin",
                      static_cast<unsigned>(image_size));
        fota_error_t staged = storage->open(session.staging_name, false);
        if (staged != fota_error_t::ok) {
            (void)updater.abort();
            session.state = fota_update_state_t::failed;
            return staged;
        }
    }
    session.state = fota_update_state_t::downloading;
    return fota_error_t::ok;
}

fota_error_t fota_update_write_chunk(fota_update_session_t &session,
                                     IUpdater &updater,
                                     IStorage *storage,
                                     ICrypto &crypto,
                                     fota_byte_span_t chunk,
                                     fota_update_progress_t &progress) {
    progress.bytes_received = session.bytes_received;
    progress.image_size = session.image_size;
    progress.percentage = session.image_size == 0U ? 0U :
        static_cast<uint8_t>((session.bytes_received * 100U) / session.image_size);

    if (session.state != fota_update_state_t::downloading ||
        !chunk.data || chunk.length == 0U ||
        session.bytes_received + chunk.length > session.image_size) {
        (void)abort_session(session, updater, storage);
        return fota_error_t::invalid_argument;
    }

    fota_error_t hashing = crypto.hash_sha256_update(chunk);
    if (hashing != fota_error_t::ok) {
        (void)abort_session(session, updater, storage);
        return hashing;
    }

    if (storage) {
        fota_error_t staged = storage->write(chunk);
        if (staged != fota_error_t::ok) {
            (void)abort_session(session, updater, storage);
            return staged;
        }
    }

    size_t written = 0U;
    fota_error_t written_result = updater.write(chunk, written);
    if (written_result != fota_error_t::ok || written != chunk.length) {
        (void)abort_session(session, updater, storage);
        return written_result == fota_error_t::ok
                   ? fota_error_t::flash
                   : written_result;
    }

    session.bytes_received += written;
    progress.bytes_received = session.bytes_received;
    progress.image_size = session.image_size;
    progress.percentage = session.image_size == 0U ? 0U :
        static_cast<uint8_t>((session.bytes_received * 100U) / session.image_size);
    return fota_error_t::ok;
}

namespace {
fota_error_t verify_finalize_activate(
    fota_update_session_t &session,
    IUpdater &updater,
    IStorage *storage,
    ICrypto &crypto,
    const char *current_version,
    const fota_verification_manifest_t &manifest,
    const fota_pinned_signing_key_t &trusted_key,
    bool activate,
    IClock *clock,
    uint64_t expires_at_ms) {
    if (session.state != fota_update_state_t::downloading ||
        session.bytes_received != session.image_size ||
        session.image_size == 0U ||
        session.image_size != manifest.image_size) {
        (void)abort_session(session, updater, storage);
        return fota_error_t::invalid_argument;
    }
    fota_error_t manifest_result = fota_verify_manifest(
        manifest, current_version, session.image_size);
    if (manifest_result != fota_error_t::ok) {
        (void)abort_session(session, updater, storage);
        return manifest_result;
    }

    session.state = fota_update_state_t::verifying;
    uint8_t digest[32];
    fota_error_t digest_result = crypto.hash_sha256_finish(digest);
    if (digest_result != fota_error_t::ok) {
        (void)abort_session(session, updater, storage);
        return digest_result;
    }

    fota_byte_span_t digest_span = {digest, sizeof(digest)};
    fota_error_t verified = fota_verify_firmware(
        crypto, digest_span, manifest, trusted_key);
    if (verified != fota_error_t::ok) {
        (void)abort_session(session, updater, storage);
        return verified;
    }

    session.state = fota_update_state_t::verified;
    if (clock && clock->now_ms() >= expires_at_ms) {
        (void)abort_session(session, updater, storage);
        return fota_error_t::timeout;
    }
    fota_error_t finalized = updater.finalize();
    if (finalized != fota_error_t::ok) {
        (void)abort_session(session, updater, storage);
        return finalized;
    }
    session.state = fota_update_state_t::finalized;

    if (storage) {
        fota_error_t closed = storage->close();
        if (closed != fota_error_t::ok) {
            (void)abort_session(session, updater, storage);
            return closed;
        }
    }

    if (activate) {
        if (clock && clock->now_ms() >= expires_at_ms) {
            (void)abort_session(session, updater, storage);
            return fota_error_t::timeout;
        }
        fota_error_t activated = updater.activate();
        if (activated != fota_error_t::ok) {
            (void)abort_session(session, updater, storage);
            return activated;
        }
        session.state = fota_update_state_t::activated;
    }
    return fota_error_t::ok;
}
} // namespace

fota_error_t fota_update_verify_finalize_activate(
    fota_update_session_t &session,
    IUpdater &updater,
    IStorage *storage,
    ICrypto &crypto,
    const char *current_version,
    const fota_verification_manifest_t &manifest,
    const fota_pinned_signing_key_t &trusted_key,
    bool activate) {
    return verify_finalize_activate(session, updater, storage, crypto,
                                    current_version, manifest, trusted_key,
                                    activate, nullptr, 0U);
}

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
    uint64_t expires_at_ms) {
    if (expires_at_ms == 0U) return fota_error_t::invalid_argument;
    return verify_finalize_activate(session, updater, storage, crypto,
                                    current_version, manifest, trusted_key,
                                    activate, &clock, expires_at_ms);
}

fota_error_t fota_update_abort(fota_update_session_t &session,
                               IUpdater &updater,
                               IStorage *storage) {
    fota_error_t result = abort_session(session, updater, storage);
    return result == fota_error_t::ok ? fota_error_t::cancelled : result;
}

fota_error_t fota_update_confirm_healthy(IUpdater &updater) {
    return updater.confirm_healthy();
}

fota_error_t fota_update_reject_and_rollback(IUpdater &updater) {
    return updater.reject_and_rollback();
}
} // namespace fota
