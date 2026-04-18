# ota.cmake
#
# Include this from the top-level CMakeLists.txt:
#   include("lib/ota/ota.cmake")
#
# Then link against OTA_SERVER and TUNE_SERVER in your target:
#   target_link_libraries(${NAME} ... OTA_SERVER TUNE_SERVER)

# --- OTA firmware update server ---
add_library(OTA_SERVER STATIC
    ${CMAKE_CURRENT_LIST_DIR}/ota_server.c
)

target_include_directories(OTA_SERVER PUBLIC
    ${CMAKE_CURRENT_LIST_DIR}
    ${CMAKE_CURRENT_LIST_DIR}/../wifi_stream
)

target_link_libraries(OTA_SERVER PUBLIC
    pico_stdlib
    pico_bootrom
    hardware_flash
    hardware_sync
    pico_cyw43_arch_lwip_threadsafe_background
)

# --- Tunable parameters ---
add_library(TUNE_PARAMS STATIC
    ${CMAKE_CURRENT_LIST_DIR}/tune_params.c
)

target_include_directories(TUNE_PARAMS PUBLIC
    ${CMAKE_CURRENT_LIST_DIR}
)

target_link_libraries(TUNE_PARAMS PUBLIC
    pico_stdlib
    hardware_flash
    hardware_sync
)

# --- Tuning TCP server ---
add_library(TUNE_SERVER STATIC
    ${CMAKE_CURRENT_LIST_DIR}/tune_server.c
)

target_include_directories(TUNE_SERVER PUBLIC
    ${CMAKE_CURRENT_LIST_DIR}
    ${CMAKE_CURRENT_LIST_DIR}/../wifi_stream
)

target_link_libraries(TUNE_SERVER PUBLIC
    pico_stdlib
    TUNE_PARAMS
    pico_cyw43_arch_lwip_threadsafe_background
)
