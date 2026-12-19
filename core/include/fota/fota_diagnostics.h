#pragma once

#include <stddef.h>
#include <stdint.h>

#include "fota/fota_error.h"

namespace fota {
class ISystem;

/** @brief Fixed-size snapshot of system health. */
struct fota_diagnostics_t {
    size_t free_heap;
    uint64_t monotonic_ms;
    uint64_t wall_time_seconds;
};

/**
 * @brief Collects bounded system diagnostics.
 *
 * Wall-clock time is optional; failure to synchronize leaves it at zero.
 * No device secrets or network credentials are included.
 */
fota_error_t fota_collect_diagnostics(ISystem &system,
                                       fota_diagnostics_t &out);

/** @brief Platform-independent watchdog coordinator. */
class fota_watchdog_t {
public:
    fota_watchdog_t();

    fota_error_t arm(ISystem &system, uint64_t now_ms,
                     uint32_t timeout_ms);
    fota_error_t feed(ISystem &system, uint64_t now_ms);
    fota_error_t tick(ISystem &system, uint64_t now_ms,
                      bool &expired);
    fota_error_t confirm(ISystem &system);
    fota_error_t reject(ISystem &system);
    bool is_pending() const;

private:
    bool pending_;
    uint64_t deadline_ms_;
};

/**
 * @brief Monotonic timeout/interval helper.
 * @pre now_ms is monotonic and wraps according to 64-bit platform rules.
 */
fota_error_t fota_monotonic_elapsed(uint64_t start_ms,
                                    uint64_t now_ms,
                                    uint64_t interval_ms,
                                    bool &elapsed);
} // namespace fota
