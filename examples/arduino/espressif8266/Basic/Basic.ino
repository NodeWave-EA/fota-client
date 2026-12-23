// Select NodeMCU 1.0 and a 4 MB flash layout that provides OTA space.
#include <fota-client.h>

#if defined(ESP8266) && defined(ARDUINO)

#include "esp8266_fota_client.h"

#include <Arduino.h>
#include <ESP8266WiFi.h>

static const char k_server_url[] = "https://fota.example.invalid";
static const char k_hardware_model[] = "esp8266";
static const char k_current_version[] = "1.0.0";
static const char k_pinned_key_id[] = "";
static const char k_pinned_algorithm[] = "ECDSA_P256";
static const char k_public_key_pem[] = "";
static const char k_ca_pem[] = "";
static const char k_auth_credential[] = "";

static fota::Esp8266FotaClient fota_client(k_server_url, k_hardware_model, k_current_version,
                                           k_pinned_key_id, k_pinned_algorithm, k_public_key_pem,
                                           k_ca_pem, k_auth_credential, true, false);

void setup() {
    Serial.begin(115200);
    WiFi.mode(WIFI_STA);
    WiFi.begin();
    configTime(0, 0, "pool.ntp.org", "time.nist.gov");
    (void)fota_client.begin();
}

void loop() {
    if (WiFi.status() == WL_CONNECTED) {
        (void)fota_client.tick();
    }
    delay(10);
}

#endif
