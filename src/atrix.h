// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef ATRIX_H
#define ATRIX_H

#include <stdbool.h>
#include <stddef.h>
#include <wchar.h>

enum Color {
    GREEN, RED, BLUE, WHITE, YELLOW, CYAN, MAGENTA, BLACK, DEFAULT_COLOR
};

enum Bold { MIXED, ALL_BOLD, NO_BOLD };

struct Options {
    enum Color fg, bg;
    enum Bold bold;
    int speed, seconds;
    bool asynchronous, flashers, ignore_keyboard, status_off, single_wave;
    const char *list, *custom;
};

extern const char *const color_names[];
enum ParseResult { RUN, HELP, INVALID };
enum ParseResult parse_options(int argc, char **argv, struct Options *options);

struct Charset {
    struct Group *groups;
    wchar_t *custom;
    size_t total;
};

bool charset_init(struct Charset *set, const char *list, const char *custom);
void charset_free(struct Charset *set);
wchar_t charset_at(const struct Charset *set, size_t index);

int terminal_run(struct Options *options, const struct Charset *set);

#endif
