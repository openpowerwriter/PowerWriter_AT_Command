cmake_minimum_required(VERSION 3.15)
project(powerwriter_at_commander_common C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(POWERWRITER_AT_CORE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../powerwriter_at_core")

add_library(powerwriter_at_cli_common STATIC
    src/cli_commands.cpp
    src/cli_output.cpp
    src/cli_transport_tcp.cpp
    src/cli_transport_posix.cpp
    src/cli_transport_win.cpp
    src/powerwriter_at_crypto.c
    src/powerwriter_at_port.c
    "${POWERWRITER_AT_CORE_DIR}/powerwriter_at_api.c"
    "${POWERWRITER_AT_CORE_DIR}/powerwriter_at_utils.c"
    "${POWERWRITER_AT_CORE_DIR}/powerwriter_at_samples.c"
    "${POWERWRITER_AT_CORE_DIR}/3rd/aes/aes.c"
    "${POWERWRITER_AT_CORE_DIR}/3rd/crc/crc32.c"
)

target_include_directories(powerwriter_at_cli_common PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${POWERWRITER_AT_CORE_DIR}"
    "${POWERWRITER_AT_CORE_DIR}/3rd"
)

# Match the Python bridge build: encrypted AT sessions are enabled at compile time.
target_compile_definitions(powerwriter_at_cli_common PRIVATE
    POWERWRITER_AT_ENCRYPT_ENABLE
)

find_package(Threads REQUIRED)
target_link_libraries(powerwriter_at_cli_common PUBLIC Threads::Threads)

if(WIN32)
    target_link_libraries(powerwriter_at_cli_common PUBLIC ws2_32)
endif()

if(APPLE)
    find_library(ICONV_LIBRARY iconv)
    if(ICONV_LIBRARY)
        target_link_libraries(powerwriter_at_cli_common PUBLIC "${ICONV_LIBRARY}")
    endif()
endif()
