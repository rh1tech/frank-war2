/*
 * frank-war2 — Warcraft II (PlayStation version) for the FRANK M2 (RP2350)
 * https://github.com/rh1tech/frank-war2
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>, https://rh1.tech
 *
 * This program is free software: you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the Free
 * Software Foundation, either version 3 of the License, or (at your option)
 * any later version. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
 * file for details.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

/* frank-war2 engine: the disc's archive files.
 *
 * Every.WAR/.CUD/.SUD file is one container of numbered entries; an id names
 * the archive (by its id base) and the entry. The caller supplies the file
 * access, so the same code reads host files and the board's SD card. */
#ifndef W2_ARCHIVE_H
#define W2_ARCHIVE_H

#include <stddef.h>
#include <stdint.h>

/* read `len` bytes at `offset` of `file`; returns the bytes read */
typedef size_t (*w2_read_fn)(void *file, uint32_t offset, void *dst, size_t len);

/* add an open archive; 0 on success, -1 if it is not a container or there is no room */
int w2_arc_open(void *file, w2_read_fn read);
void w2_arc_close_all(void);

/* the entry's size in bytes, or -1 when no open archive has it */
int32_t w2_arc_size(unsigned id);
/* read part of an entry; returns the bytes read (0 for a missing entry) */
size_t w2_arc_read(unsigned id, uint32_t offset, void *dst, size_t len);

#endif
