/*
 * FRANK War2 — Warcraft II for the FRANK boards (RP2350)
 * https://github.com/rh1tech/frank-war2
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>, https://rh1.tech
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

/* Windows: what engine/front (the developer's front end) takes from POSIX */
#include <direct.h>
#include <sys/stat.h>
#define mkdir(path, mode) _mkdir(path)
