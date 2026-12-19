#pragma once

#include "fota/i_updater.h"

#if defined(ESP_PLATFORM) && !defined(ARDUINO)
#include <esp_ota_ops.h>
namespace fota {
/**
 * @brief ESP-IDF dual-partition OTA writer with explicit activation state.
 *
 * Exact image size and native OTA validation are required before activation.
 * The portable core must complete downgrade, hash, and signature checks before
 * calling finalize()/activate(). Flash operations are synchronous and this
 * instance is not thread-safe.
 */
class EspIdfUpdater : public IUpdater {
  public:
    /** @brief Creates an idle updater with no selected target partition. */
    EspIdfUpdater();
    /** @brief Aborts an unfinished OTA write. */
    ~EspIdfUpdater() override;

    /** @brief Checks the next OTA partition capacity for a nonzero image size. */
    fota_error_t check_capacity(size_t image_size) override;
    /** @brief Begins writing an image that fits the next OTA partition. */
    fota_error_t begin(size_t image_size) override;
    /** @brief Writes bytes and reports the exact successful count. */
    fota_error_t write(fota_byte_span_t data, size_t& written) override;
    /** @brief Finalizes only after exactly the declared number of bytes arrived. */
    fota_error_t finalize() override;
    /** @brief Selects the finalized target for boot; does not reboot. */
    fota_error_t activate() override;
    /** @brief Aborts an unactivated write and clears adapter state. */
    fota_error_t abort() override;
    /** @brief Marks the running image valid and cancels bootloader rollback. */
    fota_error_t confirm_healthy() override;
    /** @brief Marks the running image invalid and requests rollback/reboot. */
    fota_error_t reject_and_rollback() override;

  private:
    esp_ota_handle_t handle_;
    const esp_partition_t* target_;
    size_t written_;
    size_t total_;
    bool writing_;
    bool finalized_;
    bool activated_;
};
} // namespace fota
#endif
