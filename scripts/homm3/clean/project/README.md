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

## Build with CMake and Ninja

Use Visual C++ 6.0 SP3 with the DirectX 7 SDK, CMake 3.20 or newer,
Ninja and Python 3. On Linux, install Wine with 32-bit support.
Supply your own English GOG Complete executables. The build extracts the
icons, cursors, bitmaps and vendor import libraries it needs.
The game still needs its installed data files and DLLs.

```sh
cmake -S . -B build -G Ninja \
  -DHOMM3_MSVC_DIR=/path/to/VC98 \
  -DHOMM3_GAME_EXE=/path/to/HEROES3.EXE
cmake --build build --target Heroes3
```

The game is written to `build/src/Game/HEROES3.EXE`. On Windows, run from
a VC6 command prompt with the SDK on `INCLUDE` and `LIB`, and omit
`HOMM3_MSVC_DIR`.

To build the editors, set `HOMM3_H3MAPED_EXE` and `HOMM3_H3CCMPED_EXE`
to your copies of `h3maped.exe` and `h3ccmped.exe` when configuring,
then run `cmake --build build`. Both require MFC 4.2 SP3.

## Visual Studio

Prepare the resource files once before opening a project. Omit the
arguments for any programs you aren't building.

```sh
python3 tools/retail_inputs.py --game HEROES3.EXE --h3maped h3maped.exe --h3ccmped h3ccmped.exe
```

- **Visual C++ 6.0** — Open [Heroes3.dsw](src/Heroes3.dsw) and select
  `Win32 Release` for the game or either editor.
- **Current Visual Studio** — Open [Heroes3.sln](src/Heroes3.sln) to
  browse the converted projects. Building with a current compiler still
  requires porting VC6-era C++ and MFC code. See the [conversion notes](src/Heroes3.upgrade.md).

## Contributing

This branch is generated from [the matching source](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0).
Submit fixes there so they survive the next export. Comments explain the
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
      ERA*     HotA*    modern port* (Rust RMG)
                         |
                         v
                       ERA + HotA*
```

\* Planned directions. The [Rust map generator](https://github.com/sushi-shi/homm3-decomp/tree/rust-hota-rmg)
is available separately today.

<details><summary>Other decompilations</summary>

- [Simplified Chinese Shadow of Death 3.1](https://github.com/sushi-shi/homm3-decomp/tree/decomp-sod-chs-3.1) preserves the July 2000 Windows game and its localization.
- [Loki 1.0](https://github.com/sushi-shi/homm3-decomp/tree/decomp-loki-1.0) covers the Linux map editor built with GCC 2.95.2.

</details>
