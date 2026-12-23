set(FOTA_CORE_DIR "${CMAKE_CURRENT_LIST_DIR}/../../../../../core")
set(FOTA_INTERFACES_DIR "${CMAKE_CURRENT_LIST_DIR}/../../../../../interfaces")

idf_component_register(
    SRCS
        "main.cpp"
        "${FOTA_CORE_DIR}/src/fota_version.cpp"
        "${FOTA_CORE_DIR}/src/fota_config.cpp"
        "${FOTA_CORE_DIR}/src/fota_state.cpp"
        "${FOTA_CORE_DIR}/src/fota_identity.cpp"
        "${FOTA_CORE_DIR}/src/fota_auth.cpp"
        "${FOTA_CORE_DIR}/src/fota_verify.cpp"
        "${FOTA_CORE_DIR}/src/fota_transport.cpp"
        "${FOTA_CORE_DIR}/src/fota_update.cpp"
        "${FOTA_CORE_DIR}/src/fota_diagnostics.cpp"
        "${FOTA_CORE_DIR}/src/fota_logging.cpp"
        "${FOTA_CORE_DIR}/src/fota_client.cpp"
    INCLUDE_DIRS
        "."
        "${FOTA_CORE_DIR}/include"
        "${FOTA_INTERFACES_DIR}/include"
    REQUIRES
        app_update
        esp_driver_gpio
        esp_driver_spi
        esp_event
        esp_eth
        esp_http_client
        esp_netif
        esp-tls
        espidf
        heap
        log
        lwip
        mbedtls
        nvs_flash
        spi_flash
        esp_timer
        espressif__w5500
)

target_compile_options(${COMPONENT_LIB} PRIVATE
    -std=gnu++14
    -Wall
    -Wextra
    -Werror
    -fno-exceptions
    -fno-rtti
)
