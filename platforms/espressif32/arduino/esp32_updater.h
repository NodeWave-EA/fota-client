#pragma once

#include "fota/i_updater.h"

#if defined(ESP32) && defined(ARDUINO)
#include <esp_ota_ops.h>
namespace fota {
/**
 * @brief Native ESP32 OTA partition adapter.
 *
 * finalize() completes esp_ota_end() but does not choose the boot partition.
 * activate() selects the boot partition; confirm/reject control rollback state.
 */
class Esp32Updater : public IUpdater {
  public:
    Esp32Updater();
    ~Esp32Updater() override;

    fota_error_t check_capacity(size_t image_size) override;
    fota_error_t begin(size_t image_size) override;
    fota_error_t write(fota_byte_span_t data, size_t& written) override;
    fota_error_t finalize() override;
    fota_error_t activate() override;
    fota_error_t abort() override;
    fota_error_t confirm_healthy() override;
    fota_error_t reject_and_rollback() override;

  private:
    esp_ota_handle_t handle_;
    const esp_partition_t* target_;
    size_t written_;
    size_t total_;
    bool writing_;
};
} // namespace fota
#endif
