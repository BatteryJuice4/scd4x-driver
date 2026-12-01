# scd4x-driver — a small, MCU-independent C driver for the Sensirion SCD4x CO2 sensors.
cmake_minimum_required(VERSION 3.13)
project(scd4x_driver C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# The library: pure C, no platform dependencies. Implement the scd4x_bus_t I2C callback
# for your MCU; see README.md.
add_library(scd4x STATIC src/scd4x.c)
target_include_directories(scd4x PUBLIC include)

# Host unit test against a fake sensor. Opt out with -DSCD4X_BUILD_TESTS=OFF.
option(SCD4X_BUILD_TESTS "Build the host unit test" ON)
if(SCD4X_BUILD_TESTS)
    enable_testing()
    add_executable(test_scd4x test/test_scd4x.c)
    target_link_libraries(test_scd4x PRIVATE scd4x)
    target_include_directories(test_scd4x PRIVATE test)
    if(NOT MSVC)
        target_compile_options(test_scd4x PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME test_scd4x COMMAND test_scd4x)
endif()
