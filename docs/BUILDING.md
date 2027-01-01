# Building GunRun

The [README](../README.md#building-it) has the steps for the launcher, on Windows and on Linux. This page is about the rest.

We build everything on Windows, the Linux programs too. Only the [Mac version](#on-a-mac) is built on a Mac.

## What you need

- Python 3.12 or newer
- [llvm-mingw](https://github.com/mstorsjo/llvm-mingw/releases) 20250613, ucrt, x86_64. Unpack it next to this folder, or
  set `SLUG_LLVM` to its `bin` folder.
- SDL2 2.32, SDL3 3.4 and zlib for mingw, in a folder of their own as described below
- For Linux programs: the headers and libraries of Steam Runtime 3 "sniper" (x86-64). `SLUG_SYSROOT` says where.

## The second folder

What must not be in the repository lies in a folder named `slug-private` next to this one, or where `SLUG_PRIVATE` says:

| Folder | |
|---|---|
| `sdk/SDL2`, `sdk/SDL3`, `sdk/zlib` | the libraries: `include`, `lib` and `bin`, and for zlib `libz.a` |
| `translate/` | the program files of 3, 4 and 5, taken from your ROMs by `tools/translate/programs.py` |
| `translated/` | the games' programs as C and C++, made by `tools/translate/translate.py` |
| `patched/` | a few translated files of 3, 4 and 5 with our calls in them, made by `games345/calls.py` |
| `objects/`, `out/` | what was built. You can delete it. |
| `expected.txt` | optional: a list of checksums the finished programs are compared with |

Never put anything from there into the repository. `.gitignore` helps, but look for yourself.

## The launcher

This works with the tools above and nothing from a game:

    python tools/build_all.py launcher slug-go

It makes `GunRun.exe` and `slug-go.exe` in `slug-private/out`.

## Metal Slug 1 to 5 and X

You need your own ROMs: `FOLDER` is where `mslug.zip`, `mslug2.zip` and the others are, with `neogeo.zip`.

First the engines. The translator needs parts of them:

    python ready/objects.py neogecomp toolkit1 toolkit2 345

Metal Slug 1, 2, 2 Turbo and X (`1`, `2`, `2t` and `x`):

    python tools/translate/translate.py 1 ../slug-private/translated/1 --roms FOLDER
    python ready/objects.py 1
    python games12/build.py 1

Metal Slug 3, 4 and 5. `programs.py` takes the game's program out of your ROMs first:

    python tools/translate/programs.py FOLDER 3
    python tools/translate/translate.py 3 ../slug-private/translated/3
    python ready/objects.py 3
    python games345/build.py 3

A translator can't find every piece of code by itself, because some places are only reached while the game runs. We ran the
games for a long time and noted those places. The lists are in `tools/translate/entries`. They hold addresses and nothing
from the games. `68000-found-later.txt` has places we saw after our last translation. The programs in the download were made
without them.

Compiling all seven takes about an hour. What the translator writes is made from the game, so please don't publish it.

A few pieces of code in 2, 2 Turbo, 4 and 5 are not translated. The programs run them through a built-in 68000 emulator
(Musashi in 2, neogecomp's own in 4 and 5).

## On a Mac

All nine games and the launcher, on a Mac with Apple silicon. The programs run on macOS 12 or newer. XX needs 13.3, and
it can't be built from this repository alone ([see below](#xx-on-a-mac)). There is no CRT output there. You need Xcode's
command line tools and Python 3.12 or newer. The `python3` that comes with them is too old, so wherever this page says
`python`, use the name of the newer one, such as `python3.13`. Tell the scripts what to build for first:

    export SLUG_TARGET=mac

Download these four, and don't rename them. The first three come from their makers, and `mac_sdl.py` checks them:

- `SDL2-2.32.8.dmg` and `SDL3-3.4.22.dmg` from [SDL](https://github.com/libsdl-org/SDL/releases)
- `librashader-aarch64-macos-v0.12.0-optimized.zip` from
  [librashader](https://github.com/SnowflakePowered/librashader/releases)
- GunRun for Linux, unpacked: the shaders, borders and pictures are taken from it, and for 6 a list of addresses. Its
  `check` folder has the results the Windows version gave. Copy it to `slug-private/check`. They only fit the version
  they were made with: a change to how a game plays in Full width changes them too.

Then:

    python tools/mac_sdl.py SDL2-2.32.8.dmg SDL3-3.4.22.dmg librashader-aarch64-macos-v0.12.0-optimized.zip
    python tools/export.py parts GUNRUN-FOR-LINUX

Translate each game as above: the engines first, then `programs.py` and `translate.py`. This builds the programs:

    python tools/build_all.py 1 2 2t x 3 4 5 launcher slug-go

Metal Slug 6 has a script of its own, which also needs `cmake` and `ninja`. It gets the emulator core with git,
translates your `mslug6.zip` and compares the checksum of every piece of code with the release:

    python tools/mac_six.py FOLDER GUNRUN-FOR-LINUX

Then put the app together (without `--six` if you left 6 out, with `--xx` if you have XX) and run every game against
the Windows results:

    python tools/mac_app.py --six ../slug-private/mac-arm64/ms6/out
    python tools/mac_check.py FOLDER

6 is drawn by the graphics card, so its pictures aren't the same as the Windows ones to the last pixel: look at them
yourself. Its memory, sound and saves have to be the same.

The app is `slug-private/out/mac/GunRun.app`. Put your ROMs in a folder named `roms` beside it. If it lies in
Documents, on the Desktop or in Downloads, macOS asks once whether GunRun may read there, and again after every new
build.

If `xcrun` says it can't find an SDK, look whether `SDKROOT` is set but empty, and `unset` it.

### XX on a Mac

What is missing here are the places in the port's own folder, `metalslugxx/`, that call our code
([why](../msxx/README.md#where-it-belongs)). You would have to write them yourself. Everything else is here, and
`msxx/game.cmake` adds our code to the port's `CMakeLists.txt`.

Get the runtime and apply the patch as in [msxx/README.md](../msxx/README.md), and put your unpacked copy (the folder
with `default.xex`) into it as `Assets/58410972`. Then, with `cmake` and `ninja`, and `GUNRUN` for this repository's
folder:

    SLUG=GUNRUN SYSTEM=mac PYTHON=python3.13 bash xx/build.sh XX-OUT

XX draws with Vulkan, which a Mac only has through MoltenVK. Homebrew has it as `molten-vk`; we used 1.4.2. Copy its
`libMoltenVK.dylib` to the two files in `XX-OUT`, and add XX to the app:

    install_name_tool -id @rpath/libMoltenVK.dylib XX-OUT/libMoltenVK.dylib
    python tools/mac_app.py --six ../slug-private/mac-arm64/ms6/out --xx XX-OUT

`mac_check.py` plays XX in a window, without sound, for a minute and a half. Camera, clock, score and every object's
place have to be the same as on Windows after each of 1890 steps.

### ROMs as .neo files

`python tools/neo.py FOLDER` makes the zips GunRun needs from `.neo` files of 1 to 5 and X and puts them into `roms/`.
It compares every chip with the list in [ROMS.md](ROMS.md). `neogeo.zip` isn't in a `.neo` file, so you need that one
as well.

## Metal Slug 6 and XX

`ms6/` and `msxx/` hold our part and a patch for the project each is built from. Their README files say which version to
get and where to put it. Both also need the game's translated code, made from your own copy. For XX, a part of our
changes is missing here for now.

## Android: Metal Slug 1, 2 and X

This is experimental, and there is no download: you build it from your own ROMs. It makes the games' libraries for
64-bit ARM. The app around them comes later.

You need the Android NDK (26) and SDL 2, built for `arm64-v8a`. Put into `slug-private/sdk/android`:

- `SDL2/include/SDL2` and `SDL2/lib/libSDL2.so`
- `SDL3/include`, from SDL 3's source

Set `SLUG_TARGET=android`, and `SLUG_LLVM` to the NDK's `toolchains/llvm/prebuilt/<host>/bin`. Translate the games
without `SLUG_TARGET`, as above. Then `ready/objects.py` and `games12/build.py` make `libmslug.so`, `libmslug2.so` and
`libmslugx.so` in `slug-private/android-arm64/out`.

With `SLUG_INTERPRETED=1`, `games12/build.py 1` needs no ROMs and no translated code. The game then runs on the 68000
emulator, and Full width is the same as Widescreen.

## The same bytes again

The same sources and tools give the same programs, byte for byte. `build_all.py` says so if there is an `expected.txt`.
