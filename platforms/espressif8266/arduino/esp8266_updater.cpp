#if defined(ESP8266) && defined(ARDUINO)

#include "esp8266_updater.h"

#include <Arduino.h>
#include <Updater.h>

namespace fota {
Esp8266Updater::Esp8266Updater()
    : expected_size_(0U), written_size_(0U), begun_(false), finalized_(false) {}

fota_error_t Esp8266Updater::check_capacity(size_t image_size) {
    if (image_size == 0U)
        return fota_error_t::invalid_argument;
    return image_size <= ESP.getFreeSketchSpace() ? fota_error_t::ok
                                                  : fota_error_t::insufficient_capacity;
}

fota_error_t Esp8266Updater::begin(size_t image_size) {
    if (begun_)
        return fota_error_t::busy;
    const fota_error_t capacity_result = check_capacity(image_size);
    if (capacity_result != fota_error_t::ok)
        return capacity_result;
    if (!Update.begin(image_size, U_FLASH))
        return fota_error_t::flash;

    expected_size_ = image_size;
    written_size_ = 0U;
    begun_ = true;
    finalized_ = false;
    return fota_error_t::ok;
}

fota_error_t Esp8266Updater::write(fota_byte_span_t data, size_t& written) {
    written = 0U;
    if (!begun_ || !data.data || data.length == 0U) {
        return fota_error_t::invalid_argument;
    }
    if (written_size_ > expected_size_ || data.length > expected_size_ - written_size_) {
        return fota_error_t::invalid_argument;
    }

    written = Update.write(const_cast<uint8_t*>(data.data), data.length);
    if (written != data.length) {
        if (abort_native()) {
            begun_ = false;
            expected_size_ = 0U;
            written_size_ = 0U;
        }
        return fota_error_t::flash;
    }
    written_size_ += written;
    return fota_error_t::ok;
}

fota_error_t Esp8266Updater::finalize() {
    if (!begun_ || written_size_ != expected_size_) {
        return fota_error_t::invalid_state;
    }
    if (!Update.end()) {
        (void)abort_native();
        begun_ = false;
        expected_size_ = 0U;
        written_size_ = 0U;
        return fota_error_t::flash;
    }

    begun_ = false;
    finalized_ = true;
    return fota_error_t::ok;
}

fota_error_t Esp8266Updater::activate() {
    if (!finalized_)
        return fota_error_t::invalid_state;
    finalized_ = false;
    return fota_error_t::ok;
}

fota_error_t Esp8266Updater::abort() {
    if (begun_ && !abort_native())
        return fota_error_t::flash;
    begun_ = false;
    finalized_ = false;
    expected_size_ = 0U;
    written_size_ = 0U;
    return fota_error_t::ok;
}

bool Esp8266Updater::abort_native() {
    if (!Update.isRunning())
        return true;

    const size_t remaining = Update.remaining();
    if (remaining == static_cast<size_t>(-1))
        return false;

    // Update has no abort API; its bounds guard lets end() reset without eboot.
    uint8_t sentinel = 0U;
    (void)Update.write(&sentinel, remaining + 1U);
    if (!Update.hasError())
        return false;

    (void)Update.end();
    return !Update.isRunning();
}

fota_error_t Esp8266Updater::confirm_healthy() {
    return fota_error_t::not_supported;
}

fota_error_t Esp8266Updater::reject_and_rollback() {
    return fota_error_t::not_supported;
}
} // namespace fota

#endif
