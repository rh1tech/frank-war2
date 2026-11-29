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
# FRANK War2 on the desktop (macOS, Windows): the same engine as the
# firmware, in a window. Two programs, as the two firmware files:
#   "FRANK War2 PSX"  the PSX edition (engine/ui)
#   "FRANK War2 PC"   the PC edition (engine/pc)
# SDL2 is built from its source release and linked statically.
#
#   cmake -S desktop -B build-desktop -G Ninja -DCMAKE_BUILD_TYPE=Release
#   cmake --build build-desktop
# (desktop/build_mac.sh: the universal apps, signed, and the DMG;
#  desktop/build_win.sh: the Windows .exe files from macOS with MinGW-w64)

cmake_minimum_required(VERSION 3.20)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "macOS version the apps run on")
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Apple silicon and Intel")
    endif()
endif()

if(APPLE)
    project(frank-war2-desktop C OBJC)
else()
    project(frank-war2-desktop C)
endif()
if(WIN32)
    enable_language(RC)
endif()
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(ROOT ${CMAKE_CURRENT_LIST_DIR}/..)
file(READ "${ROOT}/version.txt" _ver)
string(STRIP "${_ver}" _ver)
string(REGEX REPLACE "[ \t]+" ";" _ver "${_ver}")
list(GET _ver 0 W2_MAJOR)
list(GET _ver 1 W2_MINOR)
if(W2_MINOR LESS 10)
    set(W2_VERSION "${W2_MAJOR}.0${W2_MINOR}")
else()
    set(W2_VERSION "${W2_MAJOR}.${W2_MINOR}")
endif()

# ---- SDL2, from its source release, static ----
include(FetchContent)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
set(SDL2_DISABLE_INSTALL ON CACHE BOOL "" FORCE)
FetchContent_Declare(SDL2
    URL https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-2.32.10.tar.gz
    URL_HASH SHA256=5f5993c530f084535c65a6879e9b26ad441169b3e25d789d83287040a9ca5165
    DOWNLOAD_EXTRACT_TIMESTAMP ON)
FetchContent_MakeAvailable(SDL2)

# ---- the engine, as tools/front.sh builds it ----
set(W2_FLAGS W2_HOST_NO_MAIN W2_SAVE_SECTIONS)
if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
    set(W2_WARN -Wall -Wextra)
endif()
if(CMAKE_C_COMPILER_ID STREQUAL "GNU")
    # GCC only, and harmless here: bounded snprintf into short labels, an
    # unsigned id against a table size
    list(APPEND W2_WARN -Wno-format-truncation -Wno-sign-compare)
endif()

# the simulation's state (sim, data but the archive reader) in its own
# sections: a saved game is that memory (engine/common/savegame.c)
file(GLOB W2_STATE ${ROOT}/engine/sim/*.c ${ROOT}/engine/data/*.c)
list(FILTER W2_STATE EXCLUDE REGEX "/archive\\.c$")
file(GLOB W2_COMMON ${ROOT}/engine/common/*.c)
list(APPEND W2_COMMON ${ROOT}/engine/data/archive.c ${ROOT}/engine/host/host.c)
file(GLOB W2_PSX_UI ${ROOT}/engine/ui/*.c)
file(GLOB W2_PC_UI ${ROOT}/engine/pc/*.c)

function(w2_engine name)
    cmake_parse_arguments(E "" "" "SOURCES;INCLUDES" ${ARGN})
    if(WIN32)
        # Windows: the state's .data and .bss renamed into .data$w2b and
        # .data$w2d, bracketed by win/w2sections.c's markers
        add_library(${name}_state STATIC ${W2_STATE})
        set(_in $<TARGET_FILE:${name}_state>)
        set(_out ${CMAKE_CURRENT_BINARY_DIR}/lib${name}_state_w2.a)
        add_custom_command(OUTPUT ${_out}
            COMMAND ${CMAKE_OBJCOPY} --rename-section .data=.data$w2b --rename-section .bss=.data$w2d ${_in} ${_out}
            DEPENDS ${name}_state VERBATIM)
        add_custom_target(${name}_state_w2 DEPENDS ${_out})
    else()
        add_library(${name}_state OBJECT ${W2_STATE})
    endif()
    target_compile_options(${name}_state PRIVATE ${W2_WARN} -include ${ROOT}/engine/include/simsection.h)
    add_library(${name}_rest OBJECT ${W2_COMMON} ${E_SOURCES})
    target_compile_options(${name}_rest PRIVATE ${W2_WARN})
    foreach(t ${name}_state ${name}_rest)
        target_include_directories(${t} PRIVATE ${ROOT}/engine/include ${ROOT}/engine/host ${E_INCLUDES})
        target_compile_definitions(${t} PRIVATE ${W2_FLAGS})
        target_link_libraries(${t} PRIVATE SDL2::SDL2-static)
    endforeach()
endfunction()

w2_engine(w2psx SOURCES ${W2_PSX_UI})
w2_engine(w2pc SOURCES ${W2_PC_UI} INCLUDES ${ROOT}/engine/pc)

# ---- the apps ----
set(DESK_SOURCES src/desk.c src/import.c ${ROOT}/src/common/font6x8.c)

function(w2_app target name main engine id)
    if(WIN32)
        add_executable(${target} WIN32 ${main} ${DESK_SOURCES} win/w2sections.c win/about.c $<TARGET_OBJECTS:${engine}_rest>)
        add_dependencies(${target} ${engine}_state_w2)
        # the state after the objects that use it; everything static: no DLLs beside the .exe
        target_link_libraries(${target} PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/lib${engine}_state_w2.a)
        target_link_options(${target} PRIVATE -static -static-libgcc)
        set(W2_APP_NAME "${name}")
        set(W2_ICO ${CMAKE_CURRENT_LIST_DIR}/win/frank-war2.ico)
        set(W2_MANIFEST ${CMAKE_CURRENT_LIST_DIR}/win/frank-war2.manifest)
        configure_file(win/frank-war2.rc.in ${CMAKE_CURRENT_BINARY_DIR}/${target}.rc @ONLY)
        target_sources(${target} PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/${target}.rc)
    else()
        add_executable(${target} MACOSX_BUNDLE ${main} ${DESK_SOURCES} mac/menu.m
            $<TARGET_OBJECTS:${engine}_state> $<TARGET_OBJECTS:${engine}_rest>)
        set_source_files_properties(mac/menu.m PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
        target_link_libraries(${target} PRIVATE "-framework Cocoa")
    endif()
    target_include_directories(${target} PRIVATE src ${ROOT}/src/common ${ROOT}/engine/include ${ROOT}/engine/host
        ${ROOT}/engine/pc)
    target_compile_definitions(${target} PRIVATE ${W2_FLAGS} W2_VERSION="${W2_VERSION}")
    target_compile_options(${target} PRIVATE ${W2_WARN})
    if(TARGET SDL2::SDL2main)
        target_link_libraries(${target} PRIVATE SDL2::SDL2main)
    endif()
    target_link_libraries(${target} PRIVATE SDL2::SDL2-static)
    set_target_properties(${target} PROPERTIES OUTPUT_NAME "${name}")
    if(APPLE)
        set(W2_APP_NAME "${name}")
        set(W2_APP_ID "${id}")
        configure_file(mac/Info.plist.in ${CMAKE_CURRENT_BINARY_DIR}/${target}.plist @ONLY)
        set_target_properties(${target} PROPERTIES
            MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_BINARY_DIR}/${target}.plist
            RESOURCE mac/frank-war2.icns)
        target_sources(${target} PRIVATE mac/frank-war2.icns)
    endif()
endfunction()

w2_app(frank-war2-psx "FRANK War2 PSX" src/psx.c w2psx tech.rh1.frank-war2.psx)
w2_app(frank-war2-pc "FRANK War2 PC" src/pc.c w2pc tech.rh1.frank-war2.pc)

# ---- the developer's front end (engine/front/main.c) as a test: headless
# flows with saves and loads (W2_FRONT_FLOW, W2_FRONT_INPUT, W2_FRONT_SAVE);
# not in the packages ----
if(WIN32)
    add_executable(w2-front-test ${ROOT}/engine/front/main.c win/w2sections.c $<TARGET_OBJECTS:w2psx_rest>)
    add_dependencies(w2-front-test w2psx_state_w2)
    target_link_libraries(w2-front-test PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/libw2psx_state_w2.a)
    target_link_options(w2-front-test PRIVATE -static -static-libgcc)
    target_compile_options(w2-front-test PRIVATE -include ${CMAKE_CURRENT_LIST_DIR}/win/compat.h)
else()
    add_executable(w2-front-test ${ROOT}/engine/front/main.c $<TARGET_OBJECTS:w2psx_state> $<TARGET_OBJECTS:w2psx_rest>)
endif()
target_include_directories(w2-front-test PRIVATE ${ROOT}/engine/include ${ROOT}/engine/host)
target_compile_definitions(w2-front-test PRIVATE ${W2_FLAGS})
if(TARGET SDL2::SDL2main)
    target_link_libraries(w2-front-test PRIVATE SDL2::SDL2main)
endif()
target_link_libraries(w2-front-test PRIVATE SDL2::SDL2-static)
set_target_properties(w2-front-test PROPERTIES EXCLUDE_FROM_ALL ON)
