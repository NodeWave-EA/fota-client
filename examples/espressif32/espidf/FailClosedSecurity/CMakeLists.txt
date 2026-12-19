cmake_minimum_required(VERSION 3.16)

set(EXTRA_COMPONENT_DIRS
    "${CMAKE_CURRENT_LIST_DIR}/../../../../platforms/espressif32/espidf")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(fota_client_espidf_fail_closed_security)
