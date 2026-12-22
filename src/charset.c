// SPDX-License-Identifier: GPL-3.0-or-later
// Character tables adapted from William Mannard's UniMatrix.
#include "atrix.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LOWER L"qwertyuiopasdfghjklzxcvbnm"
#define UPPER L"QWERTYUIOPASDFGHJKLZXCVBNM"
#define KANA L"ｦｧｨｩｪｫｬｭｮｯｰｱｲｳｴｵｶｷｸｹｺｻｼｽｾｿﾀﾁﾂﾃﾄﾅﾆﾇﾈﾉﾊﾋﾌﾍﾎﾏﾐﾑﾒﾓﾔﾕﾖﾗﾘﾙﾚﾛﾜﾝ"
#define DIGITS L"1234567890"
#define SIGNS L"-=*_+|:<>\""
#define SYMBOLS L"\140-=~!@#$%^&*()_+[]{}|\\;\\':\",./<>?\""
#define PIQAD L""

static const struct {
    char code;
    const wchar_t *letters;
} catalog[] = {
    {'a', LOWER},
    {'A', UPPER},
    {'b', L"ⰰⰱⰲⰳⰴⰼⰵⰶⰷⰸⱚⰺⰻⰽⰾⰿⱞⱀⱁⱂⱃⱄⱅⱛⱆⱇⱈⱉⱋⱌⱍⱎⱏⱜⰹⱐⱓⱑⱔⱕⱗⱘⱙⱊⱝⱒⱖ"},
    {'B', L"ⰀⰁⰂⰃⰄⰌⰅⰆⰇⰈⰪⰊⰋⰍⰎⰏⰮⰐⰑⰒⰓⰔⰕⰫⰖⰗⰘⰙⰛⰜⰝⰞⰟⰬⰉⰠⰣⰡⰤⰥⰧⰨⰩⰚⰭⰢⰦ"},
    {'c', L"абвгдежзиклмнопрстуфхцчшщъыьэюя"},
    {'C', L"АБВГДЕЖЗИКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯ"},
    {'e', L"☺☻✌♡♥❤⚘❀❃❁✼☀✌♫♪☃❄❅❆☕☂★"},
    {'g', L"αβγδεζηθικλμνξοπρστυφχψως"},
    {'G', L"ΑΒΓΔΕΖΗΘΙΚΛΜΝΞΟΠΡΣΤΥΦΧΨΩ"},
    {'k', KANA},
    {'m', KANA DIGITS DIGITS SIGNS SIGNS SIGNS SIGNS},
    {'n', DIGITS},
    {'o', LOWER UPPER DIGITS SYMBOLS},
    {'p', PIQAD},
    {'P', PIQAD L""},
    {'r', L"mcclllxxxxvvvvviiiiii"},
    {'R', L"MCCLLLXXXXVVVVVIIIIII"},
    {'s', SIGNS},
    {'S', SYMBOLS},
    {'u', NULL}
};

enum { SET_COUNT = sizeof catalog / sizeof catalog[0] };

// Repeating a code increases its weight without copying its contents.
struct Group {
    const wchar_t *letters;
    size_t length, weight;
};

void charset_free(struct Charset *set)
{
    free(set->custom);
    free(set->groups);
    *set = (struct Charset){0};
}

bool charset_init(struct Charset *set, const char *list, const char *custom)
{
    *set = (struct Charset){0};
    if (!list)
        list = custom ? "u" : "m";

    size_t repeats[SET_COUNT] = {0};
    for (const char *p = list; *p; ++p) {
        int i = 0;
        while (i < SET_COUNT && *p != catalog[i].code)
            ++i;
        if (i == SET_COUNT) {
            fprintf(stderr, "atrix: unknown character set in '%s' (see --help)\n", list);
            return false;
        }
        ++repeats[i];
    }

    set->groups = calloc(SET_COUNT, sizeof *set->groups);
    if (!set->groups)
        goto memory_error;
    size_t used = 0;
    for (int i = 0; i < SET_COUNT; ++i) {
        if (!repeats[i])
            continue;
        const wchar_t *letters = catalog[i].letters;
        if (!letters) {
            if (!custom || !*custom)
                continue;
            size_t space = strlen(custom) + 1;
            set->custom = calloc(space, sizeof *set->custom);
            if (!set->custom)
                goto memory_error;
            if (mbstowcs(set->custom, custom, space) == (size_t)-1) {
                fputs("atrix: invalid custom text for this locale, try UTF-8\n", stderr);
                goto fail;
            }
            letters = set->custom;
        }
        size_t length = wcslen(letters);
        for (size_t j = 0; j < length; ++j) {
            int width = wcwidth(letters[j]);
            if (width != 1 && width != 2) {
                fputs("atrix: use printable characters in a UTF-8 locale or -l o for ASCII\n",
                      stderr);
                goto fail;
            }
        }
        if (length > (SIZE_MAX - set->total) / repeats[i])
            goto memory_error;
        size_t weight = length * repeats[i];
        set->groups[used++] = (struct Group){letters, length, weight};
        set->total += weight;
    }
    if (set->total)
        return true;
    fputs("atrix: empty character set (use -u TEXT for set u)\n", stderr);
    goto fail;

memory_error:
    fputs("atrix: character set too large or out of memory\n", stderr);
fail:
    charset_free(set);
    return false;
}

wchar_t charset_at(const struct Charset *set, size_t index)
{
    const struct Group *group = set->groups;
    while (index >= group->weight) {
        index -= group->weight;
        ++group;
    }
    return group->letters[index % group->length];
}
