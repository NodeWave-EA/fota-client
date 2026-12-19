#pragma once

#include "fota/fota_client.h"

#if defined(ESP8266) && defined(ARDUINO)
#include "esp8266_clock.h"
#include "esp8266_crypto.h"
#include "esp8266_device.h"
#include "esp8266_logger.h"
#include "esp8266_storage.h"
#include "esp8266_system.h"
#include "esp8266_transport.h"
#include "esp8266_updater.h"

namespace fota {
/**
 * @brief Minimal ESP8266 Arduino facade wiring native FOTA adapters.
 *
 * A valid CA PEM, ECDSA_P256 trust key, and auth credential must be provisioned
 * before use. Storage and image rollback confirmation are unsupported.
 */
class Esp8266FotaClient {
public:
    /** @brief Configures the client with borrowed strings copied where required. */
    Esp8266FotaClient(const char *server_url,
                      const char *hardware_model,
                      const char *current_version,
                      const char *pinned_key_id,
                      const char *pinned_algorithm,
                      const char *pinned_public_key_pem,
                      const char *ca_pem,
                      const char *auth_credential,
                      bool uses_api_key,
                      bool enable_storage);

    /** @brief Starts the client only when TLS verification is configured. */
    fota_error_t begin();
    /** @brief Advances the non-blocking FOTA state machine. */
    fota_error_t tick();
    /** @brief Cancels the active update. */
    fota_error_t cancel();
    /** @brief Confirms the running image where the platform supports it. */
    fota_error_t confirm_healthy();
    /** @brief Returns the current client state. */
    fota_state_t state() const { return client_.state(); }
    /** @brief Returns the last client error. */
    fota_error_t last_error() const { return client_.last_error(); }

private:
    Esp8266Transport transport_;
    Esp8266Updater updater_;
    Esp8266Storage storage_;
    Esp8266Crypto crypto_;
    Esp8266Device device_;
    Esp8266System system_;
    Esp8266Clock clock_;
    Esp8266Logger logger_;
    fota_config_t config_;
    fota_pinned_signing_key_t trust_;
    fota_error_t tls_configuration_result_;
    FotaClient client_;
};
} // namespace fota
#endif
