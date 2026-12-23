#define W5500_PIN_MOSI 13
#define W5500_PIN_MISO 12
#define W5500_PIN_SCLK 14
#define W5500_PIN_CS 15
#define W5500_PIN_INT 4
#define W5500_PIN_RST 5
#define W5500_SPI_HOST SPI2_HOST
#define W5500_SPI_CLOCK_HZ (20 * 1000 * 1000)

#include "espidf_clock.h"
#include "espidf_crypto.h"
#include "espidf_device.h"
#include "espidf_logger.h"
#include "espidf_system.h"
#include "espidf_transport.h"
#include "espidf_updater.h"
#include "fota/fota_client.h"

#include <driver/gpio.h>
#include <driver/spi_master.h>
#include <esp_err.h>
#include <esp_eth.h>
#include <esp_eth_mac_w5500.h>
#include <esp_eth_netif_glue.h>
#include <esp_eth_phy_w5500.h>
#include <esp_event.h>
#include <esp_log.h>
#include <esp_netif.h>
#include <esp_netif_sntp.h>
#include <freertos/FreeRTOS.h>
#include <freertos/event_groups.h>
#include <nvs_flash.h>
#include <time.h>

namespace {
constexpr char kTag[] = "fota_w5500";
constexpr EventBits_t kEthernetIpReady = 1U << 0U;
constexpr time_t kMinimumSynchronizedTime = 1700000000;
constexpr char kServerUrl[] = "https://example.invalid";
constexpr char kDeviceId[] = "provisioned-device-id";
constexpr char kHardwareModel[] = "esp32-w5500";
constexpr char kCurrentVersion[] = "1.0.0";

const fota::fota_pinned_signing_key_t kSigningTrust = {"replace-with-key-id", "ECDSA_P256",
                                                       "-----BEGIN PUBLIC KEY-----\n"
                                                       "REPLACE_WITH_BASE64_DER_PUBLIC_KEY\n"
                                                       "-----END PUBLIC KEY-----\n"};

EventGroupHandle_t s_network_events = nullptr;
esp_eth_handle_t s_eth_handle = nullptr;
esp_netif_t* s_eth_netif = nullptr;
esp_eth_netif_glue_handle_t s_eth_glue = nullptr;
spi_device_interface_config_t s_spi_device_config = {};

void ethernet_event_handler(void*, esp_event_base_t, int32_t event_id, void*) {
    if (event_id == ETHERNET_EVENT_CONNECTED) {
        ESP_LOGI(kTag, "W5500 link connected; waiting for DHCP");
    } else if (event_id == ETHERNET_EVENT_DISCONNECTED) {
        xEventGroupClearBits(s_network_events, kEthernetIpReady);
        ESP_LOGW(kTag, "W5500 link disconnected");
    }
}

void ethernet_ip_event_handler(void*, esp_event_base_t, int32_t, void*) {
    xEventGroupSetBits(s_network_events, kEthernetIpReady);
    ESP_LOGI(kTag, "Ethernet received an IP address");
}

esp_err_t initialize_ethernet() {
    esp_err_t result = esp_netif_init();
    if (result != ESP_OK) {
        return result;
    }
    result = esp_event_loop_create_default();
    if (result != ESP_OK) {
        return result;
    }
    result = gpio_install_isr_service(0);
    if (result != ESP_OK && result != ESP_ERR_INVALID_STATE) {
        return result;
    }
    s_network_events = xEventGroupCreate();
    if (s_network_events == nullptr) {
        return ESP_ERR_NO_MEM;
    }

    spi_bus_config_t bus_config = {};
    bus_config.mosi_io_num = W5500_PIN_MOSI;
    bus_config.miso_io_num = W5500_PIN_MISO;
    bus_config.sclk_io_num = W5500_PIN_SCLK;
    bus_config.quadwp_io_num = -1;
    bus_config.quadhd_io_num = -1;
    result = spi_bus_initialize(W5500_SPI_HOST, &bus_config, SPI_DMA_CH_AUTO);
    if (result != ESP_OK) {
        return result;
    }

    s_spi_device_config.mode = 0;
    s_spi_device_config.clock_speed_hz = W5500_SPI_CLOCK_HZ;
    s_spi_device_config.input_delay_ns = 20;
    s_spi_device_config.spics_io_num = W5500_PIN_CS;
    s_spi_device_config.queue_size = 20;

    eth_mac_config_t mac_config = ETH_MAC_DEFAULT_CONFIG();
    eth_phy_config_t phy_config = ETH_PHY_DEFAULT_CONFIG();
    phy_config.reset_gpio_num = W5500_PIN_RST;
    eth_w5500_config_t w5500_config =
        ETH_W5500_DEFAULT_CONFIG(W5500_SPI_HOST, &s_spi_device_config);
    w5500_config.int_gpio_num = W5500_PIN_INT;

    esp_eth_mac_t* mac = esp_eth_mac_new_w5500(&w5500_config, &mac_config);
    esp_eth_phy_t* phy = esp_eth_phy_new_w5500(&phy_config);
    if (mac == nullptr || phy == nullptr) {
        return ESP_ERR_NO_MEM;
    }
    const esp_eth_config_t eth_config = ETH_DEFAULT_CONFIG(mac, phy);
    result = esp_eth_driver_install(&eth_config, &s_eth_handle);
    if (result != ESP_OK) {
        return result;
    }

    const esp_netif_config_t netif_config = ESP_NETIF_DEFAULT_ETH();
    s_eth_netif = esp_netif_new(&netif_config);
    if (s_eth_netif == nullptr) {
        return ESP_ERR_NO_MEM;
    }
    s_eth_glue = esp_eth_new_netif_glue(s_eth_handle);
    if (s_eth_glue == nullptr) {
        return ESP_ERR_NO_MEM;
    }
    result = esp_netif_attach(s_eth_netif, s_eth_glue);
    if (result != ESP_OK) {
        return result;
    }
    result = esp_netif_set_default_netif(s_eth_netif);
    if (result != ESP_OK) {
        return result;
    }
    result =
        esp_event_handler_register(ETH_EVENT, ESP_EVENT_ANY_ID, &ethernet_event_handler, nullptr);
    if (result != ESP_OK) {
        return result;
    }
    result = esp_event_handler_register(IP_EVENT, IP_EVENT_ETH_GOT_IP, &ethernet_ip_event_handler,
                                        nullptr);
    if (result != ESP_OK) {
        return result;
    }
    return esp_eth_start(s_eth_handle);
}

esp_err_t synchronize_time() {
    esp_sntp_config_t config = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
    config.start = false;
    esp_err_t result = esp_netif_sntp_init(&config);
    if (result != ESP_OK) {
        return result;
    }
    result = esp_netif_sntp_start();
    if (result != ESP_OK) {
        return result;
    }
    result = esp_netif_sntp_sync_wait(pdMS_TO_TICKS(60000U));
    if (result != ESP_OK || time(nullptr) < kMinimumSynchronizedTime) {
        return result == ESP_OK ? ESP_ERR_TIMEOUT : result;
    }
    return ESP_OK;
}
} // namespace

extern "C" void app_main(void) {
    esp_err_t result = nvs_flash_init();
    if (result != ESP_OK) {
        ESP_LOGE(kTag, "NVS init failed: %s", esp_err_to_name(result));
        return;
    }
    result = initialize_ethernet();
    if (result != ESP_OK) {
        ESP_LOGE(kTag, "W5500 Ethernet init failed: %s", esp_err_to_name(result));
        return;
    }
    const EventBits_t ready = xEventGroupWaitBits(s_network_events, kEthernetIpReady, pdFALSE,
                                                  pdTRUE, pdMS_TO_TICKS(120000U));
    if ((ready & kEthernetIpReady) == 0U) {
        ESP_LOGE(kTag, "Timed out waiting for an Ethernet IP address");
        return;
    }
    result = synchronize_time();
    if (result != ESP_OK) {
        ESP_LOGE(kTag, "SNTP synchronization failed: %s", esp_err_to_name(result));
        return;
    }

    fota::EspIdfDevice device(kDeviceId, kHardwareModel, kCurrentVersion);
    fota::EspIdfCrypto crypto;
    fota::EspIdfTransport transport;
    fota::EspIdfUpdater updater;
    fota::EspIdfSystem system;
    fota::EspIdfClock clock;
    fota::EspIdfLogger logger;
    if (transport.use_builtin_ca_bundle() != fota::fota_error_t::ok ||
        !transport.tls_verification_configured()) {
        ESP_LOGE(kTag, "Built-in CA bundle unavailable; refusing HTTPS");
        return;
    }

    const fota::fota_dependencies_t dependencies = {transport, updater, nullptr, crypto,
                                                    device,    system,  clock,   logger};
    fota::FotaClient client(dependencies, fota::fota_config_defaults(), kSigningTrust, kServerUrl,
                            kHardwareModel, kCurrentVersion);
    if (client.begin() != fota::fota_error_t::ok) {
        ESP_LOGE(kTag, "FOTA client initialization failed");
        return;
    }

    ESP_LOGI(kTag, "Ethernet and SNTP ready; FOTA uses pinned ECDSA_P256 verification");
    while (true) {
        if ((xEventGroupGetBits(s_network_events) & kEthernetIpReady) != 0U &&
            time(nullptr) >= kMinimumSynchronizedTime) {
            const fota::fota_error_t tick_result = client.tick();
            if (client.state() == fota::fota_state_t::failed) {
                ESP_LOGE(kTag, "FOTA failed with result %d", static_cast<int>(tick_result));
            }
        }
        vTaskDelay(pdMS_TO_TICKS(20U));
    }
}
