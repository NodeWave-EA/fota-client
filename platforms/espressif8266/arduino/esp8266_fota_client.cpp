#if defined(ESP8266) && defined(ARDUINO)

#include "esp8266_fota_client.h"

#include <cstring>

namespace fota {
namespace {
fota_pinned_signing_key_t make_trust(const char *key_id,
                                     const char *algorithm,
                                     const char *public_key_pem) {
    fota_pinned_signing_key_t trust = {{0}, {0}, {0}};
    if (key_id) {
        std::strncpy(trust.key_id, key_id, sizeof(trust.key_id) - 1U);
    }
    if (algorithm) {
        std::strncpy(trust.algorithm, algorithm,
                     sizeof(trust.algorithm) - 1U);
    }
    if (public_key_pem) {
        std::strncpy(trust.public_key_pem, public_key_pem,
                     sizeof(trust.public_key_pem) - 1U);
    }
    return trust;
}
} // namespace

Esp8266FotaClient::Esp8266FotaClient(
    const char *server_url,
    const char *hardware_model,
    const char *current_version,
    const char *pinned_key_id,
    const char *pinned_algorithm,
    const char *pinned_public_key_pem,
    const char *ca_pem,
    const char *auth_credential,
    bool uses_api_key,
    bool enable_storage)
    : transport_(),
      updater_(),
      storage_(),
      crypto_(),
      device_(hardware_model, current_version, auth_credential, uses_api_key,
              ca_pem),
      system_(),
      clock_(),
      logger_(),
      config_(fota_config_defaults()),
      trust_(make_trust(pinned_key_id, pinned_algorithm,
                        pinned_public_key_pem)),
      tls_configuration_result_(fota_error_t::not_supported),
      client_(
          fota_dependencies_t{
              transport_,
              updater_,
              enable_storage ? &storage_ : nullptr,
              crypto_,
              device_,
              system_,
              clock_,
              logger_
          },
          config_,
          trust_,
          server_url,
          hardware_model,
          current_version) {
    if (ca_pem && ca_pem[0] != '\0') {
        tls_configuration_result_ = transport_.set_ca_pem(ca_pem);
    }
}

fota_error_t Esp8266FotaClient::begin() {
    if (tls_configuration_result_ != fota_error_t::ok) {
        return tls_configuration_result_;
    }
    return client_.begin();
}

fota_error_t Esp8266FotaClient::tick() {
    return client_.tick();
}

fota_error_t Esp8266FotaClient::cancel() {
    return client_.cancel();
}

fota_error_t Esp8266FotaClient::confirm_healthy() {
    return client_.confirm_healthy();
}
} // namespace fota

#endif
