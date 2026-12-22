// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef RAIN_H
#define RAIN_H

#include "atrix.h"

struct Cell {
    wchar_t glyph;
    bool bold, white, flashing, dirty;
};

struct Rain {
    int rows, width, lanes;
    struct Cell *cells;
    struct Column *columns;
    struct Drop *drops;
    size_t count, capacity;
    int pending, phase;
};

enum Step { RAIN_ACTIVE, RAIN_DONE, RAIN_ERROR };

static inline struct Cell *rain_cell(struct Rain *rain, int row, int lane)
{
    return &rain->cells[(size_t)row * (size_t)rain->lanes + (size_t)lane];
}

bool rain_init(struct Rain *rain, int rows, int width, bool single_wave);
void rain_free(struct Rain *rain);
enum Step rain_step(struct Rain *rain, const struct Options *options,
                    const struct Charset *set);

#endif
