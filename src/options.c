// SPDX-License-Identifier: GPL-3.0-or-later
#include "atrix.h"

#include <errno.h>
#include <getopt.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Order also defines the foreground and background keyboard shortcuts.
const char *const color_names[] = {
    "green", "red", "blue", "white", "yellow", "cyan", "magenta", "black", "default"
};

static const struct option flags[] = {
    {"asynchronous",      no_argument,       NULL, 'a'},
    {"all-bold",          no_argument,       NULL, 'b'},
    {"color",             required_argument, NULL, 'c'},
    {"flashers",          no_argument,       NULL, 'f'},
    {"bg-color",          required_argument, NULL, 'g'},
    {"help",              no_argument,       NULL, 'h'},
    {"ignore-keyboard",   no_argument,       NULL, 'i'},
    {"character-list",    required_argument, NULL, 'l'},
    {"no-bold",           no_argument,       NULL, 'n'},
    {"status-off",        no_argument,       NULL, 'o'},
    {"speed",             required_argument, NULL, 's'},
    {"time",              required_argument, NULL, 't'},
    {"custom-characters", required_argument, NULL, 'u'},
    {"single-wave",       no_argument,       NULL, 'w'},
    {0}
};

static void help(void)
{
    puts("Usage: atrix [options]\n"
         "Display falling characters in the terminal.\n\n"
         "  -a, --asynchronous            Vary speed by column\n"
         "  -b, --all-bold                Make all characters bold\n"
         "  -c, --color COLOR             Foreground (green)\n"
         "  -f, --flashers                Change some characters in place\n"
         "  -g, --bg-color COLOR          Background (terminal default)\n"
         "  -h, --help                    Show this help and exit\n"
         "  -i, --ignore-keyboard         Leave keyboard input unread\n"
         "  -l, --character-list CODES    Combine sets, repeat codes for more weight\n"
         "  -n, --no-bold                 Disable bold, including with -b\n"
         "  -o, --status-off              Hide status messages\n"
         "  -s, --speed N                 Speed up to 100 (85). 0 = 1s, negative = slower\n"
         "  -t, --time SECONDS            Stop after N seconds (0 = unlimited)\n"
         "  -u, --custom-characters TEXT  Use TEXT alone or as set u with -l\n"
         "  -w, --single-wave             Exit after one wave\n\n"
         "Character sets (lowercase / uppercase)\n"
         "  a A  Latin           b B  Glagolitic        c C  Cyrillic\n"
         "  g G  Greek           r R  Roman numerals    p P  Klingon pIqaD (two fonts)\n"
         "  k    Katakana        n    Digits            e    Emoji\n"
         "  s    Matrix symbols  S    Keyboard symbols  u    Custom text\n"
         "  m    Matrix (knnssss, default)              o    Classic ASCII (aAnS)\n\n"
         "Keyboard\n"
         "  q, Esc, Space, Ctrl-C   Quit\n"
         "  -/+ or Left/Right       Change speed by 1\n"
         "  [/] or Down/Up          Change speed by 10\n"
         "  a, b, f, o              Toggle async, cycle bold, toggle flashers or status\n"
         "  123456789               Set foreground color\n"
         "  !@#$%^&*(               Set background color in the same order\n"
         "  Colors: green, red, blue, white, yellow, cyan, magenta, black, default\n\n"
         "Examples\n"
         "  atrix -n -s 96 -l o\n"
         "  atrix -c cyan -af -l mu -u '$'\n"
         "  atrix -w -s 98");
}

static bool parse_color(const char *value, enum Color *color)
{
    for (int i = GREEN; i <= DEFAULT_COLOR; ++i) {
        if (strcmp(value, color_names[i]) == 0) {
            *color = (enum Color)i;
            return true;
        }
    }
    fprintf(stderr, "atrix: unknown color '%s' (see --help)\n", value);
    return false;
}

static bool parse_number(const char *value, int min, int max, int *out)
{
    char *end;
    errno = 0;
    long n = strtol(value, &end, 10);
    if (errno || end == value || *end || n < min || n > max)
        return false;
    *out = (int)n;
    return true;
}

enum ParseResult parse_options(int argc, char **argv, struct Options *options)
{
    *options = (struct Options){ .speed = 85, .fg = GREEN, .bg = DEFAULT_COLOR };
    int flag;
    while ((flag = getopt_long(argc, argv, "abc:fg:hil:nos:t:u:w", flags, NULL)) != -1) {
        switch (flag) {
        case 'a': options->asynchronous = true; break;
        case 'b':
            if (options->bold != NO_BOLD)
                options->bold = ALL_BOLD;
            break;
        case 'c':
        case 'g':
            if (!parse_color(optarg, flag == 'c' ? &options->fg : &options->bg))
                return INVALID;
            break;
        case 'f': options->flashers = true; break;
        case 'h': help(); return HELP;
        case 'i': options->ignore_keyboard = true; break;
        case 'l': options->list = optarg; break;
        case 'n': options->bold = NO_BOLD; break;
        case 'o': options->status_off = true; break;
        case 's':
            if (!parse_number(optarg, INT_MIN, 100, &options->speed)) {
                fputs("atrix: speed must be an integer up to 100\n", stderr);
                return INVALID;
            }
            break;
        case 't':
            if (!parse_number(optarg, 0, INT_MAX, &options->seconds)) {
                fputs("atrix: time must be a non-negative integer in seconds\n", stderr);
                return INVALID;
            }
            break;
        case 'u': options->custom = optarg; break;
        case 'w': options->single_wave = true; break;
        default: return INVALID;
        }
    }
    if (optind != argc) {
        fprintf(stderr, "atrix: unexpected argument '%s' (see --help)\n", argv[optind]);
        return INVALID;
    }
    return RUN;
}
