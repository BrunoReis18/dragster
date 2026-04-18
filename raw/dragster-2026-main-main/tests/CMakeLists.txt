# Host-side unit tests for Dragster 2026 firmware.
#
# This CMake project is independent of the main firmware build — it uses
# the host compiler (not arm-none-eabi-gcc) and compiles production
# source files from lib/ota/ against lightweight shims in tests/shims/
# that stand in for the pico-sdk. Run with:
#
#   mkdir tests/build && cd tests/build
#   cmake .. && make
#   ctest --output-on-failure
#
# Or directly run each test binary: ./test_tune_params etc.

cmake_minimum_required(VERSION 3.13)
project(dragster_tests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

add_compile_options(-Wall -Wextra -Wno-unused-parameter -g -O0)

# SDK shims come FIRST in the include path so tune_params.c's
# `#include "hardware/flash.h"` resolves to our fake one.
include_directories(
    ${CMAKE_SOURCE_DIR}/shims
    ${CMAKE_SOURCE_DIR}/../lib/ota
)

add_library(test_harness STATIC test_harness.c)

enable_testing()

function(dragster_test name)
    add_executable(${name} ${ARGN})
    target_link_libraries(${name} test_harness m)
    add_test(NAME ${name} COMMAND ${name})
endfunction()

# Tests that compile production code directly.
dragster_test(test_tune_params
    test_tune_params.c
    ${CMAKE_SOURCE_DIR}/../lib/ota/tune_params.c
)

dragster_test(test_crc32
    test_crc32.c
)

dragster_test(test_ota_protocol
    test_ota_protocol.c
)
