cmake_minimum_required(VERSION 3.15)
project(powerwriter_at_commander_windows C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../powerwriter_at_commander_common"
                 "${CMAKE_CURRENT_BINARY_DIR}/common")

add_executable(powerwriter_at_commander main.cpp)
set_target_properties(powerwriter_at_commander PROPERTIES OUTPUT_NAME powerwriter_at_cli)
target_link_libraries(powerwriter_at_commander PRIVATE powerwriter_at_cli_common)

# Demo assets used by the benchmark workflow, resolved relative to the executable.
add_custom_command(TARGET powerwriter_at_commander POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/../powerwriter_at_commander_python/assets"
            "$<TARGET_FILE_DIR:powerwriter_at_commander>/assets")
