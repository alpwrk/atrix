# atrix

Unicode rain for your terminal, written in C17 with ncurses. By default, green
half-width katakana, digits and symbols fall in columns against your terminal's
background. Change the speed, colors and effects while it runs, or play a single
wave when you open a shell.

```sh
atrix -af -c cyan -s 94
```

Press **q**, **Esc**, **Space** or **Ctrl+C** to quit. Run `atrix --help` for
all 14 options and their long forms.

## Install

### Arch Linux

Install [atrix from the AUR](https://aur.archlinux.org/packages/atrix) with
your preferred helper, or review and build the package directly.

```sh
git clone https://aur.archlinux.org/atrix.git atrix-aur
cd atrix-aur
less PKGBUILD
makepkg -si
```

### Build from source

You'll need a C17 compiler, Make, pkg-config and the development files for
`ncursesw`. On Arch Linux, install `base-devel` and `ncurses`. On Debian or
Ubuntu, install `build-essential`, `pkg-config` and `libncurses-dev`.

```sh
git clone https://github.com/alpwrk/atrix.git
cd atrix
make
./atrix
```

To install for your user, run `make install PREFIX="$HOME/.local"` and make
sure `~/.local/bin` is on your `PATH`. The default `make install` target is
`/usr/local/bin/atrix`.

## Examples

```sh
# Use your own characters in bold white on blue
atrix -b -u 'atrix雨' -c white -g blue

# Add dollar signs to the default mix
atrix -l mu -u '$'

# Use classic ASCII on a text console
atrix -n -s 96 -l o

# Play one wave and leave typed input for the shell
atrix -wi -s 98

# Run for ten seconds
atrix -t 10
```

## Keyboard controls

| Key | Action |
| --- | --- |
| `←` / `→` or `-` / `+` | Decrease or increase speed by 1 |
| `↓` / `↑` or `[` / `]` | Decrease or increase speed by 10 |
| `a` | Toggle independent column speeds |
| `b` | Cycle between mixed, all bold and no bold |
| `f` | Toggle characters that change in place |
| `o` | Show or hide status messages |
| `123456789` | Set the foreground color |
| `!@#$%^&*(` | Set the background color in the same order |

The keys map to `green`, `red`, `blue`, `white`, `yellow`, `cyan`, `magenta`,
`black` and `default`, in that order. Use the same names with `-c` and `-g`.

The default speed of `85` gives 150 ms per step. At `-s 0`, each step takes
one second. Negative values slow the animation further. At `-s 100`, atrix runs
without a delay and can use a full CPU core. The default `-t 0` sets no time
limit. If you combine `-t` and `-w`, atrix exits as soon as either the time
runs out or the wave finishes.

## Character sets

Combine codes with `-l`. Repeating a code gives each character in that set
more weight. For example, `-l knn` gives each digit twice the weight of each
katakana character. Use `-u` alone to replace the default set, or include
`u` in the list to mix your own characters with built-in sets.

| Code | Characters |
| --- | --- |
| `m` | Default mix, equivalent to `knnssss` |
| `o` | Classic ASCII, equivalent to `aAnS` |
| `k`, `n`, `e` | Half-width katakana, digits, emoji and symbols |
| `s`, `S` | Matrix symbols, keyboard symbols |
| `a A`, `b B`, `c C`, `g G` | Lowercase and uppercase Latin, Glagolitic, Cyrillic and Greek |
| `r R` | Lowercase and uppercase Roman numerals |
| `p P` | Klingon pIqaD for Horta or Klingon-pIqaD/Code2000, respectively |
| `u` | Custom text from `-u` |

Use a UTF-8 locale and a font that covers your chosen characters. The pIqaD
sets need separately installed fonts. Each code point must occupy one or two
terminal cells. Control characters and zero-width combining marks are rejected.

## Tests

Run `make check` to test option parsing, character sets and animation. The
suite also runs atrix in a pseudo-terminal to check keyboard input, resizing,
timing and terminal restoration. Run `make clean` to remove the local build.

## Credits and license

atrix is a C port of [UniMatrix](https://github.com/will8211/unimatrix) by
William Mannard, which was based on CMatrix by Chris Allegretta and Abishek
V. Ashok. The animation and character tables are adapted from UniMatrix.

Licensed under the [GNU General Public License](LICENSE), version 3 or later
(`GPL-3.0-or-later`).
