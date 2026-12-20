# Heroes of Might and Magic III Complete

The C++ source of the English Complete 4.0 game, its map editor and its
campaign editor, reconstructed from the original programs. Compiled with
the original compiler, the game comes out byte for byte as its developers
linked it.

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

## The original game, byte for byte

```sh
nix run .#exact -- /path/to/HEROES3.EXE
```

builds the game into `build/exact/` the way the original build did, with
the icon from your executable, and prints the SHA-256 of the result:
`be59a0885795071b482ed02400a699497781d9ee684865ccde193d4f1447fc27`. That
is the executable the original linker wrote. Your GOG file differs from
it in 461 bytes that were changed after linking: the copy-protection
header, the CD check, the import table and a few header fields.

The same build by hand, on Linux only, needs libfaketime, the two older
compilers the original used for its libraries (Visual C++ 5.0 SP3 for
Victor, Visual C++ 6.0 RTM for zlib) and Visual C++ 6.0 SP3's
`MSVCRT.DLL`, all in the release. The RTM archive holds only the
compiler's `bin/`: put the SP3 toolchain's `include/`, `lib/`, `lib-rtm/`
and `mfc/` beside it.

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

How the build reproduces the original's paths, times and line numbers is
described [with the matching source](https://github.com/sushi-shi/homm3-decomp/blob/decomp-complete-4.0/docs/tooling/clean-source.md#building-the-tree).

## Random map generator in Rust

[`tools/`](tools) holds a Rust port of the game's random map generator,
with the changes Horn of the Abyss made to it. It reads the `Data`
directory of a Complete installation and writes `.h3m` maps for
Restoration of Erathia, Armageddon's Blade and Shadow of Death. It runs
without the game, Wine or Visual C++.

Build it in the development shell:

```sh
nix develop
cargo build --manifest-path tools/Cargo.toml -p homm3-rmg-cli --locked
```

The build reads the generator's tables from the C++ in `src/` with
Clang, so no number is copied by hand. Then generate a map:

```sh
tools/target/debug/homm3-rmg generate --data /path/to/Data --output map.h3m \
  --mode hotfix --seed 42 --size 72 --levels 2 --format sod --humans 2
```

`nix run .#rmg -- generate ...` builds and runs it in one step.
`--mode retail` behaves like the game's generator; where the game reads
outside the map, it stops with an error. `--mode hotfix` applies the
fixes of the C++ generator's `HOMM3_RMG_HOTFIX` build on the
[decomp branch](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0). Each run also
writes a `.rmg-replay` report that `homm3-rmg replay` repeats. The
[CLI guide](tools/homm3-rmg-cli/README.md) lists the options.

The library also has HotA 1.8.1's rules: its templates, objects,
artifacts and terrain, read from HotA's own archives. The command line
uses Complete's.

The known differences from the C++ generator, in whole maps and in
random number draws, are fixed. Agreement over the full set of recorded
C++ results is not established, and neither is play in the game. Maps
are gzip-compressed as the game's are, but the compressed bytes may
differ from the game's; comparisons use the uncompressed map.

## Contributing

This branch is generated from [the matching source](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0),
so send fixes there: when you open a pull request, choose
`decomp-complete-4.0` as its base. A change made only here is lost at the
next export.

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
