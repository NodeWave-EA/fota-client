#include "fota/fota_update.h"
#include "fota/i_clock.h"
#include "fota/i_crypto.h"
#include "fota/i_storage.h"
#include "fota/i_updater.h"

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

class MockUpdater : public fota::IUpdater {
public:
    fota::fota_error_t result;
    bool began;
    bool finalized;
    bool activated;
    bool aborted;
    bool confirmed;
    bool rejected;
    size_t capacity;
    size_t written;
    size_t write_limit;

    MockUpdater()
        : result(fota::fota_error_t::ok),
          began(false), finalized(false), activated(false),
          aborted(false), confirmed(false), rejected(false),
          capacity(4096U), written(0U), write_limit(SIZE_MAX) {}

    fota::fota_error_t check_capacity(size_t size) override {
        if (result != fota::fota_error_t::ok) return result;
        return size <= capacity ? fota::fota_error_t::ok
                                : fota::fota_error_t::insufficient_capacity;
    }
    fota::fota_error_t begin(size_t) override {
        began = true;
        return result;
    }
    fota::fota_error_t write(fota::fota_byte_span_t data, size_t &count) override {
        if (result != fota::fota_error_t::ok) return result;
        count = data.length > write_limit ? write_limit : data.length;
        written += count;
        return fota::fota_error_t::ok;
    }
    fota::fota_error_t finalize() override {
        if (result != fota::fota_error_t::ok) return result;
        finalized = true;
        return fota::fota_error_t::ok;
    }
    fota::fota_error_t activate() override {
        if (result != fota::fota_error_t::ok) return result;
        activated = true;
        return fota::fota_error_t::ok;
    }
    fota::fota_error_t abort() override {
        aborted = true;
        began = false;
        return fota::fota_error_t::ok;
    }
    fota::fota_error_t confirm_healthy() override {
        confirmed = true;
        return fota::fota_error_t::ok;
    }
    fota::fota_error_t reject_and_rollback() override {
        rejected = true;
        return fota::fota_error_t::rollback;
    }
};

class MockStorage : public fota::IStorage {
public:
    fota::fota_error_t result;
    bool opened;
    bool closed;
    bool removed;
    size_t written;

    MockStorage()
        : result(fota::fota_error_t::ok),
          opened(false), closed(false), removed(false), written(0U) {}

    fota::fota_error_t get_size(const char *, size_t &size_out) override {
        size_out = written;
        return result;
    }
    fota::fota_error_t open(const char *, bool) override {
        if (result != fota::fota_error_t::ok) return result;
        opened = true;
        return fota::fota_error_t::ok;
    }
    fota::fota_error_t write(fota::fota_byte_span_t data) override {
        if (result != fota::fota_error_t::ok) return result;
        written += data.length;
        return fota::fota_error_t::ok;
    }
    fota::fota_error_t close() override {
        closed = true;
        return result;
    }
    fota::fota_error_t remove(const char *) override {
        removed = true;
        return result;
    }
};

class MockCrypto : public fota::ICrypto {
public:
    fota::fota_error_t result;
    fota::fota_error_t signature_result;
    bool signature_called;

    MockCrypto()
        : result(fota::fota_error_t::ok),
          signature_result(fota::fota_error_t::ok),
          signature_called(false) {}

    fota::fota_error_t hash_sha256_init() override { return result; }
    fota::fota_error_t hash_sha256_update(fota::fota_byte_span_t) override {
        return result;
    }
    fota::fota_error_t hash_sha256_finish(uint8_t digest[32]) override {
        if (result != fota::fota_error_t::ok) return result;
        std::memset(digest, 0x5a, 32U);
        return fota::fota_error_t::ok;
    }
    fota::fota_error_t verify_signature(fota::fota_byte_span_t,
                                        fota::fota_byte_span_t,
                                        fota::fota_byte_span_t,
                                        const char *) override {
        signature_called = true;
        return signature_result;
    }
    fota::fota_error_t sign_sha256(fota::fota_byte_span_t,
                                   const char *,
                                   fota::fota_mutable_span_t,
                                   size_t &length) override {
        length = 0U;
        return fota::fota_error_t::not_supported;
    }
};

class AdvancingClock : public fota::IClock {
public:
    uint64_t before_finalize;
    uint64_t before_activate;
    mutable unsigned calls;

    AdvancingClock(uint64_t finalize_time, uint64_t activate_time)
        : before_finalize(finalize_time), before_activate(activate_time),
          calls(0U) {}

    uint64_t now_ms() const override {
        return calls++ == 0U ? before_finalize : before_activate;
    }

    fota::fota_error_t wall_time_seconds(uint64_t &) const override {
        return fota::fota_error_t::not_supported;
    }
};

void make_manifest(fota::fota_verification_manifest_t &manifest) {
    std::memset(&manifest, 0, sizeof(manifest));
    std::strcpy(manifest.version, "2.0.0");
    for (size_t i = 0; i < 32U; ++i) {
        manifest.sha256_hex[i * 2U] = '5';
        manifest.sha256_hex[i * 2U + 1U] = 'a';
    }
    std::strcpy(manifest.signature_base64,
                "QUJDREVGR0hJSktMTU5PUFFSU1RVVldYWVo=");
    std::strcpy(manifest.signature_algorithm, "ECDSA_P256");
    std::strcpy(manifest.public_key_id, "firmware-key-1");
    manifest.image_size = 1024U;
}

void make_trust(fota::fota_pinned_signing_key_t &trust) {
    std::memset(&trust, 0, sizeof(trust));
    std::strcpy(trust.key_id, "firmware-key-1");
    std::strcpy(trust.algorithm, "ECDSA_P256");
    std::strcpy(trust.public_key_pem,
                "-----BEGIN PUBLIC KEY-----test");
}

void test_streaming_optional_storage() {
    MockUpdater updater;
    MockCrypto crypto;
    MockStorage storage;
    fota::fota_update_session_t session = {
        fota::fota_update_state_t::idle, 1024U, 0U, {0}
    };

    expect(fota::fota_update_begin(session, updater, &storage, crypto, 1024U) ==
               fota::fota_error_t::ok &&
               updater.began && storage.opened,
           "update with optional storage must begin");

    uint8_t chunk[512];
    std::memset(chunk, 0x11, sizeof(chunk));
    fota::fota_update_progress_t progress = {0U, 0U, 0U};
    fota::fota_byte_span_t span = {chunk, sizeof(chunk)};
    expect(fota::fota_update_write_chunk(
               session, updater, &storage, crypto, span, progress) ==
               fota::fota_error_t::ok &&
               session.bytes_received == 512U &&
               progress.percentage == 50U,
           "bounded chunk write must progress");

    span.length = 256U;
    expect(fota::fota_update_write_chunk(
               session, updater, &storage, crypto, span, progress) ==
               fota::fota_error_t::ok,
           "second bounded chunk must succeed");

    span.length = 256U;
    expect(fota::fota_update_write_chunk(
               session, updater, &storage, crypto, span, progress) ==
               fota::fota_error_t::ok,
           "final streaming chunk must succeed");

    fota::fota_verification_manifest_t manifest;
    fota::fota_pinned_signing_key_t trust;
    make_manifest(manifest);
    make_trust(trust);

    expect(fota::fota_update_verify_finalize_activate(
               session, updater, &storage, crypto, "1.0.0",
               manifest, trust, true) ==
               fota::fota_error_t::ok &&
               updater.finalized && updater.activated &&
               storage.closed,
           "verified update must finalize and activate");

    fota::fota_update_session_t streaming = {
        fota::fota_update_state_t::idle, 1024U, 0U, {0}
    };
    MockUpdater streaming_updater;
    expect(fota::fota_update_begin(
               streaming, streaming_updater, nullptr, crypto, 1024U) ==
               fota::fota_error_t::ok,
           "update without storage adapter must begin");
}

void test_abort_failures() {
    MockUpdater updater;
    MockStorage storage;
    MockCrypto crypto;
    fota::fota_update_session_t session = {
        fota::fota_update_state_t::idle, 128U, 0U, {0}
    };
    expect(fota::fota_update_begin(session, updater, &storage, crypto, 128U) ==
               fota::fota_error_t::ok,
           "abort-failure setup must begin");

    uint8_t chunk[129];
    fota::fota_update_progress_t progress = {0U, 0U, 0U};
    fota::fota_byte_span_t span = {chunk, sizeof(chunk)};
    expect(fota::fota_update_write_chunk(
               session, updater, &storage, crypto, span, progress) ==
               fota::fota_error_t::invalid_argument &&
               updater.aborted,
           "oversize chunk must abort");

    fota::fota_update_session_t write_session = {
        fota::fota_update_state_t::idle, 128U, 0U, {0}
    };
    MockUpdater partial_updater;
    partial_updater.write_limit = 4U;
    expect(fota::fota_update_begin(
               write_session, partial_updater, nullptr, crypto, 128U) ==
               fota::fota_error_t::ok,
           "partial-write setup must begin");
    uint8_t small[16];
    span = {small, sizeof(small)};
    expect(fota::fota_update_write_chunk(
               write_session, partial_updater, nullptr, crypto,
               span, progress) == fota::fota_error_t::flash &&
               partial_updater.aborted,
           "short updater write must abort");
}

void test_hash_signature_and_truncation() {
    MockUpdater updater;
    MockStorage storage;
    MockCrypto crypto;
    fota::fota_update_session_t session = {
        fota::fota_update_state_t::idle, 32U, 0U, {0}
    };
    expect(fota::fota_update_begin(session, updater, &storage, crypto, 32U) ==
               fota::fota_error_t::ok,
           "verification setup must begin");

    uint8_t data[32];
    std::memset(data, 0x33, sizeof(data));
    fota::fota_update_progress_t progress = {0U, 0U, 0U};
    fota::fota_byte_span_t span = {data, sizeof(data)};
    expect(fota::fota_update_write_chunk(
               session, updater, &storage, crypto, span, progress) ==
               fota::fota_error_t::ok,
           "verification image chunk must write");

    fota::fota_verification_manifest_t manifest;
    fota::fota_pinned_signing_key_t trust;
    make_manifest(manifest);
    make_trust(trust);
    manifest.image_size = 32U;
    std::memset(manifest.sha256_hex, '0', 64U);
    manifest.sha256_hex[64] = '\0';

    expect(fota::fota_update_verify_finalize_activate(
               session, updater, &storage, crypto, "1.0.0",
               manifest, trust, true) ==
               fota::fota_error_t::hash_mismatch &&
               updater.aborted && !updater.finalized && !updater.activated,
           "hash mismatch must abort before finalize or activate");

    fota::fota_update_session_t signature_session = {
        fota::fota_update_state_t::idle, 32U, 0U, {0}
    };
    MockUpdater signature_updater;
    MockCrypto signature_crypto;
    signature_crypto.signature_result = fota::fota_error_t::signature_invalid;
    expect(fota::fota_update_begin(
               signature_session, signature_updater, nullptr,
               signature_crypto, 32U) == fota::fota_error_t::ok,
           "signature setup must begin");
    expect(fota::fota_update_write_chunk(
               signature_session, signature_updater, nullptr,
               signature_crypto, span, progress) == fota::fota_error_t::ok,
           "signature setup chunk must write");
    make_manifest(manifest);
    manifest.image_size = 32U;
    expect(fota::fota_update_verify_finalize_activate(
               signature_session, signature_updater, nullptr,
               signature_crypto, "1.0.0", manifest, trust, true) ==
               fota::fota_error_t::signature_invalid &&
               signature_updater.aborted &&
               !signature_updater.finalized &&
               !signature_updater.activated,
           "signature failure must abort before activation");

    fota::fota_update_session_t truncated = {
        fota::fota_update_state_t::idle, 64U, 0U, {0}
    };
    MockUpdater truncated_updater;
    expect(fota::fota_update_begin(
               truncated, truncated_updater, nullptr, crypto, 64U) ==
               fota::fota_error_t::ok,
           "truncation setup must begin");
    make_manifest(manifest);
    manifest.image_size = 64U;
    expect(fota::fota_update_verify_finalize_activate(
               truncated, truncated_updater, nullptr, crypto,
               "1.0.0", manifest, trust, true) ==
               fota::fota_error_t::invalid_argument &&
               truncated_updater.aborted,
           "truncated payload must abort");
}

void test_rollback() {
    MockUpdater updater;
    expect(fota::fota_update_confirm_healthy(updater) ==
               fota::fota_error_t::ok && updater.confirmed,
           "healthy update must confirm");
    expect(fota::fota_update_reject_and_rollback(updater) ==
               fota::fota_error_t::rollback && updater.rejected,
           "rollback rejection must propagate");
}

void test_expiry_before_activation() {
    MockUpdater updater;
    MockCrypto crypto;
    fota::fota_update_session_t session = {
        fota::fota_update_state_t::idle, 32U, 0U, {0}
    };
    expect(fota::fota_update_begin(session, updater, nullptr, crypto, 32U) ==
               fota::fota_error_t::ok,
           "expiry verification setup must begin");

    uint8_t bytes[32];
    std::memset(bytes, 0x11, sizeof(bytes));
    fota::fota_update_progress_t progress = {0U, 0U, 0U};
    expect(fota::fota_update_write_chunk(
               session, updater, nullptr, crypto,
               {bytes, sizeof(bytes)}, progress) == fota::fota_error_t::ok,
           "expiry verification image chunk must write");

    fota::fota_verification_manifest_t manifest;
    fota::fota_pinned_signing_key_t trust;
    make_manifest(manifest);
    make_trust(trust);
    manifest.image_size = 32U;
    AdvancingClock clock(999U, 1000U);
    expect(fota::fota_update_verify_finalize_activate_until(
               session, updater, nullptr, crypto, "1.0.0", manifest, trust,
               true, clock, 1000U) == fota::fota_error_t::timeout &&
               updater.finalized && updater.aborted && !updater.activated,
           "expiry immediately before activation must abort without activating");
}
} // namespace

int main() {
    test_streaming_optional_storage();
    test_abort_failures();
    test_hash_signature_and_truncation();
    test_rollback();
    test_expiry_before_activation();
    if (failures != 0) return 1;
    std::printf("PASS: fota update tests\n");
    return 0;
}
