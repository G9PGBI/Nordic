cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})

project(Nordic)

target_sources(app PRIVATE
    src/main.c
    src/smarttag_ble.c
    src/smarttag_battery.c
    src/smarttag_config.c
)