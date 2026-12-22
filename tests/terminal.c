// SPDX-License-Identifier: GPL-3.0-or-later
// Run the actual executable on a pseudo-terminal with a controlling terminal.
#undef NDEBUG
#include <assert.h>
#include <poll.h>
#include <pty.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <utmp.h>

static int master, slave;
static pid_t child;
static struct termios original;
static char output[131072];
static size_t used;
static int64_t started;

static int64_t now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static void start(char *const argv[])
{
    struct winsize size = {.ws_row = 8, .ws_col = 40};
    assert(openpty(&master, &slave, NULL, NULL, &size) == 0);
    assert(tcgetattr(slave, &original) == 0);
    used = 0;
    output[0] = '\0';
    started = now_ms();
    child = fork();
    assert(child >= 0);
    if (child == 0) {
        close(master);
        if (login_tty(slave) != 0)
            _exit(126);
        execv("./atrix", argv);
        _exit(127);
    }
}

static bool read_output(int ms)
{
    struct pollfd pfd = {.fd = master, .events = POLLIN};
    if (ms && now_ms() - started > 4000) {
        kill(child, SIGKILL);
        fprintf(stderr, "Terminal test timed out. Output: %s\n", output);
        _exit(1);
    }
    if (poll(&pfd, 1, ms) <= 0)
        return false;
    ssize_t n = read(master, output + used, sizeof output - used - 1);
    assert(n > 0);
    used += (size_t)n;
    output[used] = '\0';
    return true;
}

static void expect(size_t from, const char *s)
{
    while (!strstr(output + from, s))
        read_output(10);
}

static void press(const char *s)
{
    assert(write(master, s, strlen(s)) == (ssize_t)strlen(s));
}

static void resize(unsigned short rows, unsigned short cols)
{
    struct winsize size = {.ws_row = rows, .ws_col = cols};
    size_t from = used;
    assert(ioctl(master, TIOCSWINSZ, &size) == 0);
    expect(from, "\033[2J");
}

static void finish(int code, bool animated)
{
    int status;
    pid_t result;
    while ((result = waitpid(child, &status, WNOHANG)) == 0)
        read_output(10);
    assert(result == child);
    while (read_output(0))
        continue;
    if (!WIFEXITED(status) || WEXITSTATUS(status) != code)
        fprintf(stderr, "Unexpected child status %d. Output: %s\n", status, output);
    assert(WIFEXITED(status) && WEXITSTATUS(status) == code);
    assert((strstr(output, "\033[?1049h") != NULL) == animated);
    assert((strstr(output, "\033[?1049l") != NULL) == animated);
    struct termios after;
    assert(tcgetattr(slave, &after) == 0);
    assert(after.c_lflag == original.c_lflag && after.c_iflag == original.c_iflag);
    assert(after.c_oflag == original.c_oflag && after.c_cflag == original.c_cflag);
    assert(memcmp(after.c_cc, original.c_cc, sizeof after.c_cc) == 0);
    close(master);
    close(slave);
}

static void cli_test(void)
{
    start((char *[]){"atrix", "--help", NULL});
    finish(0, false);
    assert(strstr(output, "Usage: atrix") && strstr(output, "--single-wave"));
    char *bad[][4] = {
        {"atrix", "-s", "101"}, {"atrix", "-s", "9x"}, {"atrix", "-t", "-1"},
        {"atrix", "-l", "Z"}, {"atrix", "-l", "u"}, {"atrix", "-u", ""},
        {"atrix", "-u", "\033"}, {"atrix", "-u", "\xff"}, {"atrix", "-c", "pink"},
        {"atrix", "--unknown"}, {"atrix", "unexpected"}
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        start(bad[i]);
        finish(2, false);
        assert(strstr(output, "atrix:"));
    }
}

static void keyboard_test(void)
{
    start((char *[]){"atrix", "-s", "0", NULL});
    expect(0, "\033[2J");
    const char *keys[][2] = {
        {"a", "Async: on"}, {"b", "Bold: all"}, {"f", "Flash: on"},
        {"\033[A", "Speed: 10"}, {"3", "FG: blue"}, {"!", "BG: green"},
        {"\033OD", "Speed: 9"}, {"oo", "Status: on"}
    };
    for (size_t i = 0; i < sizeof keys / sizeof *keys; ++i) {
        size_t from = used;
        press(keys[i][0]);
        expect(from, keys[i][1]);
    }
    resize(1, 1);
    resize(13, 27);
    press("q");
    finish(0, true);

    start((char *[]){"atrix", "-s", "-100", NULL});
    expect(0, "\033[2J");
    press("\003");
    finish(0, true);
}

int main(void)
{
    cli_test();
    keyboard_test();
    start((char *[]){"atrix", "-afwn", "-u", "雨", "-s", "100", NULL});
    finish(0, true);
    assert(strstr(output, "雨"));

    start((char *[]){"atrix", "-i", "-t", "1", "-s", "-999", NULL});
    expect(0, "\033[2J");
    int input = dup(slave);
    assert(input >= 0);
    int output_fd = dup(master);
    assert(output_fd >= 0);
    press("q\n");
    resize(3, 19);
    finish(0, true);
    assert(now_ms() - started >= 950 && now_ms() - started < 2500);
    struct pollfd pfd = {.fd = input, .events = POLLIN};
    char line[2];
    assert(poll(&pfd, 1, 100) == 1 && read(input, line, 2) == 2);
    assert(!memcmp(line, "q\n", 2));
    close(input);
    close(output_fd);
    puts("CLI, keyboard, resize, timing and terminal restoration passed.");
    return 0;
}
