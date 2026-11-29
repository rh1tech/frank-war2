# FRANK War2 — Warcraft II, reimplemented: RP2350 boards, macOS, Windows
# https://github.com/rh1tech/frank-war2
#
# Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>, https://rh1.tech
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Windows (x64) from macOS or Linux with MinGW-w64 (Homebrew: brew install mingw-w64):
#   cmake -S desktop -B build-windows -DCMAKE_TOOLCHAIN_FILE=desktop/cmake/mingw-w64.cmake
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(_p x86_64-w64-mingw32)
set(CMAKE_C_COMPILER ${_p}-gcc)
set(CMAKE_CXX_COMPILER ${_p}-g++)
set(CMAKE_RC_COMPILER ${_p}-windres)
set(CMAKE_OBJCOPY ${_p}-objcopy)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
