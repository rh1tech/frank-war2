/*
 * FRANK War2 — Warcraft II, reimplemented: RP2350 boards, macOS, Windows
 * https://github.com/rh1tech/frank-war2
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>, https://rh1.tech
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

/*
 * Windows: the bounds of the simulation's state, which a saved game is
 * (engine/common/savegame.c), as the board's linker script gives them. The
 * state's objects have their .data renamed .data$w2b and their .bss .data$w2d
 * (CMakeLists.txt, objcopy); the linker puts .data$* in .data in name order,
 * so these markers bracket them.
 */
__attribute__((section(".data$w2a"), used)) char __w2sim_data_start__[1] = {1};
__attribute__((section(".data$w2c"), used)) char __w2sim_data_end__[1] = {1};
__attribute__((section(".data$w2cc"), used)) char __w2sim_bss_start__[1] = {1};
__attribute__((section(".data$w2e"), used)) char __w2sim_bss_end__[1] = {1};
