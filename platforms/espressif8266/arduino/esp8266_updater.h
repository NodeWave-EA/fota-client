#pragma once

#include "fota/i_updater.h"

#if defined(ESP8266) && defined(ARDUINO)
namespace fota {
/**
 * @brief ESP8266 Update adapter using eboot's flash-swap OTA mechanism.
 *
 * Update.end() arms the eboot swap; ESP8266 has no dual OTA partitions or
 * native post-boot health confirmation.
 */
class Esp8266Updater : public IUpdater {
  public:
    /** @brief Starts idle with no update target prepared. */
    Esp8266Updater();

    /** @brief Checks image size against currently available sketch space. */
    fota_error_t check_capacity(size_t image_size) override;
    /** @brief Prepares the ESP8266 Update target. */
    fota_error_t begin(size_t image_size) override;
    /** @brief Writes bytes and rejects partial native writes. */
    fota_error_t write(fota_byte_span_t data, size_t& written) override;
    /** @brief Validates and commits through Update.end(), arming eboot swap. */
    fota_error_t finalize() override;
    /** @brief Confirms the eboot swap is armed after successful finalization. */
    fota_error_t activate() override;
    /** @brief Aborts an in-progress Update operation. */
    fota_error_t abort() override;
    /** @brief Reports not_supported; ESP8266 eboot has no confirm API. */
    fota_error_t confirm_healthy() override;
    /** @brief Reports not_supported; ESP8266 eboot has no rollback API. */
    fota_error_t reject_and_rollback() override;

  private:
    /** @brief Discards Update state without writing an eboot activation command. */
    bool abort_native();

    size_t expected_size_;
    size_t written_size_;
    bool begun_;
    bool finalized_;
};
} // namespace fota
#endif
