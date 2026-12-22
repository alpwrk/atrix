// SPDX-License-Identifier: GPL-3.0-or-later
#include "rain.h"

#include <curses.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

enum Pair { TRAIL = 1, HEAD, STATUS };

struct Display {
    bool color, defaults;
    char message[48];
    int64_t until;
};

static volatile sig_atomic_t stopping, resized;

static void on_signal(int sig)
{
    if (sig == SIGWINCH)
        resized = 1;
    else
        stopping = 1;
}

static int64_t now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static void palette(const struct Display *display, const struct Options *options)
{
    static const short colors[] = {
        COLOR_GREEN, COLOR_RED, COLOR_BLUE, COLOR_WHITE, COLOR_YELLOW,
        COLOR_CYAN, COLOR_MAGENTA, COLOR_BLACK, -1
    };
    if (!display->color)
        return;
    short fg = colors[options->fg], bg = colors[options->bg];
    if (!display->defaults) {
        if (fg == -1)
            fg = COLOR_WHITE;
        if (bg == -1)
            bg = COLOR_BLACK;
    }
    init_pair(TRAIL, fg, bg);
    init_pair(HEAD, COLOR_WHITE, bg);
    init_pair(STATUS, COLOR_BLACK, COLOR_WHITE);
    bkgdset(' ' | COLOR_PAIR(TRAIL));
}

static void render(struct Rain *rain, const struct Display *display, bool redraw)
{
    if (redraw)
        erase();
    short normal = display->color ? TRAIL : 0;
    cchar_t pair[2];
    setcchar(&pair[1], L" ", A_NORMAL, normal, NULL);
    for (int y = 0; y < rain->rows; ++y) {
        for (int x = 0; x < rain->lanes; ++x) {
            struct Cell *cell = rain_cell(rain, y, x);
            // Restore the top row under transient status messages.
            if (!cell->dirty && !redraw && y != 0)
                continue;
            wchar_t text[] = {cell->glyph ? cell->glyph : L' ', L'\0'};
            attr_t attr = cell->bold ? A_BOLD : A_NORMAL;
            short color = cell->white && display->color ? HEAD : normal;
            setcchar(&pair[0], text, attr, color, NULL);
            // Write both cells without wrapping at the bottom right corner.
            mvadd_wchnstr(y, x * 2, pair, wcwidth(text[0]) == 2 ? 1 : 2);
            cell->dirty = false;
        }
    }
    if (display->until) {
        attrset(display->color ? COLOR_PAIR(STATUS) : A_REVERSE);
        mvaddnstr(0, 0, display->message, rain->width);
        attrset(A_NORMAL);
    }
    refresh();
}

static void change_speed(struct Options *options, int delta)
{
    int64_t speed = (int64_t)options->speed + delta;
    options->speed = speed > 100 ? 100 : speed < -999 ? -999 : (int)speed;
}

static void handle_key(int key, struct Options *options, struct Display *display)
{
    static const char backgrounds[] = "!@#$%^&*(";
    static const char *const bold_names[] = {"on", "all", "off"};
    char *msg = display->message;
    size_t len = sizeof display->message;
    int delta = 0;
    switch (key) {
    case 'a':
        options->asynchronous = !options->asynchronous;
        snprintf(msg, len, "Async: %s", options->asynchronous ? "on" : "off");
        break;
    case 'b':
        options->bold = (options->bold + 1) % 3;
        snprintf(msg, len, "Bold: %s", bold_names[options->bold]);
        break;
    case 'f':
        options->flashers = !options->flashers;
        snprintf(msg, len, "Flash: %s", options->flashers ? "on" : "off");
        break;
    case 'o':
        options->status_off = !options->status_off;
        snprintf(msg, len, "Status: on");
        break;
    case '-': case '_': case KEY_LEFT:  delta = -1;  break;
    case '+': case '=': case KEY_RIGHT: delta = 1;   break;
    case '[': case KEY_DOWN:            delta = -10; break;
    case ']': case KEY_UP:              delta = 10;  break;
    default: {
        const char *bg = key > 0 && key < 128 ? strchr(backgrounds, key) : NULL;
        if (key >= '1' && key <= '9') {
            options->fg = (enum Color)(key - '1');
            snprintf(msg, len, "FG: %s", color_names[options->fg]);
        } else if (bg) {
            options->bg = (enum Color)(bg - backgrounds);
            snprintf(msg, len, "BG: %s", color_names[options->bg]);
        } else {
            return;
        }
    }
    }
    if (delta) {
        change_speed(options, delta);
        snprintf(msg, len, "Speed: %d", options->speed);
    }
    display->until = options->status_off ? 0 : now_ms() + 1000;
}

static bool resize_screen(void)
{
    struct winsize size;
    resized = 0;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &size) == 0 && size.ws_row && size.ws_col &&
        is_term_resized(size.ws_row, size.ws_col))
        return resizeterm(size.ws_row, size.ws_col) == OK;
    return true;
}

static int read_key(bool ignore, int64_t deadline)
{
    // Keep signals responsive even if they arrive just before the wait.
    int64_t wait = deadline - now_ms();
    int ms = wait <= 0 ? 0 : wait > 100 ? 100 : (int)wait;
    if (ignore) {
        if (ms)
            poll(NULL, 0, ms);
        return ERR;
    }
    timeout(ms);
    return getch();
}

static bool animate(struct Rain *rain, struct Options *options, const struct Charset *set,
                    struct Display *display)
{
    int64_t next = now_ms();
    int64_t end = options->seconds ? next + (int64_t)options->seconds * 1000 : INT64_MAX;
    int key = ERR;
    while (!stopping) {
        int64_t now = now_ms();
        if (now >= end || key == 'q' || key == ' ' || key == 27 || key == 3)
            break;
        if (resized && !resize_screen())
            return false;

        bool redraw = rain->rows != LINES || rain->width != COLS;
        if (redraw) {
            rain_free(rain);
            if (!rain_init(rain, LINES, COLS, options->single_wave))
                return false;
            next = now;
        }
        if (key != ERR && key != KEY_RESIZE) {
            struct Options before = *options;
            handle_key(key, options, display);
            if (before.speed != options->speed)
                next = now;
            if (before.fg != options->fg || before.bg != options->bg) {
                palette(display, options);
                redraw = true;
            }
        }
        bool expired = display->until && now >= display->until;
        if (expired)
            display->until = 0;
        bool tick = now >= next;
        enum Step step = RAIN_ACTIVE;
        if (tick) {
            step = rain_step(rain, options, set);
            if (step == RAIN_ERROR)
                return false;
            next = now + (100LL - options->speed) * 10;
        }
        if (tick || key != ERR || expired || redraw)
            render(rain, display, redraw);
        if (step == RAIN_DONE)
            break;

        int64_t deadline = next < end ? next : end;
        if (display->until && display->until < deadline)
            deadline = display->until;
        key = read_key(options->ignore_keyboard, deadline);
    }
    return true;
}

int terminal_run(struct Options *options, const struct Charset *set)
{
    if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) {
        fputs("atrix: an interactive terminal is required\n", stderr);
        return 1;
    }
    struct sigaction action = {.sa_handler = on_signal};
    sigemptyset(&action.sa_mask);
    sigaction(SIGINT, &action, NULL);
    sigaction(SIGTERM, &action, NULL);
    sigaction(SIGHUP, &action, NULL);
    sigaction(SIGQUIT, &action, NULL);
    sigaction(SIGWINCH, &action, NULL);

    SCREEN *screen = newterm(NULL, stdout, stdin);
    if (!screen) {
        fputs("atrix: cannot initialize terminal, check TERM\n", stderr);
        return 1;
    }
    cbreak();
    noecho();
    curs_set(0);
    keypad(stdscr, TRUE);
    // Also recognize normal cursor keys when terminfo expects application mode.
    define_key("\033[A", KEY_UP);
    define_key("\033[B", KEY_DOWN);
    define_key("\033[C", KEY_RIGHT);
    define_key("\033[D", KEY_LEFT);
    typeahead(-1);
    set_escdelay(35);
    struct Display display = {0};
    display.color = has_colors() && start_color() == OK && COLORS >= 8 && COLOR_PAIRS > STATUS;
    display.defaults = display.color && use_default_colors() == OK;
    palette(&display, options);

    struct Rain rain = {0};
    bool success = animate(&rain, options, set, &display);
    rain_free(&rain);
    endwin();
    delscreen(screen);
    if (!success)
        fputs("atrix: unable to allocate or resize the animation\n", stderr);
    return success ? 0 : 1;
}
