cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})

project(Nordic)

target_sources(app PRIVATE
    src/main.c
    src/nordictag_ble.c
    src/nordictag_battery.c
    src/nordictag_config.c
)