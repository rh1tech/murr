# frank-sdk: swd_wake — a RAM-only program (writes no flash) that wakes the RP2350's
# debug port from the inside and returns to BOOTSEL, for SWD that answers "cannot
# read IDR" on a good wire (docs/gotchas/swd-silent.md). `frank swdwake BOARD` runs it.
cmake_minimum_required(VERSION 3.19)
set(FRANK_BOARD "M2" CACHE STRING "Board")
include(${CMAKE_CURRENT_LIST_DIR}/../../cmake/board.cmake)
include(${FRANK_SDK_DIR}/pico_sdk_import.cmake)
project(swd_wake C CXX ASM)
pico_sdk_init()
add_executable(swd_wake main.c)
pico_set_binary_type(swd_wake no_flash)
target_link_libraries(swd_wake pico_stdlib)
pico_enable_stdio_usb(swd_wake 0)
pico_enable_stdio_uart(swd_wake 0)
pico_add_extra_outputs(swd_wake)
