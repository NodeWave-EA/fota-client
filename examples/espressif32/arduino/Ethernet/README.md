# ESP32 Arduino W5500 Ethernet

This example uses Arduino-ESP32 3.x `ETH.h` with the W5500 SPI interface.
Ethernet is attached to the Arduino network manager/lwIP default route; the
existing `Esp32FotaClient` and `Esp32Transport` continue to provide HTTPS and
fail-closed server certificate verification. FOTA starts only after Ethernet
has an IP address and SNTP has synchronized the clock.

The initial pin constants in `src/main.cpp` use the common ESP32 W5500 wiring.
Check the board schematic and edit these before flashing:

| Signal | `#define` | Default GPIO |
| --- | --- | ---: |
| MOSI | `W5500_PIN_MOSI` | 13 |
| MISO | `W5500_PIN_MISO` | 12 |
| SCLK | `W5500_PIN_SCLK` | 14 |
| CS | `W5500_PIN_CS` | 15 |
| INT | `W5500_PIN_INT` | 4 |
| RST | `W5500_PIN_RST` | 5 |

The defaults are examples, not guaranteed pin assignments for every ESP32
board. The SPI host is `SPI2_HOST` and the clock is 20 MHz.

Build from this directory with `pio run -e esp32s3`. The configuration also
provides `esp32`, `esp32s2`, `esp32c3`, `esp32c5`, and `esp32c6` environments.
Replace the example URL, device metadata, and signing key values in
`src/main.cpp`; the `example.invalid` endpoint and placeholder PEM cannot
activate an update. The pinned signature algorithm remains `ECDSA_P256`.

No W5500 module or target board was available for hardware verification.
