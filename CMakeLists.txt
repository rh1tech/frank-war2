# FRANK War2 — Warcraft II for the FRANK boards (RP2350)
# https://github.com/rh1tech/frank-war2
#
# Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>, https://rh1.tech
#
# This program is free software: you can redistribute it and/or modify it
# under the terms of the GNU General Public License as published by the Free
# Software Foundation, either version 3 of the License, or (at your option)
# any later version. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
# file for details.
#
# SPDX-License-Identifier: GPL-3.0-or-later
#
# FRANK War2: Warcraft II for RP2350 (the FRANK boards, M2 pinout)
#
# The game engine (engine/) with two interfaces: the PSX game's (frank-war2,
# from the user's own PSX disc) and the PC game's at 640x480 (frank-war2-pc,
# the PSX disc's MAINDAT and the user's own Warcraft II PC CD).

cmake_minimum_required(VERSION 3.13)

set(PICO_BOARD frank_m2_rp2350b CACHE STRING "Pico board type")
set(PICO_BOARD_HEADER_DIRS ${CMAKE_CURRENT_LIST_DIR}/boards)
set(BOARD_VARIANT "M2" CACHE STRING "Board variant (only M2)")
set(CPU_SPEED "504" CACHE STRING "CPU clock in MHz: 252, 378, 504")
set(PSRAM_SPEED "168" CACHE STRING "PSRAM max frequency in MHz: 84, 100, 133, 168")
set(PSRAM_RXDELAY "6" CACHE STRING "PSRAM read sampling delay override (empty: derived from the clock)")
set(FLASH_SPEED "126" CACHE STRING "Flash chip max frequency in MHz")
set(FLASH_RXDELAY "5" CACHE STRING "Flash read sampling delay override (empty: derived from the clock)")
# Native USB: the keyboard/mouse host (release), or with -DUSB_HID=OFF the USB
# CDC console for development ("~BOOT~" reboots into BOOTSEL).
option(USB_HID "Native USB is the keyboard/mouse host (OFF: USB CDC console)" OFF)
set(USB_HID_ENABLED ${USB_HID})

if(CPU_SPEED GREATER_EQUAL 504)
    set(CPU_VOLTAGE "VREG_VOLTAGE_1_65")
elseif(CPU_SPEED GREATER_EQUAL 378)
    set(CPU_VOLTAGE "VREG_VOLTAGE_1_60")
else()
    set(CPU_VOLTAGE "VREG_VOLTAGE_1_50")
endif()

set(SD_PIN_SCK 6)
set(SD_PIN_MOSI 7)
set(SD_PIN_MISO 4)
set(SD_PIN_CS 5)
set(I2S_DATA_PIN 9)
set(I2S_CLK_PIN 10)

include(pico_sdk_import.cmake)

project(frank-war2 C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

file(READ "${CMAKE_CURRENT_LIST_DIR}/version.txt" W2_VERSION_RAW)
string(STRIP "${W2_VERSION_RAW}" W2_VERSION_RAW)
string(REGEX REPLACE "[ \t]+" ";" W2_VERSION_PARTS "${W2_VERSION_RAW}")
list(GET W2_VERSION_PARTS 0 W2_VERSION_MAJOR)
list(GET W2_VERSION_PARTS 1 W2_VERSION_MINOR)
if(W2_VERSION_MINOR LESS 10)
    set(W2_VERSION "${W2_VERSION_MAJOR}.0${W2_VERSION_MINOR}")
else()
    set(W2_VERSION "${W2_VERSION_MAJOR}.${W2_VERSION_MINOR}")
endif()

pico_sdk_init()


# ---------------------------------------------------------------------
# Drivers (shared with the other FRANK ports)
# ---------------------------------------------------------------------
add_subdirectory(drivers/fatfs)
add_subdirectory(drivers/sdcard)
add_subdirectory(drivers/usbhid)
add_subdirectory(drivers/audio)

add_library(drivers STATIC
    drivers/psram_init.c
    drivers/psram_allocator.c
    drivers/psram_heap.c
    drivers/dlmalloc.c
    drivers/hdmi/psx_video.c
    drivers/hdmi/hstx_packet.c
    drivers/hdmi/hstx_data_island_queue.c
)
target_include_directories(drivers PUBLIC drivers drivers/hdmi)
target_link_libraries(drivers PUBLIC pico_stdlib hardware_dma hardware_irq hardware_clocks hardware_gpio)
set_source_files_properties(drivers/dlmalloc.c PROPERTIES COMPILE_DEFINITIONS
    "ONLY_MSPACES=1;HAVE_MMAP=0;HAVE_MORECORE=0;NO_MALLOC_STATS=1;USE_LOCKS=0;ABORT_ON_ASSERT_FAILURE=0;MALLOC_FAILURE_ACTION=;LACKS_SYS_MMAN_H=1;LACKS_UNISTD_H=1;LACKS_SYS_PARAM_H=1"
)
target_compile_definitions(drivers PUBLIC
    PSRAM_MAX_FREQ_MHZ=${PSRAM_SPEED}
    $<$<BOOL:${PSRAM_RXDELAY}>:PSRAM_RXDELAY=${PSRAM_RXDELAY}>
    PSXV_PIN_BASE=12
)

set(W2_DEFINES
    BOARD_${BOARD_VARIANT}
    CPU_CLOCK_MHZ=${CPU_SPEED}
    CPU_VOLTAGE=${CPU_VOLTAGE}
    PSRAM_MAX_FREQ_MHZ=${PSRAM_SPEED}
    $<$<BOOL:${PSRAM_RXDELAY}>:PSRAM_RXDELAY=${PSRAM_RXDELAY}>
    FLASH_MAX_FREQ_MHZ=${FLASH_SPEED}
    $<$<BOOL:${FLASH_RXDELAY}>:FLASH_RXDELAY=${FLASH_RXDELAY}>
    PICO_AUDIO_I2S_DATA_PIN=${I2S_DATA_PIN}
    PICO_AUDIO_I2S_CLOCK_PIN_BASE=${I2S_CLK_PIN}
    CASTLE_VERSION="${W2_VERSION}"
    W2_VERSION="${W2_VERSION}"
    $<$<NOT:$<BOOL:${USB_HID_ENABLED}>>:CASTLE_USB_CONSOLE=1>
)

# Platform code shared by the diag and game firmware
add_library(w2_platform STATIC
    src/common/font6x8.c
    src/common/fbcon.c
    src/rp2350/platform.c
    src/rp2350/uart_buffered.c
)
target_include_directories(w2_platform PUBLIC src/common src/rp2350)
target_compile_definitions(w2_platform PUBLIC ${W2_DEFINES})
target_link_libraries(w2_platform PUBLIC
    pico_stdlib pico_multicore hardware_clocks hardware_vreg hardware_watchdog
    drivers fatfs sdcard usbhid audio_driver)
if(NOT USB_HID_ENABLED)
    # files over the USB CDC console (tools/console.py get / put)
    target_sources(w2_platform PRIVATE src/rp2350/cdc_xfer.c)
    target_link_libraries(w2_platform PUBLIC pico_stdio_usb)
endif()

# ---------------------------------------------------------------------
# Hardware bring-up firmware
# ---------------------------------------------------------------------
add_executable(frank-war2-diag src/diag/diag_main.c)
target_link_libraries(frank-war2-diag w2_platform)
target_link_options(frank-war2-diag PRIVATE -Wl,--wrap=panic)
pico_set_linker_script(frank-war2-diag ${CMAKE_CURRENT_SOURCE_DIR}/memmap_psram.ld)
if(USB_HID_ENABLED)
    pico_enable_stdio_usb(frank-war2-diag 0)
else()
    pico_enable_stdio_usb(frank-war2-diag 1)
endif()
pico_enable_stdio_uart(frank-war2-diag 1)
pico_add_extra_outputs(frank-war2-diag)


# ---------------------------------------------------------------------
# The firmware: the engine (engine/) with its PSX interface (engine/ui)
# ---------------------------------------------------------------------
file(GLOB W2_ENGINE_SOURCES
    ${CMAKE_CURRENT_LIST_DIR}/engine/sim/*.c
    ${CMAKE_CURRENT_LIST_DIR}/engine/data/*.c
    ${CMAKE_CURRENT_LIST_DIR}/engine/common/*.c
    ${CMAKE_CURRENT_LIST_DIR}/engine/ui/*.c)
list(APPEND W2_ENGINE_SOURCES ${CMAKE_CURRENT_LIST_DIR}/engine/host/host.c)
add_library(w2_engine_core OBJECT ${W2_ENGINE_SOURCES})
target_include_directories(w2_engine_core PRIVATE engine/include engine/host)
target_compile_definitions(w2_engine_core PRIVATE W2_HOST_NO_MAIN W2_SAVE_SECTIONS
    "W2_SCREEN_SECTION=__attribute__((section(\".sram_bss.w2_screen\")))"
    "W2_TILE_SECTION=__attribute__((section(\".sram_bss.w2_tiles\")))"
    malloc=w2b_malloc calloc=w2b_calloc realloc=w2b_realloc free=w2b_free)
target_compile_options(w2_engine_core PRIVATE -O2 -fdata-sections -ffunction-sections
    -include ${CMAKE_CURRENT_LIST_DIR}/src/engine_rp2350/board_heap.h)
target_link_libraries(w2_engine_core PRIVATE pico_base_headers)

add_executable(frank-war2
    src/engine_rp2350/main.c
    src/engine_rp2350/video.c
    src/engine_rp2350/audio.c
    src/engine_rp2350/music.c
    src/engine_rp2350/input.c
    src/engine_rp2350/files.c
    src/engine_rp2350/heap.c
    src/rp2350/shell.c
    src/common/ui_font.c
    $<TARGET_OBJECTS:w2_engine_core>
)
target_include_directories(frank-war2 PRIVATE src/engine_rp2350 engine/include engine/host)
target_link_libraries(frank-war2 w2_platform hardware_dma pico_multicore pico_sync)
pico_set_linker_script(frank-war2 ${CMAKE_CURRENT_SOURCE_DIR}/memmap_engine.ld)
target_link_options(frank-war2 PRIVATE -Wl,--wrap=panic -Wl,--print-memory-usage)
set_property(TARGET frank-war2 APPEND PROPERTY LINK_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/memmap_engine.ld)
if(USB_HID_ENABLED)
    pico_enable_stdio_usb(frank-war2 0)
else()
    pico_enable_stdio_usb(frank-war2 1)
    target_compile_definitions(frank-war2 PRIVATE PICO_STDIO_USB_STDOUT_TIMEOUT_US=0)
endif()
pico_enable_stdio_uart(frank-war2 1)
pico_add_extra_outputs(frank-war2)


# ---------------------------------------------------------------------
# The PC interface's firmware: the same engine with engine/pc, the DOS
# game's look at 640x480 from the PC CD's files (frank-war2-pc)
# ---------------------------------------------------------------------
file(GLOB W2_PC_SOURCES
    ${CMAKE_CURRENT_LIST_DIR}/engine/sim/*.c
    ${CMAKE_CURRENT_LIST_DIR}/engine/data/*.c
    ${CMAKE_CURRENT_LIST_DIR}/engine/common/*.c
    ${CMAKE_CURRENT_LIST_DIR}/engine/pc/*.c)
list(APPEND W2_PC_SOURCES ${CMAKE_CURRENT_LIST_DIR}/engine/host/host.c)
add_library(w2_pc_core OBJECT ${W2_PC_SOURCES})
target_include_directories(w2_pc_core PRIVATE engine/include engine/host engine/pc)
target_compile_definitions(w2_pc_core PRIVATE W2_HOST_NO_MAIN W2_SAVE_SECTIONS
    "PC_FRAME_SECTION=__attribute__((section(\".sram_bss.pc_frame\")))"
    "PC_FAST=__attribute__((section(\".time_critical.pc\")))"
    "PC_SRAM=__attribute__((section(\".sram_bss.pc_tiles\")))"
    malloc=w2b_malloc calloc=w2b_calloc realloc=w2b_realloc free=w2b_free)
target_compile_options(w2_pc_core PRIVATE -O2 -fdata-sections -ffunction-sections
    -include ${CMAKE_CURRENT_LIST_DIR}/src/engine_rp2350/board_heap.h)
target_link_libraries(w2_pc_core PRIVATE pico_base_headers)

# the engine's linker script, its sections by this object library's name
file(READ ${CMAKE_CURRENT_SOURCE_DIR}/memmap_engine.ld W2_PC_LD)
string(REPLACE "w2_engine_core.dir" "w2_pc_core.dir" W2_PC_LD "${W2_PC_LD}")
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/memmap_pc.ld "${W2_PC_LD}")

add_executable(frank-war2-pc
    src/engine_rp2350/pc_main.c
    src/engine_rp2350/pc_video.c
    src/engine_rp2350/pc_input.c
    src/engine_rp2350/audio.c
    src/engine_rp2350/music.c
    src/engine_rp2350/files.c
    src/engine_rp2350/heap.c
    src/engine_rp2350/pc_shell.c
    src/common/ui_font.c
    $<TARGET_OBJECTS:w2_pc_core>
)
target_include_directories(frank-war2-pc PRIVATE src/engine_rp2350 engine/include engine/host engine/pc)
target_compile_definitions(frank-war2-pc PRIVATE BOARD_AUDIO_RATE=48000)
target_link_libraries(frank-war2-pc w2_platform hardware_dma pico_multicore pico_sync)
pico_set_linker_script(frank-war2-pc ${CMAKE_CURRENT_BINARY_DIR}/memmap_pc.ld)
target_link_options(frank-war2-pc PRIVATE -Wl,--wrap=panic -Wl,--print-memory-usage)
set_property(TARGET frank-war2-pc APPEND PROPERTY LINK_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/memmap_engine.ld)
if(USB_HID_ENABLED)
    pico_enable_stdio_usb(frank-war2-pc 0)
else()
    pico_enable_stdio_usb(frank-war2-pc 1)
    target_compile_definitions(frank-war2-pc PRIVATE PICO_STDIO_USB_STDOUT_TIMEOUT_US=0)
endif()
pico_enable_stdio_uart(frank-war2-pc 1)
pico_add_extra_outputs(frank-war2-pc)
