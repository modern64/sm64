# Modern64: Super Mario 64

A native port of Super Mario 64 for the **Modern64** mini console, a Raspberry
Pi based N64 "mini" with a frontend for playing recompiled N64 games. It also
builds as a regular desktop PC port.

The game code is statically recompiled from the N64 binary with
[N64Recomp](https://github.com/N64Recomp/N64Recomp). It runs on
[N64ModernRuntime](https://github.com/N64Recomp/N64ModernRuntime) and is
rendered with [RT64](https://github.com/rt64/rt64). Symbols and function
boundaries come from the [SM64 decompilation](https://github.com/n64decomp/sm64).

**Status:** boots and runs: intro, title screen (Mario head), attract-mode
demos and audio work on Linux x86-64, in the US, Japanese and European
versions. Gameplay, saving and the Raspberry Pi (aarch64) build are not tested
yet.

> **Bring your own ROM.** This repository contains no game assets or ROM data.
> You need a legally obtained copy of Super Mario 64: US, Japan or Europe,
> as `.z64`. Give any of them, or several.

## Repository layout

| Path                   | What it is                                                          |
| ---------------------- | ------------------------------------------------------------------- |
| `decomp/`              | The SM64 decompilation (upstream `n64decomp/sm64`, history kept). Builds the ELF that drives recompilation. |
| `lib/N64ModernRuntime` | Submodule: runtime for recompiled code (`librecomp`, `ultramodern`). |
| `lib/N64ModernRuntime/N64Recomp` | Nested submodule: the recompiler (`N64Recomp`, `RSPRecomp`). Pinned by the runtime so generated code always matches it. |
| `lib/rt64`             | Submodule: RT64 renderer.                                            |
| `sm64.<version>.toml`  | N64Recomp configs (`us`, `jp`, `eu`): recompile each version's decomp ELF into `RecompiledFuncs/<version>/`. |
| `aspMain.toml`         | RSPRecomp config: recompiles the audio microcode (the same in every version) into `rsp/`. |
| `install.sh`           | Generates, builds and installs the game to `~/.local/share/modern64/sm64/`. |
| `play.sh`              | Runs the installed game.                                             |
| `tools/generate.sh`    | Runs the whole generation step from your ROM.                       |
| `src/`, `include/`     | The port: SDL window/audio/input, RT64 renderer glue, game fixes.    |
| `src/version/`         | Built once per version: hands that version's recompiled code to the port. |

`RecompiledFuncs/` and `rsp/*.cpp` are generated from your ROM and are never
committed.

## Getting started

```sh
git clone --recursive https://github.com/modern64/sm64.git
# or, in an existing clone:
git submodule update --init --recursive
```

### Requirements

- CMake 3.20+, Ninja, and Clang (recommended) or GCC with C++20
- SDL2 development files, and a Vulkan driver
- For the generation step: a MIPS binutils toolchain (`mips64-elf-` or
  `mips-linux-gnu-`) and Python 3, as for the decomp itself (see
  [`decomp/README.md`](decomp/README.md))

### Install and play

```sh
./install.sh path/to/sm64.z64 [more ROMs]  # first time; later just ./install.sh
./play.sh                                  # any arguments go to the game, e.g. --fullscreen
./play.sh --version jp                     # play another version you've installed
```

The game is built with every version you've given `install.sh` (each ROM's
version is recognised from its checksum), so to add a version, run it again
with that ROM. It plays the last ROM given unless told otherwise with
`--version us|jp|eu`.

`install.sh` runs the steps below and installs to
`~/.local/share/modern64/sm64/` (`$XDG_DATA_HOME/modern64/sm64/` if set). That
folder is also the game's data folder: it holds the game, a copy of
`play.sh`, your ROMs as the game stores them (`sm64.n64.<version>.z64`) and
saves (one per version). F11 or Alt+Enter toggles fullscreen.

Widescreen and the framerate are set through Modern64 (`modern64 config
sm64`), which writes them to `modern64.json` in that folder before starting
the game (see `src/main/settings.cpp`). Without the file, the game plays in
4:3 at its original framerate.

### Building by hand

#### 1. Generate the recompiled code

```sh
tools/generate.sh path/to/sm64.z64 [more ROMs]
```

For each ROM, this recognises its version, builds the decomp's matching ELF
and recompiles it into `RecompiledFuncs/<version>/`; it also builds N64Recomp
and RSPRecomp and writes `rsp/aspMain.cpp`. With no ROMs, it regenerates the
versions it was given before. The output is plain C/C++ that doesn't depend on
the platform, so it can be generated once on a PC and then cross-compiled
(e.g. for the Raspberry Pi).

#### 2. Build the port

```sh
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++
cmake --build build
```

CMake builds in every version found in `RecompiledFuncs/`.

#### 3. Run

```sh
build/sm64 --rom path/to/sm64.z64   # first run: recognises, stores and plays the ROM
build/sm64                          # afterwards: plays the ROM stored last
build/sm64 --version eu             # plays another stored version (us, jp or eu)
```

The build uses the same data folder as the installed game.

Default controls: left stick / WASD to move, A (X key), B (C key), Z (Z key),
Start (Enter), L/R (Q/E), C buttons on the right stick / IJKL.

To run without a display (for testing), use gamescope's headless backend,
and `gamescopectl screenshot out.png` to capture frames:

```sh
gamescope --backend headless -W 640 -H 480 -- build/sm64
```

### Port-specific code

Most of the game runs as recompiled, unmodified. The port replaces or
corrects a few things (`src/game/`, `src/version/code.cpp`):

- `osMapTLB`: Goddard (the Mario head) maps its data through the TLB; the
  port copies the mapped page to its virtual address.
- `wait_for_audio_frames`: spins waiting for the sound thread, which would
  deadlock under the runtime's cooperative scheduling; replaced with a
  yielding version (US and Japan).
- `port_eu_init` (Europe): the audio driver is set up for 50 Hz, but the
  runtime's VI always runs at 60 Hz, so it would make 6/5 of the audio that
  plays. The port sets it up for 60 Hz, as the Shindou release of the same
  driver does.
- Code sections are registered at their linked addresses (the runtime assumes
  the boot segment is contiguous, which `.engine` is not).
- Static functions aren't in the decomp ELF's symbol table, so
  `tools/mdebug_static_funcs.py` reads them from its `.mdebug` section.
- Every version is linked into one program, but N64Recomp names functions
  after the game's symbols, which are the same in every version. So
  `tools/generate.sh` writes `RecompiledFuncs/<version>/sm64_names.h`, which
  gives each version's names a prefix (`sm64_us_...`); CMake builds each
  version's code with it. The game registers every version with the runtime,
  recognises a ROM's version by its hash, and registers only that version's
  code sections before starting.
- Widescreen (`src/game/widescreen.cpp`): RT64 widens the 3D view to the
  window, but the game only draws what a 4:3 screen shows. Hooks that
  `tools/generate.sh` adds at the start of three functions fill in the rest:
  `render_game` clears the whole window each frame (the game doesn't, as the
  skybox covers a 4:3 screen), `draw_skybox_tile_grid` draws the skybox's
  tiles out to the window's edges, and `obj_is_in_view` culls objects at the
  window's edges rather than inside them. In 4:3 they do nothing.

## License

The decompilation in `decomp/` is under its own license; see
[`decomp/LICENSE.md`](decomp/LICENSE.md). Each submodule is under its own
license.
