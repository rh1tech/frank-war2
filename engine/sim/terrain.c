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

/* frank-war2 engine: terrain that changes during play. */
#include "terrain.h"
#include "archive.h"
#include "footprint.h"
#include "ids.h"
#include "map.h"
#include "world.h"

#define CELL_MATRIX 0x07FF /* bits 0..10 */
#define ENTRY_ROW 0x0FFF
#define ENTRY_ATTR 0xF000
#define MAX_TABLE_WORDS 850

typedef struct {
    uint16_t cols, rows; /* rows including the header row */
    uint16_t first;      /* the matrix of row 1 */
    uint16_t v[MAX_TABLE_WORDS];
} table;

static table walls, trees, rocks;

/* wall matrices relative to the first wall matrix */
#define WALL_SHAPES 18
#define DAMAGED (1 + 2 * WALL_SHAPES)  /* 37: human damaged */
#define RUBBLE (1 + 4 * WALL_SHAPES)   /* 73 */
#define ORC_WALL (1 + WALL_SHAPES)     /* 19 */
#define ORC_DAMAGED (DAMAGED + WALL_SHAPES)

static const uint16_t era_wall_entry[4] = {1006, 1030, 1018, 1247};

static int load_table(table *t, unsigned id) {
    uint8_t head[4];
    if (w2_arc_read(id, 0, head, 4) != 4) return -1;
    t->cols = (uint16_t)(head[0] | head[1] << 8), t->rows = (uint16_t)(head[2] | head[3] << 8);
    size_t words = (size_t)t->cols * t->rows;
    if (words > MAX_TABLE_WORDS) return -1;
    uint8_t raw[2 * MAX_TABLE_WORDS];
    if (w2_arc_read(id, 4, raw, 2 * words) != 2 * words) return -1;
    for (size_t i = 0; i < words; i++) t->v[i] = (uint16_t)(raw[2 * i] | raw[2 * i + 1] << 8);
    return 0;
}

int w2_terrain_load(int era) {
    unsigned id = era_wall_entry[era & 3];
    if (load_table(&walls, id) || load_table(&trees, id + 1) || load_table(&rocks, id + 2)) return -1;
    walls.first = 1;
    trees.first = (uint16_t)(walls.first + walls.rows - 1);
    rocks.first = (uint16_t)(trees.first + trees.rows - 1);
    return 0;
}

/* ---- the cell conversion ---- */

#define CV4_BLOCK 42
#define CV4_MAX_BLOCKS 200
static const uint16_t era_cv4_entry[4] = {1005, 1029, 1017, 1246};

int w2_convert_cells(int era) {
    static uint8_t cv4[CV4_BLOCK * CV4_MAX_BLOCKS];
    unsigned id = era_cv4_entry[era & 3];
    int32_t n = w2_arc_size(id);
    if (n < 0 || n > (int32_t)sizeof cv4 || w2_arc_read(id, 0, cv4, (size_t)n) != (size_t)n) return -1;
    for (int k = 0, cells = w2_map_size * w2_map_size; k < cells; k++) {
        const uint8_t *tile = cv4 + (w2_cells[k] / 16) * CV4_BLOCK + 2 * (w2_cells[k] % 16);
        w2_cells[k] = (uint16_t)(tile[0] | tile[1] << 8);
    }
    return 0;
}

static int in_map(int x, int y) { return x >= 0 && y >= 0 && x < w2_map_size && y < w2_map_size; }
static int idx(int x, int y) { return y * w2_map_size + x; }
uint16_t w2_region_at(int x, int y) { return w2_regions[idx(x, y)]; }

/* ---- regions ---- */

static int is_land_region(uint16_t v) { return (v & TER_LAND_FIRST) && v < TER_SHORE_BLOCKED; }

static void merge(int x, int y, uint16_t c) {
    for (int yy = y - 1; yy <= y + 1; yy++)
        for (int xx = x - 1; xx <= x + 1; xx++) {
            if (!in_map(xx, yy)) continue;
            uint16_t v = w2_regions[idx(xx, yy)];
            if (v == TER_SHORE_BLOCKED) {
                /* the 3 × 3 box whose top-left is this cell */
                for (int sy = yy; sy < yy + 3; sy++)
                    for (int sx = xx; sx < xx + 3; sx++)
                        if (in_map(sx, sy) && w2_regions[idx(sx, sy)] == TER_SHORE_BLOCKED) w2_regions[idx(sx, sy)] = c;
            } else if (is_land_region(v) && v != c) {
                for (int k = 0, n = w2_map_size * w2_map_size; k < n; k++)
                    if (w2_regions[k] == v) w2_regions[k] = c;
            }
        }
}

static uint16_t first_land_near(int x, int y) {
    for (int yy = y - 1; yy <= y + 1; yy++)
        for (int xx = x - 1; xx <= x + 1; xx++)
            if (in_map(xx, yy) && is_land_region(w2_regions[idx(xx, yy)])) return w2_regions[idx(xx, yy)];
    return TER_LAND_FIRST;
}

static void rubble_region(int x, int y) {
    uint16_t c = first_land_near(x, y);
    w2_regions[idx(x, y)] = c;
    merge(x, y, c);
}

/* ---- trees and rocks ---- */

/* remove the tree or rock at (x, y) from table t: update the 3 × 3 box around it */
static void clear_obstacle(const table *t, int x, int y, int is_rock, uint16_t c) {
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
            int cx = x + dx, cy = y + dy;
            if (!in_map(cx, cy)) continue;
            int k = idx(cx, cy);
            uint16_t rg = w2_regions[k];
            if (is_rock ? rg != TER_ROCK : rg != TER_TREE && rg != TER_CHOPPING) continue;
            int row = (w2_cells[k] & CELL_MATRIX) - t->first + 1;
            const uint16_t *r = &t->v[row * t->cols];
            if (r[0] & ENTRY_ATTR) continue; /* already cleared ground */
            uint16_t e = r[1 + 3 * (dy + 1) + (dx + 1)];
            w2_cells[k] = (uint16_t)(t->first + (e & ENTRY_ROW) - 1);
            if (e & ENTRY_ATTR) {
                w2_squares[k] &= (uint16_t)~SQB_UNPASSABLE;
                w2_regions[k] = c;
                merge(cx, cy, c);
            }
        }
}

void w2_chop_mark(int x, int y) { w2_regions[idx(x, y)] = TER_CHOPPING; }

void w2_chop_unmark(int x, int y) {
    if (w2_regions[idx(x, y)] == TER_CHOPPING) w2_regions[idx(x, y)] = TER_TREE;
}

void w2_fell_tree(int x, int y, uint16_t new_region) { clear_obstacle(&trees, x, y, 0, new_region); }


typedef struct {
    uint16_t start;
} tree_search;

static int reachable(int x, int y, uint16_t start) {
    for (int yy = y - 1; yy <= y + 1; yy++)
        for (int xx = x - 1; xx <= x + 1; xx++)
            if (in_map(xx, yy) && w2_regions[idx(xx, yy)] == start && !(w2_squares[idx(xx, yy)] & SQB_BLOCKS_LAND))
                return 1;
    return 0;
}

static int tree_test(void *ctx, w2_point p, int *touched) {
    uint16_t start = ((tree_search *)ctx)->start, v = w2_regions[idx(p.x, p.y)];
    if (v == start) {
        *touched = 1;
        return 0;
    }
    return v == TER_TREE && reachable(p.x, p.y, start);
}

int w2_find_tree(w2_point *at, int range) {
    tree_search s = {w2_regions[idx(at->x, at->y)]};
    return w2_find_ring(at, range, tree_test, &s);
}

void w2_demolish_terrain(int x, int y) {
    static const int8_t around[12][2] = {{1, 1}, {1, -1}, {-1, 1}, {-1, -1}, {0, 1}, {0, -1},
                                         {1, 0}, {-1, 0}, {2, 0}, {-2, 0}, {0, 2}, {0, -2}};
    uint16_t c = w2_regions[idx(x, y)];
    for (int i = 0; i < 12; i++) {
        int cx = x + around[i][0], cy = y + around[i][1];
        if (in_map(cx, cy) && w2_regions[idx(cx, cy)] == TER_ROCK) clear_obstacle(&rocks, cx, cy, 1, c);
    }
    for (int i = 0; i < 12; i++) {
        int cx = x + around[i][0], cy = y + around[i][1];
        if (!in_map(cx, cy)) continue;
        uint16_t v = w2_regions[idx(cx, cy)];
        if (v == TER_TREE || v == TER_CHOPPING) clear_obstacle(&trees, cx, cy, 0, c);
    }
    for (int i = 0; i < 8; i++) {
        int cx = x + around[i][0], cy = y + around[i][1];
        if (!in_map(cx, cy)) continue;
        for (int hit = 0; hit < 2; hit++)
            if (w2_squares[idx(cx, cy)] & (SQB_PLAYER_WALL | SQB_COMPUTER_WALL)) w2_wall_stage(cx, cy);
    }
}

/* ---- walls ---- */

static int has_wall(int x, int y) {
    return in_map(x, y) && (w2_squares[idx(x, y)] & (SQB_PLAYER_WALL | SQB_COMPUTER_WALL));
}

void w2_wall_stage(int x, int y) {
    int k = idx(x, y), m = w2_cells[k] & CELL_MATRIX;
    uint16_t next = (uint16_t)(walls.v[m * walls.cols + 1] + walls.first - 1);
    w2_cells[k] = next;
    if (next < RUBBLE) return;
    w2_squares[k] &= (uint16_t)~(SQB_COMPUTER_WALL | SQB_PLAYER_WALL | SQB_UNPASSABLE | SQB_UNBUILDABLE);
    rubble_region(x, y);
    static const int8_t sides[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (int i = 0; i < 4; i++) {
        int nx = x + sides[i][0], ny = y + sides[i][1];
        if (!has_wall(nx, ny)) continue;
        int nm = w2_cells[idx(nx, ny)] & CELL_MATRIX;
        if (nm >= 1 && nm < DAMAGED) w2_wall_stage(nx, ny);
    }
}

static void reshape(int x, int y) {
    if (!has_wall(x, y)) return;
    int m = has_wall(x, y + 1) | has_wall(x + 1, y) << 1 | has_wall(x, y - 1) << 2 | has_wall(x - 1, y) << 3;
    if (m >= 6) m++;
    if (m >= 12) m++;
    int k = idx(x, y), cur = w2_cells[k] & CELL_MATRIX;
    int human = cur < ORC_WALL || (cur >= DAMAGED && cur < ORC_DAMAGED);
    w2_cells[k] = (uint16_t)((human ? 1 : ORC_WALL) + m);
}

void w2_wall_build(int x, int y, int owner) {
    int k = idx(x, y);
    w2_cells[k] = w2_side[owner] == 1 ? ORC_WALL : 1;
    w2_squares[k] |= SQB_UNPASSABLE | SQB_LAND | SQB_UNBUILDABLE |
                     (w2_owner_type[owner] == OWNER_HUMAN ? SQB_PLAYER_WALL : SQB_COMPUTER_WALL);
    reshape(x, y - 1);
    reshape(x - 1, y);
    reshape(x, y);
    reshape(x + 1, y);
    reshape(x, y + 1);
}
