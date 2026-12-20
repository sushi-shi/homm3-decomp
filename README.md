# ERA for Heroes of Might and Magic III Complete

This downstream branch extends the English Complete 4.0
[source export](https://github.com/sushi-shi/homm3-decomp/tree/c523bb2e62d7a8f0116378fd29332e43210f03cb)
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
nix run . -- /path/to/HEROES3.EXE
```

Give it the `HEROES3.EXE` of your English GOG Complete installation. The
build takes the game's icon from it and the names of the functions the
game calls in its sound and video DLLs. The game is written to
`build/src/Game/H3ERA.EXE`.

The first run downloads Visual C++ 6.0 from this repository's
[toolchain release](https://github.com/sushi-shi/homm3-decomp/releases/tag/toolchain-vc6-sp3) and compiles under Wine. If Nix says that
`nix-command` or `flakes` is disabled, add
`--extra-experimental-features 'nix-command flakes'` after `nix`.

To build the map editor and the campaign editor as well, add their
executables. They are written to `build/src/Editor/h3maped.exe` and
`build/src/CampaignEditor/h3ccmped.exe`:

```sh
nix run . -- /path/to/HEROES3.EXE /path/to/h3maped.exe /path/to/h3ccmped.exe
```

## Run

On Nix, run `nix run .#install-era-resources` to install the optional
[ERA data and original launcher theme](era/README.md#install-the-era-resources-with-nix)
outside your game directory.

For a digital Complete installation, use the [launcher](launcher).
Select your installation and the folder containing `H3ERA.EXE`,
`EraLuau.dll` and `era.pack`. Choose a profile and press **Play**.
The game reads the [installed archives](era/README.md#launcher-profiles)
without an optical drive. Each profile has its own saves. Keep your
original `HEROES3.EXE` intact.

The installation supplies `binkw32.dll` and `smackw32.dll` for video,
`mss32.dll` for sound and music, and `IFC20.dll` for force feedback.

To start manually, copy `H3ERA.EXE` and the [runtime and selected
scripts](era/README.md) to a separate test installation and run
`H3ERA.EXE` there (on Linux, `wine H3ERA.EXE`). Manual startup retains
the original disc check. Without the disc, the main menu reports that
new single-player games, campaigns, the tutorial, hot seat and hosting
are unavailable.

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
cmake -S . -B build -G Ninja \
  -DHOMM3_MSVC_DIR=/path/to/VC98 \
  -DHOMM3_GAME_EXE=/path/to/HEROES3.EXE
cmake --build build --target Heroes3
```

On Windows, run this from a VC6 command prompt with the SDK on `INCLUDE`
and `LIB`, and leave out `HOMM3_MSVC_DIR`.

For the editors, also set `HOMM3_H3MAPED_EXE` and `HOMM3_H3CCMPED_EXE` to
your `h3maped.exe` and `h3ccmped.exe`, then run `cmake --build build`.
They need MFC 4.2 SP3: on Linux, set `HOMM3_MSVC_OVERLAYS` to the unpacked
`homm3-mfc42-sp3.tar.xz` of the release.

### Upstream projects

Use CMake for the ERA game. The Visual Studio projects describe the base
source export. Its [original build instructions](https://github.com/sushi-shi/homm3-decomp/blob/c523bb2e62d7a8f0116378fd29332e43210f03cb/README.md)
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
