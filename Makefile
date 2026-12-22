CC ?= cc
PKG_CONFIG ?= pkg-config
PREFIX ?= /usr/local
BINDIR ?= $(PREFIX)/bin
CFLAGS ?= -O2
WARNINGS = -std=c17 -Wall -Wextra -Wpedantic
NCURSES_CFLAGS := $(shell $(PKG_CONFIG) --cflags ncursesw)
NCURSES_LIBS := $(shell $(PKG_CONFIG) --libs ncursesw)
OBJECTS = build/main.o build/options.o build/charset.o build/rain.o build/terminal.o

.PHONY: all check install clean
all: atrix

atrix: $(OBJECTS)
	$(CC) $(LDFLAGS) -o $@ $^ $(NCURSES_LIBS) $(LDLIBS)

build:
	mkdir -p $@

build/%.o: src/%.c | build
	$(CC) $(CPPFLAGS) $(NCURSES_CFLAGS) $(CFLAGS) $(WARNINGS) -MMD -MP -c $< -o $@

build/test_%.o: tests/%.c | build
	$(CC) $(CPPFLAGS) $(NCURSES_CFLAGS) -Isrc $(CFLAGS) $(WARNINGS) -MMD -MP -c $< -o $@

build/test_core: build/test_core.o build/charset.o build/rain.o build/options.o
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

build/test_terminal: build/test_terminal.o
	$(CC) $(LDFLAGS) -o $@ $^ -lutil $(LDLIBS)

check: atrix build/test_core build/test_terminal
	LC_ALL=C.UTF-8 ./build/test_core
	LC_ALL=C.UTF-8 TERM=xterm-256color ./build/test_terminal

install: atrix
	install -Dm755 atrix "$(DESTDIR)$(BINDIR)/atrix"

clean:
	$(RM) -r build atrix

-include $(wildcard build/*.d)
