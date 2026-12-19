#pragma once

#include <fota/fota_client.h>

#if defined(ESP32) && defined(ARDUINO)
#include "../platforms/espressif32/arduino/esp32_fota_client.h"
#elif defined(ESP8266) && defined(ARDUINO)
#include "../platforms/espressif8266/arduino/esp8266_fota_client.h"
#endif
