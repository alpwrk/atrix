// SPDX-License-Identifier: GPL-3.0-or-later
// C port of UniMatrix by William Mannard.
#include "atrix.h"

#include <locale.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    setlocale(LC_CTYPE, "");
    struct Options options;
    enum ParseResult result = parse_options(argc, argv, &options);
    if (result != RUN)
        return result == HELP ? 0 : 2;

    struct Charset set;
    if (!charset_init(&set, options.list, options.custom))
        return 2;

    srand((unsigned)time(NULL) ^ (unsigned)getpid());
    int status = terminal_run(&options, &set);
    charset_free(&set);
    return status;
}
