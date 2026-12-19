#include <FOTA_Client_ESP32.h>

#include <Arduino.h>

void setup() {
    Serial.begin(115200);
    Serial.println("Configure TLS trust and the pinned signing key before starting FOTA.");
}

void loop() {
    delay(1000);
}
