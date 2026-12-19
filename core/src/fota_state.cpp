#include "fota/fota_state.h"

namespace fota {
bool fota_state_can_transition(fota_state_t from, fota_state_t to) {
    if (to == fota_state_t::failed || to == fota_state_t::cancelled) return true;
    if (to == fota_state_t::idle) return from == fota_state_t::completed ||
                                           from == fota_state_t::failed ||
                                           from == fota_state_t::cancelled;

    switch (from) {
        case fota_state_t::idle:
            return to == fota_state_t::initializing;
        case fota_state_t::initializing:
            return to == fota_state_t::connecting;
        case fota_state_t::connecting:
            return to == fota_state_t::authenticating;
        case fota_state_t::authenticating:
            return to == fota_state_t::checking_update;
        case fota_state_t::checking_update:
            return to == fota_state_t::processing_manifest || to == fota_state_t::completed;
        case fota_state_t::processing_manifest:
            return to == fota_state_t::verifying_manifest;
        case fota_state_t::verifying_manifest:
            return to == fota_state_t::update_available || to == fota_state_t::completed;
        case fota_state_t::update_available:
            return to == fota_state_t::downloading;
        case fota_state_t::downloading:
            return to == fota_state_t::verifying_firmware;
        case fota_state_t::verifying_firmware:
            return to == fota_state_t::preparing_update;
        case fota_state_t::preparing_update:
            return to == fota_state_t::finalizing_update;
        case fota_state_t::finalizing_update:
            return to == fota_state_t::activating_update;
        case fota_state_t::activating_update:
            return to == fota_state_t::reboot_pending;
        case fota_state_t::reboot_pending:
            return to == fota_state_t::boot_validation;
        case fota_state_t::boot_validation:
            return to == fota_state_t::reporting_status;
        case fota_state_t::reporting_status:
            return to == fota_state_t::completed;
        case fota_state_t::completed:
        case fota_state_t::failed:
        case fota_state_t::cancelled:
            return false;
    }
    return false;
}
} // namespace fota
