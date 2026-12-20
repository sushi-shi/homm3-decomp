# Heroes of Might and Magic III Complete

Reconstructed C++ for the English Complete 4.0 game, map editor and
campaign editor. The original programs target 32-bit Windows.

| Start here | What's inside |
| --- | --- |
| [Game](src/Game) | Adventure map, combat, AI, campaigns, menus and networking |
| [Map editor](src/Editor) | Editor tools, shared object types and the [random map generator](src/Editor/rmg.cpp) |
| [Campaign editor](src/CampaignEditor) | Campaigns, scenarios and carryover settings |
| [Resource manager](src/ResourceManager) | Archives, sprites, bitmaps, text and sound |
| [Headers](include) and [libraries](vendor) | Interfaces, SDK headers, Victor and zlib |

## Build on Linux in one step

With [Nix](https://nixos.org/download) installed, run this in the source
tree with your own English GOG Complete `HEROES3.EXE`:

```sh
nix run . -- /path/to/HEROES3.EXE
```

It downloads Visual C++ 6.0 SP3 with the DirectX 7 SDK from this
repository's [`toolchain-vc6-sp3` release](https://github.com/sushi-shi/homm3-decomp/releases/tag/toolchain-vc6-sp3),
the compilers the original build used for the Victor and zlib libraries,
Wine, CMake and Ninja, and writes the game to `build/src/Game/HEROES3.EXE`.

Add your `h3maped.exe` and `h3ccmped.exe` to build the map editor and the
campaign editor too, with MFC 4.2 SP3 from the same release. They are
written to `build/src/Editor/h3maped.exe` and
`build/src/CampaignEditor/h3ccmped.exe`:

```sh
nix run . -- /path/to/HEROES3.EXE /path/to/h3maped.exe /path/to/h3ccmped.exe
```

`nix run .#exact -- /path/to/HEROES3.EXE` builds the game the way the
original build did ([below](#the-original-game-byte-for-byte)) into
`build/exact/` and prints the SHA-256 of its `HEROES3.EXE`. `nix develop`
opens a shell with the same tools, and the variables below set to the
downloaded toolchains, for working on the code.

## Run the game

Copy the built `HEROES3.EXE` over the one in an installed copy of the
game. It loads the game's data files from there and four DLLs that ship
with the game: `binkw32.dll` and `smackw32.dll` for video, `mss32.dll`
(Miles Sound System, with its codec plug-ins) for sound and music, and
`IFC20.dll` for force feedback. Everything else it needs is part of
Windows or Wine: DirectDraw, DirectPlay, WinMM and Winsock.

## Build with CMake and Ninja

Without Nix you need Visual C++ 6.0 SP3 with the DirectX 7 SDK, CMake
3.20 or newer, Ninja and Python 3. The release above has the compiler
and the SDK in one archive. On Linux, install Wine with 32-bit support.
Supply your own English GOG Complete executables: the build extracts the
icons, cursors, bitmaps and vendor import libraries it needs from them.

```sh
cmake -S . -B build -G Ninja \
  -DHOMM3_MSVC_DIR=/path/to/VC98 \
  -DHOMM3_GAME_EXE=/path/to/HEROES3.EXE
cmake --build build --target Heroes3
```

On Windows, run from a VC6 command prompt with the SDK on `INCLUDE` and
`LIB`, and omit `HOMM3_MSVC_DIR`.

To build the editors, set `HOMM3_H3MAPED_EXE` and `HOMM3_H3CCMPED_EXE`
to your copies of `h3maped.exe` and `h3ccmped.exe` when configuring,
then run `cmake --build build`. Both require MFC 4.2 SP3: on Linux, set
`HOMM3_MSVC_OVERLAYS` to the unpacked `homm3-mfc42-sp3.tar.xz` of the
release, whose headers and library come ahead of the toolchain's MFC.

The original build compiled the Victor image library with Visual C++ 5.0
SP3 and zlib with Visual C++ 6.0 RTM. Point `HOMM3_MSVC5_DIR` and
`HOMM3_MSVC6_RTM_DIR` at those compilers' `VC` or `VC98` directories to
use them (Linux only); otherwise Visual C++ 6.0 SP3 builds both. The
release's `homm3-toolchain-vc6-rtm.tar.xz` holds only the RTM compiler's
`bin/`: put the SP3 toolchain's `include/`, `lib/`, `lib-rtm/` and `mfc/`
beside it.

### The original game, byte for byte

On Linux, `HOMM3_REPRODUCIBLE=ON` compiles the game, Victor and zlib as
the original build did: every source under its original path in
`C:\Dev\Heroes 3 Exp 2` at a fixed time, in a private Wine prefix inside
the build directory, and links at the original link time against Visual
C++ 6.0 SP3's `MSVCRT.DLL` (6.00.8397, in the release), which decides the
order of the imports. It needs libfaketime and both older compilers.
It also compiles copies of the files listed in `cmake/line-numbers.tsv`,
each with a `#line` directive near the top, which numbers the file's lines
as the decomp branch, with its annotations and notes, numbers them. Visual
C++ 6.0 stores a line number below 128 in one byte and a larger one in
three, and the size of those records decides the order of some functions
in an object.

```sh
cmake -S . -B build -G Ninja -DHOMM3_REPRODUCIBLE=ON \
  -DHOMM3_MSVC_DIR=/path/to/VC98 \
  -DHOMM3_MSVC5_DIR=/path/to/VC5/VC \
  -DHOMM3_MSVC6_RTM_DIR=/path/to/VC6-RTM/VC98 \
  -DHOMM3_MSVCRT=/path/to/MSVCRT.DLL \
  -DHOMM3_FAKETIME_LIB=/path/to/libfaketime.so.1 \
  -DHOMM3_GAME_EXE=/path/to/HEROES3.EXE
cmake --build build --target Heroes3
```

The result is the image the original linker wrote, byte for byte:
SHA-256 `be59a0885795071b482ed02400a699497781d9ee684865ccde193d4f1447fc27`,
which `nix run .#exact` prints. The GOG executable differs from that image
in 461 bytes changed after linking: the copy-protection header, the CD
check, the import table and a few header fields. The decomp branch applies
those edits too and [compares the result with the GOG file](https://github.com/sushi-shi/homm3-decomp/blob/decomp-complete-4.0/docs/tooling/clean-source.md#building-the-tree).

## Visual Studio

Prepare the resource files once before opening a project. Omit the
arguments for any programs you aren't building.

```sh
python3 tools/retail_inputs.py --game HEROES3.EXE --h3maped h3maped.exe --h3ccmped h3ccmped.exe
```

- **Visual C++ 6.0** — Open [Heroes3.dsw](src/Heroes3.dsw) and select
  `Win32 Release` for the game. The editor projects are in the workspace
  too, but they have not been built in the IDE: `Army.cpp` and
  `ObjectType.cpp` must read the `RawStream.h` of the editor they are
  built for, which only the CMake build arranges so far.
- **Current Visual Studio** — Open [Heroes3.sln](src/Heroes3.sln) to
  browse the converted projects. Building with a current compiler still
  requires porting VC6-era C++ and MFC code. See the [conversion notes](src/Heroes3.upgrade.md).

## Contributing

This branch is generated from [the matching source](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0).
Submit fixes there so they survive the next export: a pull request opened
from this page targets this branch, so choose `decomp-complete-4.0` as
its base. Comments explain the
game's rules and data structures. `Retail bug:` marks behavior preserved
from the original game.

## Branches

[**Source**](https://github.com/sushi-shi/homm3-decomp/tree/source-complete-4.0) is for reading, building and modifying the game.
[Decomp](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0) contains the evidence, matching tools and development history.

```text
             decomp ----+---- SoD 3.1 (Chinese)
                |       +---- Loki 1.0 (Linux editor)
                v
             source
                |
       +--------+--------+
       |        |        |
       v        v        v
      ERA*     HotA*    port*
                         |
                     +---+---+
                     |       |
                     v       v
                    ERA*    HotA*
```

\* Planned directions.

<details><summary>Other decompilations</summary>

- [Simplified Chinese Shadow of Death 3.1](https://github.com/sushi-shi/homm3-decomp/tree/decomp-sod-chs-3.1) preserves the July 2000 Windows game and its localization.
- [Loki 1.0](https://github.com/sushi-shi/homm3-decomp/tree/decomp-loki-1.0) covers the Linux map editor built with GCC 2.95.2.

</details>

## Thanks

Names come first from the game's own releases with symbols (Dreamcast,
Linux, Mac). Where those are silent, about 130 names (key codes, creature
flags, combat actions, magic terrains and dialog types) follow
[NH3API](https://github.com/void2012/NH3API).
