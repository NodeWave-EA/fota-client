// Select an ESP32 board with an OTA-capable partition scheme sized for your firmware.
#include <Arduino.h>
#include <fota-client.h>

void setup() {
    Serial.begin(115200);
    Serial.println("Configure TLS trust and the pinned signing key before starting FOTA.");
}

void loop() {
    delay(1000);
}
