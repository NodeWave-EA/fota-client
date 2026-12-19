#pragma once

#include <stdint.h>

namespace fota {
/** @brief Explicit portable FOTA lifecycle state. */
enum class fota_state_t : uint8_t {
    idle,
    initializing,
    connecting,
    authenticating,
    checking_update,
    processing_manifest,
    verifying_manifest,
    update_available,
    downloading,
    verifying_firmware,
    preparing_update,
    finalizing_update,
    activating_update,
    reboot_pending,
    boot_validation,
    reporting_status,
    completed,
    failed,
    cancelled
};

/**
 * @brief Reports whether a direct state transition is allowed.
 *
 * This is a conservative foundation guard; the full state-machine implementation
 * will use the table from core policy.
 */
bool fota_state_can_transition(fota_state_t from, fota_state_t to);
} // namespace fota
