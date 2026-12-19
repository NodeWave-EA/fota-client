#pragma once

#include "fota/fota_client.h"

#if defined(ESP32) && defined(ARDUINO)
#include "esp32_clock.h"
#include "esp32_crypto.h"
#include "esp32_device.h"
#include "esp32_logger.h"
#include "esp32_storage.h"
#include "esp32_system.h"
#include "esp32_transport.h"
#include "esp32_updater.h"

namespace fota {
/**
 * @brief Minimal ESP32 Arduino façade that wires native adapters.
 *
 * Provide an explicit CA PEM or enable the public CA bundle before begin().
 * IStorage is optional; pass enable_storage false for streaming-only devices.
 */
class Esp32FotaClient {
public:
    Esp32FotaClient(const char *server_url,
                    const char *hardware_model,
                    const char *current_version,
                    const char *pinned_key_id,
                    const char *pinned_algorithm,
                    const char *pinned_public_key_pem,
                    const char *ca_pem,
                    bool use_public_ca_bundle,
                    bool enable_storage);

    fota_error_t begin();
    fota_error_t tick();
    fota_error_t cancel();
    fota_error_t confirm_healthy();
    fota_state_t state() const { return client_.state(); }
    fota_error_t last_error() const { return client_.last_error(); }

private:
    Esp32Transport transport_;
    Esp32Updater updater_;
    Esp32Storage storage_;
    Esp32Crypto crypto_;
    Esp32Device device_;
    Esp32System system_;
    Esp32Clock clock_;
    Esp32Logger logger_;
    fota_config_t config_;
    fota_pinned_signing_key_t trust_;
    FotaClient client_;
};
#endif
} // namespace fota
