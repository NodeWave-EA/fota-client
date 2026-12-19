#pragma once

#include "fota/fota_config.h"
#include "fota/fota_error.h"
#include "fota/fota_identity.h"
#include "fota/fota_state.h"
#include "fota/fota_update.h"
#include "fota/fota_verify.h"
#include "fota/fota_transport.h"

namespace fota {
class ITransport;
class IUpdater;
class IStorage;
class ICrypto;
class IDevice;
class ISystem;
class IClock;
class ILogger;

/** @brief Fixed-size non-owning dependency bundle for FotaClient. */
struct fota_dependencies_t {
    ITransport &transport;
    IUpdater &updater;
    IStorage *storage;
    ICrypto &crypto;
    IDevice &device;
    ISystem &system;
    IClock &clock;
    ILogger &logger;
};

/** @brief Fixed-size OTA manifest used by the portable client. */
struct fota_client_manifest_t {
    bool update_available;
    char version[32];
    char firmware_id[64];
    char hardware_model[64];
    char sha256_hex[65];
    char hash_algorithm[16];
    char signature_base64[512];
    char signature_algorithm[16];
    char public_key_id[32];
    char download_url[512];
    uint32_t file_size;
    uint32_t expires_in;
    uint32_t check_interval_seconds;
};

/**
 * @brief Non-blocking, HAL-only FOTA state machine.
 *
 * All pointers/references are borrowed. Buffers and manifests are caller/instance
 * fixed-size storage. Core never owns or allocates platform resources.
 */
class FotaClient {
public:
    FotaClient(fota_dependencies_t dependencies,
               fota_config_t config,
               fota_pinned_signing_key_t trust,
               const char *server_url,
               const char *hardware_model,
               const char *current_version);

    fota_error_t begin();
    fota_error_t tick();
    fota_error_t cancel();
    fota_error_t confirm_healthy();

    fota_state_t state() const { return state_; }
    fota_error_t last_error() const { return last_error_; }

private:
    fota_error_t check_update();
    fota_error_t open_download();
    fota_error_t download_chunk();
    fota_error_t verify_and_commit();
    fota_error_t report_progress(const char *status);

    fota_dependencies_t dependencies_;
    fota_config_t config_;
    fota_pinned_signing_key_t trust_;
    char server_url_[512];
    char hardware_model_[64];
    char current_version_[32];
    char authorization_[640];
    fota_state_t state_;
    fota_error_t last_error_;
    uint64_t last_check_ms_;
    uint64_t manifest_expiry_ms_;
    uint32_t effective_check_interval_ms_;
    fota_client_manifest_t manifest_;
    fota_verification_manifest_t verification_manifest_;
    fota_update_session_t update_session_;
    uint8_t chunk_[4096];
};
} // namespace fota
