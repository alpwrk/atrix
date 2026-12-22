// SPDX-License-Identifier: GPL-3.0-or-later
#include "rain.h"

#include <stdint.h>
#include <stdlib.h>

struct Column {
    int timer, period;
    bool writing;
};

// A writer leaves a trail. A later eraser follows it down the same column.
struct Drop {
    int lane, row;
    bool writing, white;
};

static int between(int low, int high)
{
    return low + rand() % (high - low + 1);
}

static wchar_t pick(const struct Charset *set)
{
    size_t index = (size_t)rand();
    if (set->total > RAND_MAX)
        index = index * (RAND_MAX + 1u) + (size_t)rand();
    return charset_at(set, index % set->total);
}

static bool bold(enum Bold mode, bool white)
{
    return mode == ALL_BOLD || (mode == MIXED && (white || rand() % 2));
}

void rain_free(struct Rain *rain)
{
    free(rain->columns);
    free(rain->cells);
    free(rain->drops);
    *rain = (struct Rain){0};
}

bool rain_init(struct Rain *rain, int rows, int width, bool single_wave)
{
    if (rows <= 0 || width <= 0)
        return false;
    // Give each stream two terminal cells, including for double-width glyphs.
    int lanes = width / 2 + width % 2;
    *rain = (struct Rain){
        .rows = rows, .width = width, .lanes = lanes, .pending = lanes, .phase = 5
    };
    rain->columns = calloc((size_t)lanes, sizeof *rain->columns);
    rain->cells = calloc((size_t)lanes * (size_t)rows, sizeof *rain->cells);
    if (!rain->columns || !rain->cells) {
        rain_free(rain);
        return false;
    }
    for (int x = 0; x < lanes; ++x) {
        struct Column *col = &rain->columns[x];
        col->timer = between(1, rows);
        col->period = between(1, 3);
        if (single_wave)
            col->timer = col->timer * 3 / 5;
    }
    return true;
}

static bool spawn(struct Rain *rain, int lane, const struct Options *options)
{
    if (rain->count == rain->capacity) {
        size_t next = rain->capacity ? rain->capacity * 2 : (size_t)rain->lanes;
        if (next > SIZE_MAX / sizeof *rain->drops)
            return false;
        struct Drop *drops = realloc(rain->drops, next * sizeof *drops);
        if (!drops)
            return false;
        rain->drops = drops;
        rain->capacity = next;
    }

    struct Column *col = &rain->columns[lane];
    col->writing = !col->writing;
    int period = options->asynchronous ? col->period : 1;
    if (col->writing) {
        int longest = rain->rows > 6 ? rain->rows - 3 : 3;
        col->timer = between(3 * period, longest * period);
        if (options->single_wave)
            col->timer = col->timer * 4 / 5;
    } else if (options->single_wave) {
        // No more spawns in this column, even if other columns haven't started.
        col->timer = -1;
        --rain->pending;
    } else {
        col->timer = between(period, rain->rows * period);
    }
    rain->drops[rain->count++] = (struct Drop){
        .lane = lane, .writing = col->writing, .white = col->writing && rand() % 3 == 0
    };
    return true;
}

static bool advance(struct Rain *rain, struct Drop *drop, const struct Options *options,
                    const struct Charset *set)
{
    if (options->asynchronous && rain->phase % rain->columns[drop->lane].period)
        return true;

    if (drop->white && drop->row > 0) {
        // Keep the previous head's glyph when it changes back to the trail color.
        struct Cell *prev = rain_cell(rain, drop->row - 1, drop->lane);
        prev->white = false;
        prev->bold = bold(options->bold, false);
        prev->dirty = true;
    }
    if (drop->row == rain->rows)
        return false;

    struct Cell *cell = rain_cell(rain, drop->row, drop->lane);
    *cell = (struct Cell){.dirty = true};
    if (drop->writing) {
        cell->glyph = pick(set);
        cell->white = drop->white;
        cell->bold = bold(options->bold, cell->white);
        cell->flashing = options->flashers && rand() % 10 == 0;
    }
    ++drop->row;
    return drop->row < rain->rows || drop->white;
}

enum Step rain_step(struct Rain *rain, const struct Options *options,
                    const struct Charset *set)
{
    for (int x = 0; x < rain->lanes; ++x) {
        struct Column *col = &rain->columns[x];
        if (col->timer == 0 && !spawn(rain, x, options))
            return RAIN_ERROR;
        if (col->timer > 0)
            --col->timer;
    }

    // Compact in place and preserve draw order where streams overlap.
    size_t kept = 0;
    for (size_t i = 0; i < rain->count; ++i) {
        struct Drop *drop = &rain->drops[i];
        if (advance(rain, drop, options, set))
            rain->drops[kept++] = *drop;
    }
    rain->count = kept;
    if (options->flashers && rain->phase % 3 == 0) {
        size_t count = (size_t)rain->rows * (size_t)rain->lanes;
        for (size_t i = 0; i < count; ++i) {
            struct Cell *cell = &rain->cells[i];
            if (cell->flashing && !cell->white) {
                cell->glyph = pick(set);
                cell->bold = bold(options->bold, false);
                cell->dirty = true;
            }
        }
    }
    rain->phase = rain->phase ? rain->phase - 1 : 5;
    return !rain->pending && !rain->count ? RAIN_DONE : RAIN_ACTIVE;
}
