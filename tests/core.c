// SPDX-License-Identifier: GPL-3.0-or-later
#include "rain.h"

#undef NDEBUG
#include <assert.h>
#include <getopt.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void options_test(void)
{
    struct Options options;
    char *defaults[] = {"atrix", NULL};
    assert(parse_options(1, defaults, &options) == RUN);
    assert(options.speed == 85 && options.fg == GREEN && options.bg == DEFAULT_COLOR);
    assert(options.bold == MIXED && !options.list && !options.custom);

    char *args[] = {
        "atrix", "--asynchronous", "--no-bold", "--all-bold", "--flashers",
        "--color=cyan", "--bg-color", "black", "--ignore-keyboard", "--status-off",
        "--single-wave", "--time=4", "--speed", "-5", "--character-list=nu",
        "--custom-characters", "☕", NULL
    };
    optind = 0;
    assert(parse_options(sizeof args / sizeof *args - 1, args, &options) == RUN);
    assert(options.asynchronous && options.flashers && options.ignore_keyboard);
    assert(options.single_wave && options.status_off && options.bold == NO_BOLD);
    assert(options.fg == CYAN && options.bg == BLACK);
    assert(options.seconds == 4 && options.speed == -5);
    assert(!strcmp(options.list, "nu") && !strcmp(options.custom, "☕"));
}

static void same_set(const char *a, const char *b)
{
    struct Charset first, second;
    assert(charset_init(&first, a, NULL));
    assert(charset_init(&second, b, NULL));
    assert(first.total == second.total);
    for (size_t i = 0; i < first.total; ++i)
        assert(charset_at(&first, i) == charset_at(&second, i));
    charset_free(&first);
    charset_free(&second);
}

static void charset_test(void)
{
    const char codes[] = "aAbBcCegGkmnopPrRsSu";
    const size_t sizes[] = {26,26,47,47,31,31,22,25,24,56,116,10,96,21,26,21,21,10,34,2};
    struct Charset set;
    for (size_t i = 0; codes[i]; ++i) {
        char code[] = {codes[i], 0};
        assert(charset_init(&set, code, "Z雨"));
        assert(set.total == sizes[i]);
        charset_free(&set);
    }
    same_set(NULL, "knnssss");
    same_set("o", "aAnS");
    assert(charset_init(&set, NULL, "雨☕"));
    assert(set.total == 2 && charset_at(&set, 0) == L'雨' && charset_at(&set, 1) == L'☕');
    charset_free(&set);
    assert(charset_init(&set, "ununuu", "x"));
    assert(set.total == 24 && charset_at(&set, 20) == L'x' && charset_at(&set, 23) == L'x');
    charset_free(&set);
}

static void wave_test(int rows, int width, bool asynchronous, enum Bold bold)
{
    struct Charset set;
    struct Rain rain;
    struct Options options = {
        .asynchronous = asynchronous, .single_wave = true, .flashers = true, .bold = bold
    };
    assert(charset_init(&set, NULL, "雨"));
    assert(rain_init(&rain, rows, width, true));
    assert(rain.lanes == (width + 1) / 2);
    size_t size = (size_t)rows * (size_t)rain.lanes;
    // Each position must transition exactly once from empty to filled to empty.
    unsigned char *state = calloc(size, 1);
    assert(state);
    enum Step step = RAIN_ACTIVE;
    for (int frame = 0; frame < rows * 10 + 20 && step == RAIN_ACTIVE; ++frame) {
        step = rain_step(&rain, &options, &set);
        for (size_t i = 0; i < size; ++i) {
            struct Cell cell = rain.cells[i];
            if (cell.glyph) {
                assert(state[i] != 2 && cell.glyph == L'雨');
                assert(bold == MIXED || cell.bold == (bold == ALL_BOLD));
                state[i] = 1;
            } else {
                assert(!cell.white && !cell.flashing);
                if (state[i] == 1)
                    state[i] = 2;
            }
        }
    }
    assert(step == RAIN_DONE && !rain.count && !rain.pending);
    for (size_t i = 0; i < size; ++i)
        assert(state[i] == 2);
    free(state);
    rain_free(&rain);
    charset_free(&set);
}

static void continuous_test(void)
{
    struct Rain rain;
    struct Charset set;
    struct Options options = {0};
    assert(charset_init(&set, NULL, NULL));
    assert(rain_init(&rain, 25, 80, false));
    bool saw_white = false, saw_flash = false;
    for (int i = 0; i < 1000; ++i) {
        options.asynchronous = i % 31 > 15;
        options.flashers = i % 17 > 8;
        assert(rain_step(&rain, &options, &set) == RAIN_ACTIVE);
        for (int j = 0; j < rain.lanes * rain.rows; ++j) {
            const struct Cell *cell = &rain.cells[j];
            assert(!cell->white || (cell->bold && cell->glyph));
            assert(!cell->flashing || cell->glyph);
            saw_white |= cell->white;
            saw_flash |= cell->flashing;
        }
    }
    assert(saw_white && saw_flash);
    rain_free(&rain);
    charset_free(&set);
}

int main(void)
{
    assert(setlocale(LC_CTYPE, ""));
    srand(42);
    options_test();
    charset_test();
    wave_test(1, 1, false, MIXED);
    wave_test(5, 9, true, NO_BOLD);
    wave_test(24, 80, false, ALL_BOLD);
    wave_test(33, 107, true, MIXED);
    continuous_test();
    puts("Options, character sets and animation passed.");
    return 0;
}
