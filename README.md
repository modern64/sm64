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
demos and audio work on Linux x86-64. Gameplay, saving and the Raspberry Pi
(aarch64) build are not tested yet.

> **Bring your own ROM.** This repository contains no game assets or ROM data.
> You need a legally obtained copy of Super Mario 64 (US, `.z64`).

## Repository layout

| Path                   | What it is                                                          |
| ---------------------- | ------------------------------------------------------------------- |
| `decomp/`              | The SM64 decompilation (upstream `n64decomp/sm64`, history kept). Builds the ELF that drives recompilation. |
| `lib/N64ModernRuntime` | Submodule: runtime for recompiled code (`librecomp`, `ultramodern`). |
| `lib/N64ModernRuntime/N64Recomp` | Nested submodule: the recompiler (`N64Recomp`, `RSPRecomp`). Pinned by the runtime so generated code always matches it. |
| `lib/rt64`             | Submodule: RT64 renderer.                                            |
| `sm64.us.toml`         | N64Recomp config: recompiles the decomp ELF into `RecompiledFuncs/`. |
| `aspMain.us.toml`      | RSPRecomp config: recompiles the audio microcode into `rsp/`.        |
| `install.sh`           | Generates, builds and installs the game to `~/.local/share/modern64/sm64/`. |
| `play.sh`              | Runs the installed game.                                             |
| `tools/generate.sh`    | Runs the whole generation step from your ROM.                       |
| `src/`, `include/`     | The port: SDL window/audio/input, RT64 renderer glue, game fixes.    |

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
./install.sh path/to/sm64.us.z64   # first time; later just ./install.sh
./play.sh                          # any arguments go to the game, e.g. --fullscreen
```

`install.sh` runs the steps below and installs to
`~/.local/share/modern64/sm64/` (`$XDG_DATA_HOME/modern64/sm64/` if set). That
folder is also the game's data folder: it holds the game, a copy of
`play.sh`, your ROM as the game stores it (`sm64.n64.us.z64`) and saves.
F11 or Alt+Enter toggles fullscreen.

### Building by hand

#### 1. Generate the recompiled code

```sh
tools/generate.sh path/to/sm64.us.z64
```

This checks the ROM, builds the decomp's matching ELF, builds N64Recomp and
RSPRecomp, and writes `RecompiledFuncs/` and `rsp/aspMain.cpp`. The output is
plain C/C++ that doesn't depend on the platform, so it can be generated once
on a PC and then cross-compiled (e.g. for the Raspberry Pi).

#### 2. Build the port

```sh
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++
cmake --build build
```

#### 3. Run

```sh
build/sm64 --rom path/to/sm64.us.z64   # first run: validates and stores the ROM
build/sm64                             # afterwards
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
corrects a few things (`src/game/`, `src/main/register_overlays.cpp`):

- `osMapTLB`: Goddard (the Mario head) maps its data through the TLB; the
  port copies the mapped page to its virtual address.
- `wait_for_audio_frames`: spins waiting for the sound thread, which would
  deadlock under the runtime's cooperative scheduling; replaced with a
  yielding version.
- Code sections are registered at their linked addresses (the runtime assumes
  the boot segment is contiguous, which `.engine` is not).
- Static functions aren't in the decomp ELF's symbol table, so
  `tools/mdebug_static_funcs.py` reads them from its `.mdebug` section.

## License

The decompilation in `decomp/` is under its own license; see
[`decomp/LICENSE.md`](decomp/LICENSE.md). Each submodule is under its own
license.
