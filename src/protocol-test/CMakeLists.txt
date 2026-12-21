
cmake_minimum_required(VERSION 3.13)
set(PICO_BOARD pico2_w)            # must come before the SDK import
include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)
project(protocol-test C CXX ASM)
pico_sdk_init()

add_executable(protocol-test main.cpp)
target_link_libraries(protocol-test pico_stdlib hardware_pwm)
target_compile_options(protocol-test PRIVATE -Wall)
# If the laptop stops reading, give up on a printf after 10 ms (default is
# 500 ms). Key releases have to wait while printf is blocked.
target_compile_definitions(protocol-test PRIVATE PICO_STDIO_USB_STDOUT_TIMEOUT_US=10000)
pico_enable_stdio_usb(protocol-test 1)  # printf over USB serial
pico_enable_stdio_uart(protocol-test 0)
pico_add_extra_outputs(protocol-test)   # makes the .uf2
