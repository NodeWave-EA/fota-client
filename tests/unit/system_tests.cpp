#include "fota/fota_diagnostics.h"
#include "fota/fota_logging.h"
#include "fota/i_clock.h"
#include "fota/i_logger.h"
#include "fota/i_system.h"

#include <cstdio>
#include <cstring>

namespace {
int failures = 0;

void expect(bool condition, const char *message) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        ++failures;
    }
}

class MockSystem : public fota::ISystem {
public:
    size_t free_memory;
    uint32_t reset_reason;
    bool fed;
    bool rebooted;
    bool marked_valid;
    bool marked_invalid;
    fota::fota_error_t feed_result;
    fota::fota_error_t memory_result;
    fota::fota_error_t valid_result;

    MockSystem()
        : free_memory(192U * 1024U),
          reset_reason(3U),
          fed(false),
          rebooted(false),
          marked_valid(false),
          marked_invalid(false),
          feed_result(fota::fota_error_t::ok),
          memory_result(fota::fota_error_t::ok),
          valid_result(fota::fota_error_t::ok) {}

    fota::fota_error_t get_free_memory(size_t &out) const override {
        if (memory_result != fota::fota_error_t::ok) return memory_result;
        out = free_memory;
        return fota::fota_error_t::ok;
    }
    fota::fota_error_t feed_watchdog() override {
        fed = true;
        return feed_result;
    }
    fota::fota_error_t reboot() override {
        rebooted = true;
        return fota::fota_error_t::ok;
    }
    fota::fota_error_t mark_running_image_valid() override {
        marked_valid = true;
        return valid_result;
    }
    fota::fota_error_t mark_running_image_invalid() override {
        marked_invalid = true;
        return fota::fota_error_t::rollback;
    }
    uint32_t get_reset_reason() const override {
        return reset_reason;
    }
};

class MockClock : public fota::IClock {
public:
    uint64_t now;
    fota::fota_error_t wall_result;
    uint64_t wall;

    MockClock()
        : now(1000U),
          wall_result(fota::fota_error_t::ok),
          wall(1700000000U) {}

    uint64_t now_ms() const override { return now; }
    fota::fota_error_t wall_time_seconds(uint64_t &out) const override {
        if (wall_result != fota::fota_error_t::ok) return wall_result;
        out = wall;
        return fota::fota_error_t::ok;
    }
};

class MockLogger : public fota::ILogger {
public:
    fota::fota_log_level_t last_level;
    char last_tag[64];
    char last_message[256];
    size_t count;
    fota::fota_error_t result;

    MockLogger()
        : last_level(fota::fota_log_level_t::disabled),
          count(0U),
          result(fota::fota_error_t::ok) {
        last_tag[0] = '\0';
        last_message[0] = '\0';
    }

    fota::fota_error_t log(fota::fota_log_level_t level,
                           const char *tag,
                           const char *message) override {
        if (result != fota::fota_error_t::ok) return result;
        ++count;
        last_level = level;
        std::strncpy(last_tag, tag ? tag : "", sizeof(last_tag) - 1U);
        last_tag[sizeof(last_tag) - 1U] = '\0';
        std::strncpy(last_message, message ? message : "", sizeof(last_message) - 1U);
        last_message[sizeof(last_message) - 1U] = '\0';
        return fota::fota_error_t::ok;
    }
};

void test_logging_filter_redaction() {
    MockLogger logger;

    expect(fota::fota_log_emit(
               logger,
               fota::fota_log_level_t::warn,
               fota::fota_log_level_t::info,
               "transport",
               "network idle") == fota::fota_error_t::ok &&
               logger.count == 0U,
           "info log must be filtered by warn threshold");

    expect(fota::fota_log_emit(
               logger,
               fota::fota_log_level_t::verbose,
               fota::fota_log_level_t::info,
               "transport",
               "Authorization: Bearer abc123") ==
               fota::fota_error_t::ok &&
               logger.count == 1U &&
               std::strstr(logger.last_message, "[REDACTED]") != nullptr,
           "Authorization header must be fully redacted");

    expect(fota::fota_log_emit(
               logger,
               fota::fota_log_level_t::verbose,
               fota::fota_log_level_t::debug,
               "auth",
               "device_secret=0123456789abcdef") ==
               fota::fota_error_t::ok &&
               std::strstr(logger.last_message, "0123456789abcdef") == nullptr,
           "raw device secret must be redacted");

    expect(fota::fota_log_emit(
               logger,
               fota::fota_log_level_t::verbose,
               fota::fota_log_level_t::verbose,
               "fota",
               "chunk 512/4096 written") ==
               fota::fota_error_t::ok &&
               std::strstr(logger.last_message, "chunk 512/4096") != nullptr,
           "non-secret verbose log must remain visible");
}

void test_monotonic_and_diagnostics() {
    MockSystem system;
    fota::fota_diagnostics_t diagnostics = {0U, 0U, 0U};
    expect(fota::fota_collect_diagnostics(system, diagnostics) ==
               fota::fota_error_t::ok &&
               diagnostics.free_heap == 192U * 1024U,
           "system diagnostics must report free heap");

    system.memory_result = fota::fota_error_t::timeout;
    expect(fota::fota_collect_diagnostics(system, diagnostics) ==
               fota::fota_error_t::timeout,
           "diagnostic memory errors must propagate");

    bool elapsed = false;
    expect(fota::fota_monotonic_elapsed(1000U, 2500U, 1500U, elapsed) ==
               fota::fota_error_t::ok &&
               elapsed,
           "exact monotonic interval must elapse");
    expect(fota::fota_monotonic_elapsed(2500U, 1000U, 1500U, elapsed) ==
               fota::fota_error_t::invalid_argument,
           "backwards monotonic time must be rejected");
    expect(fota::fota_monotonic_elapsed(1000U, 2000U, 0U, elapsed) ==
               fota::fota_error_t::invalid_argument,
           "zero interval must be rejected");
}

void test_watchdog() {
    MockSystem system;
    fota::fota_watchdog_t watchdog;

    expect(watchdog.arm(system, 1000U, 500U) == fota::fota_error_t::ok &&
               watchdog.is_pending(),
           "watchdog must arm");
    expect(watchdog.feed(system, 1200U) == fota::fota_error_t::ok &&
               system.fed,
           "watchdog feed must call system adapter");

    system.feed_result = fota::fota_error_t::timeout;
    expect(watchdog.feed(system, 1300U) == fota::fota_error_t::timeout,
           "watchdog feed errors must propagate");
    system.feed_result = fota::fota_error_t::ok;

    bool expired = false;
    expect(watchdog.tick(system, 1499U, expired) ==
               fota::fota_error_t::ok &&
               !expired,
           "watchdog must not expire before deadline");
    expect(watchdog.tick(system, 1500U, expired) ==
               fota::fota_error_t::rollback &&
               expired &&
               system.marked_invalid &&
               !watchdog.is_pending(),
           "watchdog expiry must mark image invalid");

    fota::fota_watchdog_t confirmed;
    expect(confirmed.arm(system, 2000U, 1000U) == fota::fota_error_t::ok,
           "second watchdog must arm");
    expect(confirmed.confirm(system) == fota::fota_error_t::ok &&
               system.marked_valid &&
               !confirmed.is_pending(),
           "healthy confirmation must disarm watchdog");

    fota::fota_watchdog_t rejected;
    expect(rejected.arm(system, 3000U, 1000U) == fota::fota_error_t::ok,
           "rollback watchdog must arm");
    expect(rejected.reject(system) == fota::fota_error_t::rollback &&
               system.marked_invalid,
           "explicit rejection must propagate rollback");
}
} // namespace

int main() {
    test_logging_filter_redaction();
    test_monotonic_and_diagnostics();
    test_watchdog();
    if (failures != 0) return 1;
    std::printf("PASS: fota system tests\n");
    return 0;
}
