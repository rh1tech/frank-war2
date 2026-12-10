# FRANK War2 — Warcraft II, reimplemented: RP2350 boards, macOS, Windows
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
# FRANK War2: Warcraft II for RP2350, on frank-sdk (its platform and drivers)
#
# The game engine (engine/) with two interfaces: the PSX game's (frank-war2,
# from the user's own PSX disc) and the PC game's at 640x480 (frank-war2-pc,
# the PSX disc's MAINDAT and the user's own Warcraft II PC CD).

cmake_minimum_required(VERSION 3.19)

# The board: every frank-sdk board with HSTX HDMI and 8 MB of PSRAM. Both
# interfaces scan out 16-bit lines through psx_video (the PSX frame is BGR555,
# the PC frame's palette is applied per line with the cursor laid over), which
# PIO HDMI (M1, Z0) does not have.
set(W2_BOARDS M2 NA NB FZ FN PC TW OL AF)
set(FRANK_BOARD "M2" CACHE STRING "Board: ${W2_BOARDS}")
string(TOUPPER "${FRANK_BOARD}" FRANK_BOARD)
if(NOT FRANK_BOARD IN_LIST W2_BOARDS)
    message(FATAL_ERROR "frank-war2: FRANK_BOARD must be one of ${W2_BOARDS}")
endif()

# frank-sdk: the submodule, or a checkout next to it while both change
set(FRANK_SDK_PATH "${CMAKE_CURRENT_LIST_DIR}/frank-sdk" CACHE PATH "frank-sdk checkout")

# The USB ports. Development (the default): the board's console, the USB CDC
# console on the native port where it has one ("~BOOT~" reboots into BOOTSEL,
# tools/console.py get / put moves files), the keyboard and mouse on PS/2 or
# PIO-USB. Release (W2_RELEASE): where the native port is the only USB host
# (M2, PC, NA, NB, TW, OL) it is the keyboard/mouse host, with no console on
# M2/PC (their UART0 pins are the PS/2 mouse) and the UART on NA, NB, TW, OL.
# FZ, FN, AF keep the SDK's choice: the console on the native port, the host
# on PIO-USB.
option(W2_RELEASE "Native USB is the keyboard/mouse host (release)" OFF)
if(W2_RELEASE AND FRANK_BOARD MATCHES "^(M2|PC|NA|NB|TW|OL)$")
    if(NOT DEFINED FRANK_CONSOLE)
        if(FRANK_BOARD MATCHES "^(M2|PC)$")
            set(FRANK_CONSOLE none CACHE STRING "Console: usb, uart or none")
        else()
            set(FRANK_CONSOLE uart CACHE STRING "Console: usb, uart or none")
        endif()
    endif()
    if(NOT DEFINED FRANK_USB_HOST)
        set(FRANK_USB_HOST native CACHE STRING "USB host: native, pio or none")
    endif()
endif()

include(${FRANK_SDK_PATH}/cmake/board.cmake)

# -DW2_MHZ=252|504 runs this clock instead of the board file's (the release
# images come at both): every source gets it, frank-sdk's included
set(W2_MHZ "" CACHE STRING "clk_sys in MHz (252 or 504) instead of the board file's")
if(W2_MHZ)
    if(W2_MHZ GREATER_EQUAL 504)
        set(_vreg VREG_VOLTAGE_1_65)
    elseif(W2_MHZ GREATER_EQUAL 378)
        set(_vreg VREG_VOLTAGE_1_50)
    else()
        set(_vreg VREG_VOLTAGE_1_10)
    endif()
    add_compile_definitions(FRANK_CPU_MHZ=${W2_MHZ} FRANK_VREG=${_vreg})
endif()
include(${FRANK_SDK_DIR}/pico_sdk_import.cmake)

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

add_subdirectory(${FRANK_SDK_PATH} frank-sdk)
if(NOT FRANK_VIDEO_OUT STREQUAL "hdmi" OR NOT FRANK_HDMI_BACKEND STREQUAL "hstx")
    message(FATAL_ERROR "frank-war2: HDMI over HSTX only (FRANK_VIDEO_OUT=hdmi, FRANK_HDMI_BACKEND=hstx)")
endif()

# files over the USB CDC console (tools/console.py get / put): the SDK's own
# stdio_usb, i.e. the USB console with no USB host beside it
set(W2_CDC_XFER OFF)
if(FRANK_CONSOLE STREQUAL "usb" AND FRANK_USB_HOST STREQUAL "none")
    set(W2_CDC_XFER ON)
endif()

# the engine's .data/.bss in PSRAM (but the archive reader's), and the bounds
# of the simulation's state that a saved game is (__w2sim_*), in frank-sdk's
# linker script: written per object library (w2_engine_core, w2_pc_core)
function(w2_linker_script target objlib)
    file(READ ${FRANK_SDK_DIR}/ld/memmap_frank.ld _ld)
    set(_data_in "        __psram_data_start__ = .;
        *(.psram_data*)")
    set(_bss_in "        __psram_bss_start__ = .;
        *(SORT_BY_ALIGNMENT(SORT_BY_NAME(.psram_bss*)))")
    string(FIND "${_ld}" "${_data_in}" _a)
    string(FIND "${_ld}" "${_bss_in}" _b)
    if(_a LESS 0 OR _b LESS 0)
        message(FATAL_ERROR "frank-war2: frank-sdk's ld/memmap_frank.ld no longer has the PSRAM sections this patches")
    endif()
    set(_d "*${objlib}.dir")
    string(REPLACE "${_data_in}" "        __psram_data_start__ = .;
        /* frank-war2: the engine's state (saved games), the simulation and the
         * data but the archive reader; then the rest of the engine */
        __w2sim_data_start__ = .;
        ${_d}/engine/sim/*(.data .data.*)
        EXCLUDE_FILE(*archive.c.o) ${_d}/engine/data/*(.data .data.*)
        . = ALIGN(4);
        __w2sim_data_end__ = .;
        ${_d}*(.data .data.*)
        *(.psram_data*)" _ld "${_ld}")
    string(REPLACE "${_bss_in}" "        __psram_bss_start__ = .;
        __w2sim_bss_start__ = .;
        ${_d}/engine/sim/*(.bss .bss.* COMMON)
        EXCLUDE_FILE(*archive.c.o) ${_d}/engine/data/*(.bss .bss.* COMMON)
        . = ALIGN(4);
        __w2sim_bss_end__ = .;
        ${_d}*(.bss .bss.* COMMON)
        *(SORT_BY_ALIGNMENT(SORT_BY_NAME(.psram_bss*)))" _ld "${_ld}")
    set(_out ${CMAKE_CURRENT_BINARY_DIR}/${target}_memmap.ld)
    file(WRITE ${_out} "${_ld}")
    pico_set_linker_script(${target} ${_out})
    set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS ${FRANK_SDK_DIR}/ld/memmap_frank.ld)
endfunction()

# the board's side, shared by both firmwares
set(W2_BOARD_DEFS
    W2_VERSION="${W2_VERSION}"
    CASTLE_VERSION="${W2_VERSION}"
    $<$<BOOL:${W2_CDC_XFER}>:W2_CDC_XFER=1>
    # core 1 runs the scan-out's interrupts only: 2 KB was enough before
    FRANK_CORE1_STACK=4096
)
function(w2_firmware target name)
    target_compile_definitions(${target} PRIVATE ${W2_BOARD_DEFS})
    target_link_libraries(${target} frank_video frank_audio frank_storage frank_input
        hardware_dma pico_multicore pico_sync)
    if(W2_CDC_XFER)
        target_sources(${target} PRIVATE src/rp2350/cdc_xfer.c)
    endif()
    frank_firmware(${target} NAME ${name})
endfunction()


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
    src/common/font6x8.c
    $<TARGET_OBJECTS:w2_engine_core>
)
target_include_directories(frank-war2 PRIVATE src/engine_rp2350 src/rp2350 src/common engine/include engine/host)
w2_firmware(frank-war2 frank-war2)
w2_linker_script(frank-war2 w2_engine_core)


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

add_executable(frank-war2-pc
    src/engine_rp2350/pc_main.c
    src/engine_rp2350/pc_video.c
    src/engine_rp2350/pc_input.c
    src/engine_rp2350/audio.c
    src/engine_rp2350/music.c
    src/engine_rp2350/files.c
    src/engine_rp2350/heap.c
    src/engine_rp2350/pc_shell.c
    src/common/font6x8.c
    $<TARGET_OBJECTS:w2_pc_core>
)
target_include_directories(frank-war2-pc PRIVATE src/engine_rp2350 src/rp2350 src/common engine/include engine/host engine/pc)
target_compile_definitions(frank-war2-pc PRIVATE BOARD_AUDIO_RATE=48000)
w2_firmware(frank-war2-pc frank-war2-pc)
w2_linker_script(frank-war2-pc w2_pc_core)

message(STATUS "frank-war2 ${W2_VERSION} for ${FRANK_BOARD}: console ${FRANK_CONSOLE}, USB host ${FRANK_USB_HOST}, files over the console ${W2_CDC_XFER}")
