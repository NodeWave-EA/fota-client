// Select an ESP32 board with an OTA-capable partition scheme (for example, Minimal SPIFFS).
#include <fota-client.h>

#if defined(ESP32) && defined(ARDUINO)

#include "esp32_fota_client.h"

#include <Arduino.h>
#include <WiFi.h>

static const char k_server_url[] = "https://secure-iot-fota-platform.onrender.com";
static const char k_hardware_model[] = "esp32dev";
static const char k_current_version[] = "1.0.0";
static const char k_pinned_key_id[] = "";
static const char k_pinned_algorithm[] = "ECDSA_P256";
static const char k_public_key_pem[] = "";

static fota::Esp32FotaClient fota_client(k_server_url, k_hardware_model, k_current_version,
                                         k_pinned_key_id, k_pinned_algorithm, k_public_key_pem,
                                         nullptr, true, false);

void setup() {
    Serial.begin(115200);
    WiFi.mode(WIFI_STA);
    WiFi.begin();
    fota_client.begin();
}

void loop() {
    if (WiFi.status() == WL_CONNECTED) {
        (void)fota_client.tick();
    }
    delay(10);
}

#endif
