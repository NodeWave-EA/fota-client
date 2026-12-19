#include "fota/fota_diagnostics.h"

#include "fota/i_system.h"

namespace fota {
fota_error_t fota_collect_diagnostics(ISystem &system,
                                      fota_diagnostics_t &out) {
    out.free_heap = 0U;
    out.monotonic_ms = 0U;
    out.wall_time_seconds = 0U;

    fota_error_t heap_result = system.get_free_memory(out.free_heap);
    if (heap_result != fota_error_t::ok) return heap_result;

    return fota_error_t::ok;
}

fota_watchdog_t::fota_watchdog_t()
    : pending_(false), deadline_ms_(0U) {}

fota_error_t fota_watchdog_t::arm(ISystem &, uint64_t now_ms,
                                  uint32_t timeout_ms) {
    if (timeout_ms == 0U) return fota_error_t::invalid_argument;
    if (timeout_ms > UINT64_MAX - now_ms) return fota_error_t::invalid_argument;
    deadline_ms_ = now_ms + timeout_ms;
    pending_ = true;
    return fota_error_t::ok;
}

fota_error_t fota_watchdog_t::feed(ISystem &system, uint64_t) {
    if (!pending_) return fota_error_t::invalid_state;
    return system.feed_watchdog();
}

fota_error_t fota_watchdog_t::tick(ISystem &system, uint64_t now_ms,
                                   bool &expired) {
    expired = false;
    if (!pending_) return fota_error_t::ok;
    if (now_ms < deadline_ms_) return fota_error_t::ok;
    expired = true;
    pending_ = false;
    deadline_ms_ = 0U;
    fota_error_t result = system.mark_running_image_invalid();
    if (result != fota_error_t::ok) return result;
    return fota_error_t::rollback;
}

fota_error_t fota_watchdog_t::confirm(ISystem &system) {
    if (!pending_) return fota_error_t::invalid_state;
    fota_error_t result = system.mark_running_image_valid();
    if (result != fota_error_t::ok) return result;
    pending_ = false;
    deadline_ms_ = 0U;
    return fota_error_t::ok;
}

fota_error_t fota_watchdog_t::reject(ISystem &system) {
    pending_ = false;
    deadline_ms_ = 0U;
    return system.mark_running_image_invalid();
}

bool fota_watchdog_t::is_pending() const {
    return pending_;
}

fota_error_t fota_monotonic_elapsed(uint64_t start_ms,
                                    uint64_t now_ms,
                                    uint64_t interval_ms,
                                    bool &elapsed) {
    elapsed = false;
    if (interval_ms == 0U) return fota_error_t::invalid_argument;
    if (now_ms < start_ms) {
        return fota_error_t::invalid_argument;
    }
    elapsed = now_ms - start_ms >= interval_ms;
    return fota_error_t::ok;
}
} // namespace fota
