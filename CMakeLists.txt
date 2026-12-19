cmake_minimum_required(VERSION 3.16)
project(fota_client_host LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(fota_client_core
    core/src/fota_version.cpp
    core/src/fota_config.cpp
    core/src/fota_state.cpp
    core/src/fota_identity.cpp
    core/src/fota_auth.cpp
    core/src/fota_verify.cpp
    core/src/fota_transport.cpp
    core/src/fota_update.cpp
    core/src/fota_diagnostics.cpp
    core/src/fota_logging.cpp
    core/src/fota_client.cpp
)

target_include_directories(fota_client_core PUBLIC
    core/include
    interfaces/include
)

target_compile_options(fota_client_core PRIVATE
    -Wall
    -Wextra
    -Werror
    -fno-exceptions
    -fno-rtti
)

enable_testing()
add_executable(fota_foundation_tests tests/unit/foundation_tests.cpp)
target_link_libraries(fota_foundation_tests PRIVATE fota_client_core)
target_include_directories(fota_foundation_tests PRIVATE
    core/include
    interfaces/include
)
target_compile_options(fota_foundation_tests PRIVATE
    -Wall
    -Wextra
    -Werror
    -fno-exceptions
    -fno-rtti
)

add_test(NAME fota_foundation_tests COMMAND fota_foundation_tests)

add_executable(fota_auth_tests tests/unit/auth_tests.cpp)
target_link_libraries(fota_auth_tests PRIVATE fota_client_core)
target_include_directories(fota_auth_tests PRIVATE core/include interfaces/include)
target_compile_options(fota_auth_tests PRIVATE
    -Wall
    -Wextra
    -Werror
    -fno-exceptions
    -fno-rtti
)
add_test(NAME fota_auth_tests COMMAND fota_auth_tests)

add_executable(fota_verification_tests tests/unit/verification_tests.cpp)
target_link_libraries(fota_verification_tests PRIVATE fota_client_core)
target_include_directories(fota_verification_tests PRIVATE core/include interfaces/include)
target_compile_options(fota_verification_tests PRIVATE
    -Wall
    -Wextra
    -Werror
    -fno-exceptions
    -fno-rtti
)
add_test(NAME fota_verification_tests COMMAND fota_verification_tests)

add_executable(fota_transport_tests tests/unit/transport_tests.cpp)
target_link_libraries(fota_transport_tests PRIVATE fota_client_core)
target_include_directories(fota_transport_tests PRIVATE core/include interfaces/include)
target_compile_options(fota_transport_tests PRIVATE
    -Wall
    -Wextra
    -Werror
    -fno-exceptions
    -fno-rtti
)
add_test(NAME fota_transport_tests COMMAND fota_transport_tests)

add_executable(fota_update_tests tests/unit/update_tests.cpp)
target_link_libraries(fota_update_tests PRIVATE fota_client_core)
target_include_directories(fota_update_tests PRIVATE core/include interfaces/include)
target_compile_options(fota_update_tests PRIVATE
    -Wall
    -Wextra
    -Werror
    -fno-exceptions
    -fno-rtti
)
add_test(NAME fota_update_tests COMMAND fota_update_tests)

add_executable(fota_system_tests tests/unit/system_tests.cpp)
target_link_libraries(fota_system_tests PRIVATE fota_client_core)
target_include_directories(fota_system_tests PRIVATE core/include interfaces/include)
target_compile_options(fota_system_tests PRIVATE
    -Wall
    -Wextra
    -Werror
    -fno-exceptions
    -fno-rtti
)
add_test(NAME fota_system_tests COMMAND fota_system_tests)

add_executable(fota_integration_tests tests/unit/integration_tests.cpp)
target_link_libraries(fota_integration_tests PRIVATE fota_client_core)
target_include_directories(fota_integration_tests PRIVATE core/include interfaces/include)
target_compile_options(fota_integration_tests PRIVATE
    -Wall
    -Wextra
    -Werror
    -fno-exceptions
    -fno-rtti
)
add_test(NAME fota_integration_tests COMMAND fota_integration_tests)
