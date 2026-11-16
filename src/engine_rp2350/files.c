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

/*
 * the engine on the board: newlib stdio on the SD card
 * (FatFs), for the host's data files (/war2/disc/MAINDAT.WAR,...) and the
 * saved games (/war2/save), plus the console on
 * stdout.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <string.h>
#include <unistd.h>

#include "ff.h"
#include "pico/stdio.h"
#include "pico/time.h"

#define FIRST_FD 3
#define FILES 8
#define NULL_FD 99 /* "/dev/null": writes vanish (the host's trace) */

static FIL files[FILES];
static bool used[FILES];

int _open(const char *fn, int oflag, ...) {
    if (!strcmp(fn, "/dev/null")) return NULL_FD;
    BYTE mode = FA_READ;
    if ((oflag & O_ACCMODE) != O_RDONLY)
        mode = FA_WRITE | ((oflag & O_ACCMODE) == O_RDWR ? FA_READ : 0) |
               (oflag & O_TRUNC ? FA_CREATE_ALWAYS : oflag & O_CREAT ? FA_OPEN_ALWAYS : FA_OPEN_EXISTING);
    for (int i = 0; i < FILES; i++) {
        if (used[i]) continue;
        if (f_open(&files[i], fn, mode) != FR_OK) {
            errno = ENOENT;
            return -1;
        }
        used[i] = true;
        return FIRST_FD + i;
    }
    errno = EMFILE;
    return -1;
}

static FIL *file(int fd) {
    int i = fd - FIRST_FD;
    return i >= 0 && i < FILES && used[i] ? &files[i] : NULL;
}

int _close(int fd) {
    FIL *f = file(fd);
    if (f) f_close(f), used[fd - FIRST_FD] = false;
    return 0;
}

int _read(int fd, char *buf, int len) {
    if (fd == 0) return stdio_get_until(buf, len, at_the_end_of_time);
    FIL *f = file(fd);
    UINT got = 0;
    if (!f || f_read(f, buf, (UINT)len, &got) != FR_OK) {
        errno = EIO;
        return -1;
    }
    return (int)got;
}

int _write(int fd, char *buf, int len) {
    if (fd == 1 || fd == 2) {
        stdio_put_string(buf, len, false, true);
        return len;
    }
    if (fd == NULL_FD) return len;
    FIL *f = file(fd);
    UINT put = 0;
    if (!f || f_write(f, buf, (UINT)len, &put) != FR_OK) {
        errno = f ? EIO : EBADF;
        return -1;
    }
    return (int)put;
}

int _unlink(const char *fn) {
    if (f_unlink(fn) != FR_OK) {
        errno = ENOENT;
        return -1;
    }
    return 0;
}

off_t _lseek(int fd, off_t off, int whence) {
    FIL *f = file(fd);
    if (!f) {
        errno = EBADF;
        return -1;
    }
    FSIZE_t at = whence == SEEK_SET ? 0 : whence == SEEK_CUR ? f_tell(f) : f_size(f);
    at += (FSIZE_t)off;
    if (f_lseek(f, at) != FR_OK) {
        errno = EINVAL;
        return -1;
    }
    return (off_t)at;
}

int _fstat(int fd, struct stat *st) {
    (void)fd;
    st->st_mode = S_IFCHR;
    return 0;
}

int _isatty(int fd) { return fd < FIRST_FD; }
