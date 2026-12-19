#include "fota/fota_config.h"
#include "fota/fota_error.h"
#include "fota/fota_state.h"
#include "fota/fota_version.h"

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

void test_strict_semver() {
    fota::fota_semver_t parsed = {0U, 0U, 0U};
    expect(fota::fota_version_parse("1.2.3", 5U, parsed) == fota::fota_error_t::ok,
           "valid 1.2.3 must parse");
    expect(parsed.major == 1U && parsed.minor == 2U && parsed.patch == 3U,
           "1.2.3 components must be parsed");

    fota::fota_semver_t other = {0U, 0U, 0U};
    expect(fota::fota_version_parse("2.0.0", 5U, other) == fota::fota_error_t::ok,
           "valid 2.0.0 must parse");
    expect(fota::fota_version_compare(parsed, other) < 0,
           "1.2.3 must compare older than 2.0.0");
    expect(fota::fota_version_compare(other, parsed) > 0,
           "2.0.0 must compare newer than 1.2.3");
    expect(fota::fota_version_compare(parsed, parsed) == 0,
           "equal versions must compare equal");
}

void test_malformed_versions() {
    const char *invalid[] = {
        "", "v1.2.3", "1.2", "1.2.3.4", "01.2.3", "1.02.3",
        "1.2.03", "1..3", "1.2.", "a.2.3", "1.2.x", "1.2.3-beta",
        "4294967296.0.0"
    };
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i) {
        fota::fota_semver_t parsed = {99U, 99U, 99U};
        const char *text = invalid[i];
        const fota::fota_error_t result =
            fota::fota_version_parse(text, std::strlen(text), parsed);
        expect(result == fota::fota_error_t::invalid_version,
               "malformed version must be rejected");
        expect(parsed.major == 99U && parsed.minor == 99U && parsed.patch == 99U,
               "failed parse must not modify output");
    }

    fota::fota_semver_t parsed = {0U, 0U, 0U};
    expect(fota::fota_version_parse(nullptr, 0U, parsed) ==
               fota::fota_error_t::invalid_version,
           "null version must be rejected");
}

void test_config_validation() {
    fota::fota_config_t config = fota::fota_config_defaults();
    expect(fota::fota_config_validate(config) == fota::fota_error_t::ok,
           "default configuration must validate");

    fota::fota_config_t insecure = config;
    insecure.require_signature = false;
    expect(fota::fota_config_validate(insecure) ==
               fota::fota_error_t::invalid_config,
           "signature-disabled configuration must be rejected");

    fota::fota_config_t bad_chunk = config;
    bad_chunk.chunk_size = 3000U;
    expect(fota::fota_config_validate(bad_chunk) ==
               fota::fota_error_t::invalid_config,
           "non-power-of-two chunk size must be rejected");

    fota::fota_config_t zero_timeout = config;
    zero_timeout.http_timeout_ms = 0U;
    expect(fota::fota_config_validate(zero_timeout) ==
               fota::fota_error_t::invalid_config,
           "zero HTTP timeout must be rejected");
}

void test_enums_and_states() {
    expect(fota::fota_error_is_failure(fota::fota_error_t::invalid_version),
           "negative error values must be failures");
    expect(!fota::fota_error_is_failure(fota::fota_error_t::ok),
           "ok must not be a failure");
    expect(fota::fota_state_can_transition(fota::fota_state_t::idle,
                                           fota::fota_state_t::initializing),
           "idle must transition only to initializing");
    expect(!fota::fota_state_can_transition(fota::fota_state_t::idle,
                                            fota::fota_state_t::downloading),
           "idle must not transition directly to downloading");
    expect(fota::fota_state_can_transition(fota::fota_state_t::downloading,
                                           fota::fota_state_t::failed),
           "terminal failure must be reachable");
}
} // namespace

int main() {
    test_strict_semver();
    test_malformed_versions();
    test_config_validation();
    test_enums_and_states();
    if (failures != 0) {
        return 1;
    }
    std::printf("PASS: fota foundation tests\n");
    return 0;
}
