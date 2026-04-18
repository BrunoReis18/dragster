add_executable(${NAME} ${CMAKE_CURRENT_SOURCE_DIR}/main.c)

target_sources(${NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/dragster_bno055.c
)

target_include_directories(${NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

# Pull in our pico_stdlib which pulls in commonly used features
target_link_libraries(${NAME} pico_stdlib pico_binary_info PicoHM01B0 PicoBNO055 TELEMETRY_STREAM TUNE_SERVER TUNE_PARAMS OTA_SERVER pico_cyw43_arch hardware_vreg hardware_clocks hardware_flash hardware_sync)

# Image carries a version (for A/B selection) and TBYB marker (so the bootrom
# boots it probationally and rolls back if we never call ota_confirm_boot()).
# NOTE: Initial base image was flashed with TBYB disabled and version 1.0 so
# the bootrom would accept it without a fallback to revert to. OTA builds bump
# the version and enable TBYB so the bootrom can revert to the A-side base if
# the new image misbehaves.
pico_set_binary_version(${NAME} MAJOR 1 MINOR 5)
# OTA updates carry TBYB so the bootrom rolls back on a bad image.
target_compile_definitions(${NAME} PRIVATE PICO_CRT0_IMAGE_TYPE_TBYB=1)
# target_compile_definitions(OTA_SERVER PRIVATE OTA_SKIP_CONFIRM=1)

set_target_properties(${NAME} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
)

# enable usb output, disable uart output
pico_enable_stdio_usb(${NAME} 1)
pico_enable_stdio_uart(${NAME} 1)

# create map/bin/hex file etc.
pico_add_extra_outputs(${NAME})