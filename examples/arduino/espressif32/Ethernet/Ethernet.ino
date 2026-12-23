// Select an ESP32 board with an OTA-capable partition scheme matching the firmware size.
#include <fota-client.h>
#include "esp32_fota_client.h"

#include <Arduino.h>
#include <ETH.h>
#include <SPI.h>
#include <time.h>

#define W5500_PHY_ADDR 1
#define W5500_PIN_CS 15
#define W5500_PIN_INT 4
#define W5500_PIN_RST 5
#define W5500_SPI_HOST SPI2_HOST
#define W5500_PIN_SCLK 14
#define W5500_PIN_MISO 12
#define W5500_PIN_MOSI 13
#define W5500_SPI_CLOCK_MHZ 20

namespace {
constexpr char kServerUrl[] = "https://example.invalid";
constexpr char kHardwareModel[] = "esp32-w5500";
constexpr char kCurrentVersion[] = "1.0.0";
constexpr char kSigningKeyId[] = "replace-with-key-id";
constexpr char kSigningAlgorithm[] = "ECDSA_P256";
constexpr char kSigningPublicKeyPem[] = "-----BEGIN PUBLIC KEY-----\n"
                                        "REPLACE_WITH_BASE64_DER_PUBLIC_KEY\n"
                                        "-----END PUBLIC KEY-----\n";
constexpr time_t kMinimumSynchronizedTime = 1700000000;

volatile bool s_ethernet_has_ip = false;
bool s_fota_started = false;

fota::Esp32FotaClient s_fota_client(kServerUrl, kHardwareModel, kCurrentVersion, kSigningKeyId,
                                    kSigningAlgorithm, kSigningPublicKeyPem, nullptr, true, false);

void on_network_event(arduino_event_id_t event, arduino_event_info_t) {
    if (event == ARDUINO_EVENT_ETH_GOT_IP) {
        s_ethernet_has_ip = true;
    } else if (event == ARDUINO_EVENT_ETH_LOST_IP || event == ARDUINO_EVENT_ETH_DISCONNECTED ||
               event == ARDUINO_EVENT_ETH_STOP) {
        s_ethernet_has_ip = false;
    }
}

bool wall_clock_is_synchronized() {
    return time(nullptr) >= kMinimumSynchronizedTime;
}
} // namespace

void setup() {
    Serial.begin(115200);
    Network.onEvent(on_network_event);

    if (!ETH.begin(ETH_PHY_W5500, W5500_PHY_ADDR, W5500_PIN_CS, W5500_PIN_INT, W5500_PIN_RST,
                   W5500_SPI_HOST, W5500_PIN_SCLK, W5500_PIN_MISO, W5500_PIN_MOSI,
                   W5500_SPI_CLOCK_MHZ)) {
        Serial.println("W5500 initialization failed; FOTA remains stopped.");
        return;
    }

    const uint32_t ip_wait_started = millis();
    while (!s_ethernet_has_ip && millis() - ip_wait_started < 120000U) {
        delay(100);
    }
    if (!s_ethernet_has_ip) {
        Serial.println("Timed out waiting for Ethernet IP; FOTA remains stopped.");
        return;
    }

    configTime(0, 0, "pool.ntp.org");
    const uint32_t time_wait_started = millis();
    while (!wall_clock_is_synchronized() && millis() - time_wait_started < 60000U) {
        delay(100);
    }
    if (!wall_clock_is_synchronized()) {
        Serial.println("SNTP synchronization failed; FOTA remains stopped.");
        return;
    }

    if (s_fota_client.begin() != fota::fota_error_t::ok) {
        Serial.println("FOTA initialization failed; refusing update checks.");
        return;
    }
    s_fota_started = true;
    Serial.println("W5500 Ethernet and SNTP ready; ECDSA_P256 verification is enabled.");
}

void loop() {
    if (s_fota_started && s_ethernet_has_ip && wall_clock_is_synchronized()) {
        (void)s_fota_client.tick();
    }
    delay(20);
}
