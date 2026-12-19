#include "fota/fota_client.h"

#include "fota/fota_auth.h"
#include "fota/fota_logging.h"
#include "fota/i_clock.h"
#include "fota/i_crypto.h"
#include "fota/i_device.h"
#include "fota/i_logger.h"
#include "fota/i_system.h"
#include "fota/i_transport.h"

#include <cstdio>
#include <cstring>

namespace fota {
namespace {
void copy_fixed(char *out, size_t out_size, const char *value) {
    if (!out || out_size == 0U) return;
    if (!value) {
        out[0] = '\0';
        return;
    }
    const size_t length = std::strlen(value);
    if (length >= out_size) {
        std::memcpy(out, value, out_size - 1U);
        out[out_size - 1U] = '\0';
    } else {
        std::memcpy(out, value, length + 1U);
    }
}

const char *find_key(const char *json, const char *key) {
    if (!json || !key) return nullptr;
    char marker[96];
    if (std::snprintf(marker, sizeof(marker), "\"%s\"", key) < 0) return nullptr;
    return std::strstr(json, marker);
}

bool extract_string(const char *json, const char *key,
                    char *out, size_t out_size) {
    const char *key_pos = find_key(json, key);
    if (!key_pos || !out || out_size == 0U) return false;
    char marker[96];
    if (std::snprintf(marker, sizeof(marker), "\"%s\"", key) < 0) return false;
    const char *colon = std::strchr(key_pos + std::strlen(marker), ':');
    if (!colon) return false;
    ++colon;
    while (*colon == ' ' || *colon == '\t') ++colon;
    if (*colon != '"') return false;
    ++colon;
    size_t used = 0U;
    while (*colon && *colon != '"') {
        if (*colon == '\\') return false;
        if (used + 1U >= out_size) return false;
        out[used++] = *colon++;
    }
    if (*colon != '"') return false;
    out[used] = '\0';
    return true;
}

bool extract_bool(const char *json, const char *key, bool &out) {
    const char *key_pos = find_key(json, key);
    if (!key_pos) return false;
    char marker[96];
    if (std::snprintf(marker, sizeof(marker), "\"%s\"", key) < 0) return false;
    const char *colon = std::strchr(key_pos + std::strlen(marker), ':');
    if (!colon) return false;
    ++colon;
    while (*colon == ' ' || *colon == '\t') ++colon;
    if (std::strncmp(colon, "true", 4U) == 0) {
        out = true;
        return true;
    }
    if (std::strncmp(colon, "false", 5U) == 0) {
        out = false;
        return true;
    }
    return false;
}

bool extract_uint32(const char *json, const char *key, uint32_t &out) {
    const char *key_pos = find_key(json, key);
    if (!key_pos) return false;
    char marker[96];
    if (std::snprintf(marker, sizeof(marker), "\"%s\"", key) < 0) return false;
    const char *colon = std::strchr(key_pos + std::strlen(marker), ':');
    if (!colon) return false;
    ++colon;
    while (*colon == ' ' || *colon == '\t') ++colon;
    uint64_t value = 0U;
    while (*colon >= '0' && *colon <= '9') {
        value = value * 10U + static_cast<uint32_t>(*colon - '0');
        if (value > UINT32_MAX) return false;
        ++colon;
    }
    out = static_cast<uint32_t>(value);
    return true;
}
} // namespace

FotaClient::FotaClient(fota_dependencies_t dependencies,
                       fota_config_t config,
                       fota_pinned_signing_key_t trust,
                       const char *server_url,
                       const char *hardware_model,
                       const char *current_version)
    : dependencies_(dependencies),
      config_(config),
      trust_(trust),
      state_(fota_state_t::idle),
      last_error_(fota_error_t::ok),
      last_check_ms_(0U) {
    copy_fixed(server_url_, sizeof(server_url_), server_url);
    copy_fixed(hardware_model_, sizeof(hardware_model_), hardware_model);
    copy_fixed(current_version_, sizeof(current_version_), current_version);
    authorization_[0] = '\0';
    std::memset(&manifest_, 0, sizeof(manifest_));
    std::memset(&verification_manifest_, 0, sizeof(verification_manifest_));
    std::memset(&update_session_, 0, sizeof(update_session_));
}

fota_error_t FotaClient::begin() {
    fota_error_t config_result = fota_config_validate(config_);
    if (config_result != fota_error_t::ok) return config_result;
    if (!dependencies_.transport.tls_verification_configured() &&
        server_url_[0] != '\0') {
        char host[128];
        char path[512];
        uint16_t port = 0U;
        bool is_https = false;
        fota_error_t url_result = fota_transport_parse_url(
            server_url_, host, sizeof(host), path, sizeof(path), port, is_https);
        if (url_result != fota_error_t::ok) return url_result;
        if (is_https) return fota_error_t::unauthorized;
    }

    char id[64];
    char model[64];
    char version[32];
    fota_error_t id_result = dependencies_.device.get_device_id(id, sizeof(id));
    fota_error_t model_result =
        dependencies_.device.get_hardware_model(model, sizeof(model));
    fota_error_t version_result =
        dependencies_.device.get_current_version(version, sizeof(version));
    if (id_result == fota_error_t::ok && model_result == fota_error_t::ok &&
        version_result == fota_error_t::ok) {
        if (model[0] != '\0') copy_fixed(hardware_model_, sizeof(hardware_model_), model);
        if (version[0] != '\0') copy_fixed(current_version_, sizeof(current_version_), version);
    }

    fota_error_t auth_result =
        fota_auth_resolve_header(dependencies_.device,
                                 authorization_, sizeof(authorization_));
    if (auth_result != fota_error_t::ok &&
        auth_result != fota_error_t::unauthorized) {
        return auth_result;
    }
    state_ = fota_state_t::idle;
    last_error_ = fota_error_t::ok;
    last_check_ms_ = 0U;
    return fota_error_t::ok;
}

fota_error_t FotaClient::tick() {
    switch (state_) {
        case fota_state_t::idle: {
            const uint64_t now = dependencies_.clock.now_ms();
            if (last_check_ms_ == 0U ||
                now - last_check_ms_ >= config_.check_interval_ms) {
                last_check_ms_ = now;
                state_ = fota_state_t::initializing;
            }
            return fota_error_t::ok;
        }
        case fota_state_t::initializing:
            state_ = fota_state_t::connecting;
            return fota_error_t::ok;
        case fota_state_t::connecting:
            state_ = fota_state_t::authenticating;
            return fota_error_t::ok;
        case fota_state_t::authenticating:
            state_ = fota_state_t::checking_update;
            return fota_error_t::ok;
        case fota_state_t::checking_update:
            return check_update();
        case fota_state_t::update_available:
            return open_download();
        case fota_state_t::downloading:
            return download_chunk();
        case fota_state_t::verifying_firmware:
            return verify_and_commit();
        case fota_state_t::boot_validation:
            return confirm_healthy();
        case fota_state_t::completed:
            state_ = fota_state_t::idle;
            return fota_error_t::ok;
        case fota_state_t::failed:
        case fota_state_t::cancelled:
            state_ = fota_state_t::idle;
            return last_error_;
        default:
            last_error_ = fota_error_t::invalid_state;
            state_ = fota_state_t::failed;
            return last_error_;
    }
}

fota_error_t FotaClient::check_update() {
    char url[512];
    const int length = std::snprintf(
        url, sizeof(url),
        "%s/api/v1/ota/check?hardware=%s&version=%s",
        server_url_, hardware_model_, current_version_);
    if (length < 0 || static_cast<size_t>(length) >= sizeof(url)) {
        last_error_ = fota_error_t::invalid_argument;
        state_ = fota_state_t::failed;
        return last_error_;
    }

    fota_http_request_t request = {
        "GET", {0}, {0}, {nullptr, 0U}, config_.http_timeout_ms
    };
    copy_fixed(request.method, sizeof(request.method), "GET");
    copy_fixed(request.url, sizeof(request.url), url);
    copy_fixed(request.authorization, sizeof(request.authorization), authorization_);

    char wire[1024];
    fota_error_t request_result =
        fota_transport_build_request(dependencies_.transport, request,
                                     wire, sizeof(wire));
    if (request_result != fota_error_t::ok) {
        last_error_ = request_result;
        state_ = fota_state_t::failed;
        return last_error_;
    }

    int32_t status = -1;
    fota_error_t open_result = dependencies_.transport.open(
        "GET", url, request.body, config_.http_timeout_ms, status);
    if (open_result != fota_error_t::ok) {
        (void)dependencies_.transport.close();
        last_error_ = open_result;
        state_ = fota_state_t::failed;
        return last_error_;
    }
    if (status == 401 || status == 403) {
        (void)dependencies_.transport.close();
        last_error_ = fota_error_t::unauthorized;
        state_ = fota_state_t::failed;
        return last_error_;
    }
    if (status < 200 || status >= 300) {
        (void)dependencies_.transport.close();
        last_error_ = fota_error_t::transport;
        state_ = fota_state_t::failed;
        return last_error_;
    }
    if (status < 200 || status >= 300) {
        (void)dependencies_.transport.close();
        last_error_ = fota_error_t::transport;
        state_ = fota_state_t::failed;
        return last_error_;
    }

    uint8_t response[2048];
    size_t bytes_read = 0U;
    fota_mutable_span_t response_span = {response, sizeof(response)};
    fota_http_response_t response_info = {
        status, sizeof(response), false, false, false, 0U
    };
    fota_error_t read_result = fota_transport_read_response(
        dependencies_.transport, response_span, response_info, bytes_read);
    (void)dependencies_.transport.close();
    if (read_result != fota_error_t::ok) {
        last_error_ = read_result;
        state_ = fota_state_t::failed;
        return last_error_;
    }
    if (bytes_read >= sizeof(response)) {
        last_error_ = fota_error_t::invalid_argument;
        state_ = fota_state_t::failed;
        return last_error_;
    }
    response[bytes_read] = '\0';

    if (!extract_bool(reinterpret_cast<const char *>(response),
                      "update_available", manifest_.update_available) ||
        !extract_string(reinterpret_cast<const char *>(response),
                        "version", manifest_.version, sizeof(manifest_.version)) ||
        !extract_string(reinterpret_cast<const char *>(response),
                        "hardware_model", manifest_.hardware_model,
                        sizeof(manifest_.hardware_model)) ||
        !extract_string(reinterpret_cast<const char *>(response),
                        "hash", manifest_.sha256_hex,
                        sizeof(manifest_.sha256_hex)) ||
        !extract_string(reinterpret_cast<const char *>(response),
                        "signature", manifest_.signature_base64,
                        sizeof(manifest_.signature_base64)) ||
        !extract_string(reinterpret_cast<const char *>(response),
                        "signature_algorithm",
                        manifest_.signature_algorithm,
                        sizeof(manifest_.signature_algorithm)) ||
        !extract_string(reinterpret_cast<const char *>(response),
                        "public_key_id", manifest_.public_key_id,
                        sizeof(manifest_.public_key_id)) ||
        !extract_string(reinterpret_cast<const char *>(response),
                        "download_url", manifest_.download_url,
                        sizeof(manifest_.download_url)) ||
        !extract_uint32(reinterpret_cast<const char *>(response),
                        "file_size", manifest_.file_size)) {
        last_error_ = fota_error_t::manifest;
        state_ = fota_state_t::failed;
        return last_error_;
    }

    if (!manifest_.update_available) {
        state_ = fota_state_t::completed;
        last_error_ = fota_error_t::no_update;
        return last_error_;
    }
    state_ = fota_state_t::update_available;
    last_error_ = fota_error_t::ok;
    return fota_error_t::ok;
}

fota_error_t FotaClient::open_download() {
    std::memset(&verification_manifest_, 0, sizeof(verification_manifest_));
    copy_fixed(verification_manifest_.version,
               sizeof(verification_manifest_.version),
               manifest_.version);
    copy_fixed(verification_manifest_.sha256_hex,
               sizeof(verification_manifest_.sha256_hex),
               manifest_.sha256_hex);
    copy_fixed(verification_manifest_.signature_base64,
               sizeof(verification_manifest_.signature_base64),
               manifest_.signature_base64);
    copy_fixed(verification_manifest_.signature_algorithm,
               sizeof(verification_manifest_.signature_algorithm),
               manifest_.signature_algorithm);
    copy_fixed(verification_manifest_.public_key_id,
               sizeof(verification_manifest_.public_key_id),
               manifest_.public_key_id);
    verification_manifest_.image_size = manifest_.file_size;

    fota_error_t manifest_result = fota_verify_manifest(
        verification_manifest_, current_version_, config_.max_image_size);
    if (manifest_result != fota_error_t::ok) {
        last_error_ = manifest_result;
        state_ = fota_state_t::failed;
        return last_error_;
    }

    fota_error_t begin_result = fota_update_begin(
        update_session_, dependencies_.updater, dependencies_.storage,
        dependencies_.crypto, manifest_.file_size);
    if (begin_result != fota_error_t::ok) {
        last_error_ = begin_result;
        state_ = fota_state_t::failed;
        return last_error_;
    }

    int32_t status = -1;
    fota_error_t open_result = dependencies_.transport.open(
        "GET", manifest_.download_url, {nullptr, 0U},
        config_.download_timeout_ms, status);
    if (open_result != fota_error_t::ok ||
        (status != 200 && status != 206)) {
        (void)fota_update_abort(update_session_, dependencies_.updater,
                                dependencies_.storage);
        (void)dependencies_.transport.close();
        last_error_ = open_result == fota_error_t::ok
                          ? fota_error_t::transport
                          : open_result;
        state_ = fota_state_t::failed;
        return last_error_;
    }
    state_ = fota_state_t::downloading;
    return fota_error_t::ok;
}

fota_error_t FotaClient::download_chunk() {
    size_t bytes_read = 0U;
    fota_mutable_span_t output = {chunk_, sizeof(chunk_)};
    fota_error_t read_result =
        dependencies_.transport.read(output, bytes_read);
    if (read_result != fota_error_t::ok) {
        if (read_result == fota_error_t::timeout &&
            update_session_.bytes_received < update_session_.image_size) {
            (void)fota_update_abort(update_session_, dependencies_.updater,
                                    dependencies_.storage);
            (void)dependencies_.transport.close();
            last_error_ = fota_error_t::timeout;
            state_ = fota_state_t::failed;
            return last_error_;
        }
    }

    if (bytes_read > 0U) {
        fota_update_progress_t progress = {0U, 0U, 0U};
        fota_error_t write_result = fota_update_write_chunk(
            update_session_, dependencies_.updater, dependencies_.storage,
            dependencies_.crypto, {chunk_, bytes_read}, progress);
        (void)dependencies_.system.feed_watchdog();
        if (write_result != fota_error_t::ok) {
            (void)dependencies_.transport.close();
            last_error_ = write_result;
            state_ = fota_state_t::failed;
            return last_error_;
        }
    }

    if (update_session_.bytes_received >= update_session_.image_size) {
        (void)dependencies_.transport.close();
        state_ = fota_state_t::verifying_firmware;
    }
    return fota_error_t::ok;
}

fota_error_t FotaClient::verify_and_commit() {
    fota_error_t result = fota_update_verify_finalize_activate(
        update_session_, dependencies_.updater, dependencies_.storage,
        dependencies_.crypto, current_version_, verification_manifest_,
        trust_, true);
    if (result != fota_error_t::ok) {
        last_error_ = result;
        state_ = fota_state_t::failed;
        return last_error_;
    }
    state_ = fota_state_t::boot_validation;
    last_error_ = fota_error_t::ok;
    return fota_error_t::ok;
}

fota_error_t FotaClient::confirm_healthy() {
    fota_error_t result =
        fota_update_confirm_healthy(dependencies_.updater);
    if (result != fota_error_t::ok) {
        last_error_ = result;
        state_ = fota_state_t::failed;
        return last_error_;
    }
    state_ = fota_state_t::completed;
    last_error_ = fota_error_t::ok;
    (void)report_progress("completed");
    return fota_error_t::ok;
}

fota_error_t FotaClient::cancel() {
    fota_error_t result = fota_update_abort(
        update_session_, dependencies_.updater, dependencies_.storage);
    (void)dependencies_.transport.close();
    state_ = fota_state_t::cancelled;
    last_error_ = result == fota_error_t::cancelled
                     ? fota_error_t::cancelled
                     : result;
    return last_error_;
}

fota_error_t FotaClient::report_progress(const char *status) {
    char device_id[64];
    fota_error_t device_result =
        dependencies_.device.get_device_id(device_id, sizeof(device_id));
    if (device_result != fota_error_t::ok) return device_result;
    if (device_id[0] == '\0') return fota_error_t::ok;

    char url[512];
    const int url_length = std::snprintf(
        url, sizeof(url), "%s/api/v1/ota/device/progress", server_url_);
    if (url_length < 0 || static_cast<size_t>(url_length) >= sizeof(url)) {
        return fota_error_t::invalid_argument;
    }
    char body[384];
    const int body_length = std::snprintf(
        body, sizeof(body),
        "{\"device_id\":\"%s\",\"target_version\":\"%s\",\"status\":\"%s\"}",
        device_id, manifest_.version, status ? status : "");
    if (body_length < 0 || static_cast<size_t>(body_length) >= sizeof(body)) {
        return fota_error_t::invalid_argument;
    }

    int32_t status_code = -1;
    fota_error_t open_result = dependencies_.transport.open(
        "POST", url,
        {reinterpret_cast<const uint8_t *>(body),
         static_cast<size_t>(body_length)},
        config_.http_timeout_ms, status_code);
    (void)dependencies_.transport.close();
    if (open_result != fota_error_t::ok) return open_result;
    if (status_code == 401 || status_code == 403)
        return fota_error_t::unauthorized;
    if (status_code < 200 || status_code >= 300)
        return fota_error_t::transport;
    return fota_error_t::ok;
}
} // namespace fota
