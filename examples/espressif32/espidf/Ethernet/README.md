# ESP-IDF W5500 Ethernet

This example brings up a W5500 SPI Ethernet controller, waits for DHCP and
SNTP synchronization, then runs the existing ESP-IDF transport and FOTA client
over the default lwIP interface. HTTPS requires the configured certificate
bundle, and firmware signatures are pinned to `ECDSA_P256`.

The pin defaults in `main/main.cpp` follow the common ESP32 W5500 wiring. Check
your board and module before flashing:

| Signal | `#define` | Default GPIO |
| --- | --- | ---: |
| MOSI | `W5500_PIN_MOSI` | 13 |
| MISO | `W5500_PIN_MISO` | 12 |
| SCLK | `W5500_PIN_SCLK` | 14 |
| CS | `W5500_PIN_CS` | 15 |
| INT | `W5500_PIN_INT` | 4 |
| RST | `W5500_PIN_RST` | 5 |

Change those constants to match the board wiring. The SPI host defaults to
`SPI2_HOST` and the SPI clock to 20 MHz.

From this directory, select the target and build:

```sh
idf.py set-target esp32s3
idf.py build
```

The target-neutral defaults support `esp32`, `esp32s2`, `esp32s3`, `esp32c3`,
`esp32c5`, and `esp32c6`. Set a real server URL, provision device credentials,
and replace the example signing key ID and public PEM before attempting an
update. The placeholder key and `example.invalid` URL are intentionally not
usable for firmware activation.

No board or W5500 module was available for hardware verification.
