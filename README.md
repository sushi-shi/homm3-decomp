# Heroes of Might and Magic III · New World

**`new-world` is for large-scale refactoring and cross-platform support.**
Keep the original gameplay, even when replacing a whole subsystem.
The game and both editors currently target Win32 with Clang in C++17
mode or Visual C++ 6.0. The default game uses installed data without a CD.
The [optional fixes](docs/optional-fixes.md) share one build setting,
`HOMM3_FIX_BUGS`, which defaults to `OFF`.

[Build](#build) · [Contributing](#contributing) ·
[Compatible engine](https://github.com/sushi-shi/homm3-decomp/tree/engine-complete-4.0) ·
[Original source](https://github.com/sushi-shi/homm3-decomp/tree/source-complete-4.0) ·
[Branch map](#branches)

This tree has the code. The maps, graphics and sound come from your own
copy of the game.

| Start here | What's inside |
| --- | --- |
| [Game](src/Game) | Adventure map, combat, AI, campaigns, menus and networking |
| [Map editor](src/Editor) | Editor tools, shared object types and the [random map generator](src/Editor/rmg.cpp) |
| [Campaign editor](src/CampaignEditor) | Campaigns, scenarios and carryover settings |
| [Resource manager](src/ResourceManager) | Archives, sprites, bitmaps, text and sound |
| [Headers](include) and [libraries](vendor) | Interfaces, SDK headers, Victor and zlib |

## Reading the source

- [Engine limits](docs/engine-limits.md) traces map dimensions, IDs, movement
  costs and other constraints to their files and consumers.
- The C++17 builds check sizes, offsets and interfaces in the
  [game](tests/engine_types.cpp) and [map editor](tests/editor_types.cpp).
- [Disc checks](docs/disc.md) and [optional fixes](docs/optional-fixes.md)
  describe the two independent settings and how to test them.
- [Dead code](docs/dead-code/README.md) explains what the unused routines
  and data do, which paths are unreachable and what still runs.
- [Shadow of Death and Complete](docs/versions.md) compares the rules
  and file readers, with separate notes on the Chinese edition.
- [File formats](docs/formats/README.md) follows the bytes from archives
  to sprites, maps, campaigns and saved games with 7-bit ASCII diagrams.

## Build

On Linux with [Nix](https://nixos.org/download), run the command for
your compiler from the root of this checkout. With no arguments each
command builds the game. Add `all` for both editors too.

| Command | Compiler | Output root |
| --- | --- | --- |
| `nix run .` or `nix run .#vc6` | Visual C++ 6.0 SP3 under Wine | `build/` |
| `nix run .#cxx17` | Clang and LLD 21 targeting Win32 | `build/cxx17/` |

Both use the [pinned SDK and MFC release](https://github.com/sushi-shi/homm3-decomp/releases/tag/toolchain-vc6-sp3)
and treat compiler warnings as errors. The C++17 build uses the original
VC6 standard library, MFC and 32-bit Windows layouts. It stages compatible
headers and libraries inside its build directory. Use C++17 language
features with the library facilities available in those headers.

The Clang build checks project sources at `/W3`. The external Immersion
SDK is on the system include path. Only the unmodified zlib 1.1.3 C89
target permits old-style K&R function definitions. VC6 keeps its default
warning level. Both Nix commands enable `/WX`.

### Play on Linux

```sh
nix run .#play -- /path/to/Heroes3
```

This builds the game for 32-bit Linux over SDL3 and FFmpeg (the
[port](docs/porting.md); no network play yet) and starts it in a window
on your installed Heroes III Complete, the GOG or Steam folder with
`Data`, `Maps` and `MP3`. The folder is remembered, so later starts need
only `nix run .#play`; `HOMM3_DATA` names another. Saved games, settings
and the record of each session are in `~/.local/share/homm3`. If
something goes wrong, the newest folder in `~/.local/share/homm3/sessions`
holds the session's input, log and, after a crash, a backtrace and the
last screen; `nix run .#play -- --replay <that folder>` plays it again
([Sessions](docs/porting.md#sessions-and-recordings)).

The [port](docs/porting.md) builds the game for 32-bit Linux and for
the browser over SDL3 and FFmpeg; it has no network play yet. It switches
[languages](docs/localization.md) in the game, with packs made from your
own localized releases. A map can carry its
[texts in several languages](docs/map-texts.md).

`HOMM3_DATA=/path/to/Heroes3 nix run .#linux` configures, builds and
tests the `linux` CMake preset in `build/linux`, and the game is
`build/linux/Game/heroes3`.
`HOMM3_DATA=/path/to/Heroes3 nix run .#wasm` does the same for the
`wasm` preset in `build/wasm` with Emscripten, and tests the page in a
headless Chromium. Serve the page with `node web/serve.mjs build/wasm/Game`
and open `http://127.0.0.1:8080/heroes3.html`; it asks for your Heroes
III folder and reads the game from there. To serve the game with its
data, `tools/package_web_data.py` packages your installation next to
the page ([The browser](docs/porting.md#the-browser)).

If Nix asks for experimental features, add
`--extra-experimental-features 'nix-command flakes'` after `nix`.

```sh
nix run .#cxx17 -- all
nix run . -- h3maped h3ccmped
nix run .#cxx17 -- /path/to/HEROES3.EXE h3maped
nix run . -- /path/to/h3maped.exe /path/to/h3ccmped.exe
```

The paths below are relative to the selected output root.

| Argument | Program |
| --- | --- |
| `game` | `src/Game/HEROES3.EXE` |
| `h3maped` | `src/Editor/h3maped.exe` |
| `h3ccmped` | `src/CampaignEditor/h3ccmped.exe` |

A program named by argument gets placeholder pictures. Supply your own
English GOG Complete executable in its place for the original icon, cursors
and toolbar art. The executable supplies resources only.

## Run

Use a separate copy of the installation for development. Keep the original
executable and saves in your main installation. Copy the built program
into the development installation and start it there, for example with
`wine HEROES3.EXE`. The game uses `binkw32.dll` and `smackw32.dll` for
video, `mss32.dll` for audio and `IFC20.dll` for force feedback. The
Clang builds also use the x86 `VCRUNTIME140.dll` runtime. On Windows,
install the x86 Visual C++ Redistributable. Wine's built-in runtime works
for normal startup, a single scenario and both editors. On Wine 11.8 some
nested C++ exception handlers differ from Windows. If you have the
Microsoft x86 runtime installed in the prefix, you can select it with
`WINEDLLOVERRIDES="vcruntime140=n,b" wine HEROES3.EXE`.

A complete local installation opens the full menu without a CD. Required
archives and free space are still checked. To use the original physical CD
checks, set [`HOMM3_CHECK_GAME_DISC`](docs/disc.md) at compile time. Both
paths are implemented in the source. The build ends at the linker.

## Rebuild after a local change

You can edit a local copy and repeat the same `nix run` command. Only
changed files and their dependents recompile. For changes you plan to
share, [choose a branch](#contributing) first.

`nix develop` opens a shell with the compilers,
Wine, CMake and Ninja, with the `HOMM3_*` variables of the next section
set to the downloaded toolchains.

Comments explain the game's rules and data structures. `Retail bug:`
marks behavior preserved from the original game.

## Build without Nix

Use CMake 3.20 or newer, Ninja, Python 3 and the VC6 SP3 tree with the
DirectX 7 SDK from the [toolchain release](https://github.com/sushi-shi/homm3-decomp/releases/tag/toolchain-vc6-sp3).
The editors use the MFC 4.2 SP3 overlay from that release. In `nix develop`,
the two environment variables below are already set.

```sh
export HOMM3_MSVC_DIR=/path/to/VC98
export HOMM3_MSVC_OVERLAYS=/path/to/unpacked/homm3-mfc42-sp3

# Linux with 32-bit Wine and the original VC6 compiler
export WINEPREFIX="$PWD/build/wineprefix"
cmake -S . -B build -G Ninja -DHOMM3_WARNINGS_AS_ERRORS=ON
cmake --build build --target Heroes3

# Linux with clang-cl, lld-link and the LLVM 21 tools on PATH
cmake -S . -B build/cxx17 -G Ninja -DHOMM3_CXX17=ON -DHOMM3_WARNINGS_AS_ERRORS=ON
cmake --build build/cxx17
```

Use a separate build directory per compiler. The other targets are
`MapEditor` and `CampaignEditor`. Omit `--target` to build all programs.
For original artwork, configure with `-DHOMM3_GAME_EXE=/path/to/HEROES3.EXE`,
`-DHOMM3_H3MAPED_EXE=...` or `-DHOMM3_H3CCMPED_EXE=...`.
The C++17 build does not use Wine to compile. It needs the complete
LLVM tool set including `llvm-ar`, `llvm-lib`, `llvm-objcopy`,
`llvm-dlltool` and `llvm-rc`.

On Windows, run the VC6 commands from a VC6 command prompt with the SDK
on `INCLUDE` and `LIB`. Omit the Linux environment setup.

### Checking engine assumptions

Use a separate directory for the original C++ `assert` checks. They use
the same Win32 libraries as the default build and can stop the program
on invalid game state. The C++17 game and map editor builds always compile
the interface checks, regardless of this setting.

```sh
cmake -S . -B build/checks -G Ninja -DHOMM3_CXX17=ON -DHOMM3_ASSERTIONS=ON -DHOMM3_WARNINGS_AS_ERRORS=ON
cmake --build build/checks
```

### Visual Studio

Prepare the pictures and import libraries for the programs you need.

```sh
python3 tools/retail_inputs.py --game /path/to/HEROES3.EXE --h3maped --h3ccmped
```

- In Visual C++ 6.0, open [Heroes3.dsw](src/Heroes3.dsw) and select
  `Win32 Release` for the game. Build the editors through CMake.
- In Visual Studio 2022, [Heroes3.sln](src/Heroes3.sln) selects C++17
  for the four C++ projects in `Release|Win32`. The v143 build is
  experimental. See the [build command and SDK caveats](src/Heroes3.upgrade.md#engine-settings).

## Choosing a branch

Replacing [DirectDraw](src/Game/wingraph.cpp) with a portable renderer
belongs here. A small change that makes a C++ interface safer belongs on the
[compatible engine](https://github.com/sushi-shi/homm3-decomp/tree/engine-complete-4.0).
To verify the original executable, use the
[exact build on the generated source branch](https://github.com/sushi-shi/homm3-decomp/tree/source-complete-4.0#the-original-game-byte-for-byte).

How the build reproduces the original's paths, times and line numbers is
described [with the matching source](https://github.com/sushi-shi/homm3-decomp/blob/decomp-complete-4.0/docs/tooling/clean-source.md#building-the-tree).

## Contributing

Base large refactors and platform PRs on `new-world`. Describe the
platforms you tested and how you checked that gameplay stayed the same.
For example, after changing the event loop, check that the same battle
orders still produce the same results.

New World takes fixes and compatible refactors by merging
`engine-complete-4.0`. Put shared engine improvements there so every
downstream project can use them.

## Branches

| Branch | What goes here | Compatibility |
| --- | --- | --- |
| [`decomp-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0) | Reconstruction, evidence and matching tools | 100% identical game link. The release edits reproduce the GOG executable. |
| [`source-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/source-complete-4.0) | Read-only C++ export with matching annotations and most tooling removed | A fresh checkout must reproduce the same game link byte for byte. |
| [`engine-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/engine-complete-4.0) | Compatible C++ improvements, stronger types and C++17 support | Preserve Complete behavior, bugs and file formats by default. Machine code may change. |
| [`new-world`](https://github.com/sushi-shi/homm3-decomp/tree/new-world) | Large-scale refactoring and cross-platform support | Preserve the original gameplay across platforms. |

```text
decomp --export--> source --merge--> engine --merge--> new-world
                                        |                  |
                                        +-- ERA*           +-- ERA*
                                        +-- HotA*          +-- HotA*
                                        +-- HD*            +-- HD*
```

An asterisk marks a planned branch. Engine keeps the original behavior
by default and groups optional fixes under `HOMM3_FIX_BUGS`. New World
can reorganize entire subsystems while keeping the same game rules.

<details><summary>Other decompilations</summary>

- [Simplified Chinese Shadow of Death 3.1](https://github.com/sushi-shi/homm3-decomp/tree/decomp-sod-chs-3.1) preserves the July 2000 Windows game and its localization.
- [Loki 1.0](https://github.com/sushi-shi/homm3-decomp/tree/decomp-loki-1.0) covers the Linux map editor built with GCC 2.95.2.

</details>
