// Select an ESP32 board with an OTA-capable partition scheme sized for your firmware.
#include <fota-client.h>

#include <Arduino.h>

void setup() {
    Serial.begin(115200);
    Serial.println("Configure TLS trust and the pinned signing key before starting FOTA.");
}

void loop() {
    delay(1000);
}
