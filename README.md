# Heroes of Might and Magic III · New World

**`new-world` is for large-scale refactoring and cross-platform support.**
Keep the original gameplay, even when replacing a whole subsystem. The
current build still produces Windows executables with Visual C++ 6.0.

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

- [Dead code](docs/dead-code/README.md) explains what the unused routines
  and data do, which paths are unreachable and what still runs.
- [Shadow of Death and Complete](docs/versions.md) compares the rules
  and file readers, with separate notes on the Chinese edition.
- [File formats](docs/formats/README.md) follows the bytes from archives
  to sprites, maps, campaigns and saved games with 7-bit ASCII diagrams.

## Build

On Linux with [Nix](https://nixos.org/download), in a clone of this
branch:

```sh
nix run .
```

This builds the game into `build/src/Game/HEROES3.EXE`. The first run
downloads Visual C++ 6.0 from this repository's
[toolchain release](https://github.com/sushi-shi/homm3-decomp/releases/tag/toolchain-vc6-sp3) and compiles under Wine. If Nix says that
`nix-command` or `flakes` is disabled, add
`--extra-experimental-features 'nix-command flakes'` after `nix`.

The tree has none of the original pictures, so this game has a
placeholder icon. Give the build your own `HEROES3.EXE` (English GOG
Complete) and it takes the icon from there:

```sh
nix run . -- /path/to/HEROES3.EXE
```

Name the programs you want, or give their executables, in any order:

```sh
nix run . -- h3maped                         # the map editor
nix run . -- h3ccmped                        # the campaign editor
nix run . -- all                             # the game and both editors
nix run . -- /path/to/h3maped.exe            # the map editor with its own pictures
nix run . -- /path/to/HEROES3.EXE h3maped    # mixed
```

The editors are written to `build/src/Editor/h3maped.exe` and
`build/src/CampaignEditor/h3ccmped.exe`. Built by name alone, their
toolbars, cursors and icons are grey placeholders; built from your
`h3maped.exe` or `h3ccmped.exe`, they are the originals.

## Run

Keep a copy of your installed `HEROES3.EXE`, put the built one in its
place and start it there (on Linux, `wine HEROES3.EXE`). It uses the
installation's data files and the DLLs beside them: `binkw32.dll` and
`smackw32.dll` for video, `mss32.dll` for sound and music, and
`IFC20.dll` for force feedback.

The build is the game as it shipped on CD, so it looks for the disc.
Without one it starts, says so at the main menu, and does not offer new
single-player games, campaigns, the tutorial, hot seat or hosting. The
GOG executable has that check removed.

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

You need Visual C++ 6.0 SP3 with the DirectX 7 SDK (both are in one
archive of the [toolchain release](https://github.com/sushi-shi/homm3-decomp/releases/tag/toolchain-vc6-sp3)), CMake 3.20 or newer, Ninja
and Python 3. On Linux, also Wine with 32-bit support.

```sh
cmake -S . -B build -G Ninja -DHOMM3_MSVC_DIR=/path/to/VC98
cmake --build build --target Heroes3
```

The other targets are `MapEditor` and `CampaignEditor`; without
`--target` all three are built. For a program's original pictures, add
its executable when configuring: `-DHOMM3_GAME_EXE=/path/to/HEROES3.EXE`,
`-DHOMM3_H3MAPED_EXE=...`, `-DHOMM3_H3CCMPED_EXE=...`.

On Windows, run this from a VC6 command prompt with the SDK on `INCLUDE`
and `LIB`, and leave out `HOMM3_MSVC_DIR`.

The editors need MFC 4.2 SP3: on Linux, set `HOMM3_MSVC_OVERLAYS` to the
unpacked `homm3-mfc42-sp3.tar.xz` of the release.

### Visual Studio

Write the icon, cursor and bitmap files once, for the programs you want
to build. A program named without a path gets placeholders:

```sh
python3 tools/retail_inputs.py --game /path/to/HEROES3.EXE --h3maped --h3ccmped
```

- **Visual C++ 6.0**: open [Heroes3.dsw](src/Heroes3.dsw) and select
  `Win32 Release` for the game. The editor projects are in the workspace
  but build only through CMake so far.
- **Current Visual Studio**: open [Heroes3.sln](src/Heroes3.sln) to browse
  the code. Compiling it with a current compiler means porting VC6-era C++
  and MFC first; see the [conversion notes](src/Heroes3.upgrade.md).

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
| [`engine-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/engine-complete-4.0) | Small, hand-written C++ improvements, stronger types and steps toward C++17 | Preserve Complete behavior, bugs and file formats by default. Machine code may change. |
| [`new-world`](https://github.com/sushi-shi/homm3-decomp/tree/new-world) | Large-scale refactoring and cross-platform support | Preserve the original gameplay across platforms. |

```text
decomp --export--> source --merge--> engine --merge--> new-world
                                        |                  |
                                        +-- ERA*           +-- ERA*
                                        +-- HotA*          +-- HotA*
                                        +-- HD*            +-- HD*
```

An asterisk marks a planned branch. Engine can offer a narrowly scoped bug
fix behind an opt-in compile-time switch. The default build keeps the
original behavior. New World can reorganize entire subsystems while
keeping the same game rules.

<details><summary>Other decompilations</summary>

- [Simplified Chinese Shadow of Death 3.1](https://github.com/sushi-shi/homm3-decomp/tree/decomp-sod-chs-3.1) preserves the July 2000 Windows game and its localization.
- [Loki 1.0](https://github.com/sushi-shi/homm3-decomp/tree/decomp-loki-1.0) covers the Linux map editor built with GCC 2.95.2.

</details>
