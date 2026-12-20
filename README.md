# ERA for Heroes of Might and Magic III Complete

This downstream branch extends the English Complete 4.0
[source export](https://github.com/sushi-shi/homm3-decomp/tree/3fbb5f07eadb54716f4a90aa39139401fc3ee4aa)
with a typed, single-player mod interface. Read the [Luau build and mod guide](era/README.md)
and [port inventory](era/ports.tsv) for current coverage. The distribution
provides no game assets. Keep the original installation and saves separate.

| Start here | What's inside |
| --- | --- |
| [Game](src/Game) | Adventure map, combat, AI, campaigns, menus and networking |
| [Map editor](src/Editor) | Editor tools, shared object types and the [random map generator](src/Editor/rmg.cpp) |
| [Campaign editor](src/CampaignEditor) | Campaigns, scenarios and carryover settings |
| [Resource manager](src/ResourceManager) | Archives, sprites, bitmaps, text and sound |
| [Headers](include) and [libraries](vendor) | Interfaces, SDK headers, Victor and zlib |

## Build

On Linux with [Nix](https://nixos.org/download), in a clone of this
branch:

```sh
nix run .
```

This builds the game into `build/src/Game/H3ERA.EXE`. The first run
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

Copy `H3ERA.EXE` and the [runtime and selected scripts](era/README.md) to
a separate test installation. Keep `HEROES3.EXE` intact. Start
`H3ERA.EXE` from that folder (on Linux, `wine H3ERA.EXE`). It uses the
installation's data files and the DLLs beside them: `binkw32.dll` and
`smackw32.dll` for video, `mss32.dll` for sound and music, and
`IFC20.dll` for force feedback.

The source build retains the original disc check.
Without one it starts, says so at the main menu, and does not offer new
single-player games, campaigns, the tutorial, hot seat or hosting. The
GOG executable has that check removed.

## Change the game

Edit the source and run the same `nix run` command again; only what
changed is recompiled. `nix develop` opens a shell with the compilers,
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

### Upstream projects

Use CMake for the ERA game. The Visual Studio projects describe the base
source export. Its [original build instructions](https://github.com/sushi-shi/homm3-decomp/blob/3fbb5f07eadb54716f4a90aa39139401fc3ee4aa/README.md)
cover the matching build and editors.

## Branches

[**Source**](https://github.com/sushi-shi/homm3-decomp/tree/source-complete-4.0) is for reading, building and modifying the game.
[Decomp](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0) contains the evidence, matching tools and development history.

```text
              decomp ----+---- SoD 3.1 (Chinese)
                 |       +---- Loki 1.0 (Linux editor)
                 v
              source
                 |
     +-------+---+---+-------+
     |       |       |       |
     v       v       v       v
    ERA*   HotA*    HD*    port*
                             |
                         +---+---+
                         |       |
                         v       v
                        ERA*   HotA*
```

\* Planned directions.

<details><summary>Other decompilations</summary>

- [Simplified Chinese Shadow of Death 3.1](https://github.com/sushi-shi/homm3-decomp/tree/decomp-sod-chs-3.1) preserves the July 2000 Windows game and its localization.
- [Loki 1.0](https://github.com/sushi-shi/homm3-decomp/tree/decomp-loki-1.0) covers the Linux map editor built with GCC 2.95.2.

</details>
