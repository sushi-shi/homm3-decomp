# Heroes of Might and Magic III Complete

Heroes of Might and Magic III is a turn-based strategy game by New World
Computing from 1999. This is the C++ source of its Complete edition, which
includes the add-ons Armageddon's Blade and The Shadow of Death, and of its map
editor and campaign editor. It was reconstructed from the released Windows
programs of version 4.0, the English ones that GOG sells.

Built with the original compiler, the game is
[identical to the original](docs/exact-build.md), byte for byte. The evidence
for the source is on the
[reconstruction's branch](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0).

**To play the game on Windows, Linux, the Mac or in the browser, use
[`new-world`](https://github.com/sushi-shi/homm3-decomp/tree/new-world).**

You need your own copy of the game for the maps, graphics and sound.

This branch is generated. To change something, see
[Contributing](#contributing).

## Branches

```text
decomp-complete-4.0 - - + - -> decomp-sod-chs-3.1
    |                   :
    | export            + - -> decomp-loki-1.0
    v
source-complete-4.0 (you are here)
    |
    | merge
    v
engine-complete-4.0
    |
    | merge
    v
new-world
```

An **export** generates the whole branch from the one above it, so nobody edits
it by hand. A **merge** brings the new commits over. A dashed arrow shows where a
branch began; nothing is carried along it any more.

| Branch | Contents |
| --- | --- |
| [`decomp-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0) | The reconstruction of Complete 4.0, the English version that GOG sells, with its evidence and tools. The game is identical to the original. |
| `source-complete-4.0` | The same source without the tools. It still builds the identical game. It is the repository's default branch. |
| [`engine-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/engine-complete-4.0) | Small C++ improvements and optional bug fixes. The game plays the same, and saves and maps stay compatible. |
| [`new-world`](https://github.com/sushi-shi/homm3-decomp/tree/new-world) | Large refactors and the port to Windows, Linux, the Mac and the browser |
| [`decomp-sod-chs-3.1`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-sod-chs-3.1) | The reconstruction of Shadow of Death 3.1, the Simplified Chinese version from July 2000. It helped to find the source of Complete. The work on it has ended. |
| [`decomp-loki-1.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-loki-1.0) | The reconstruction of the map editor in Loki's Linux version. It is identical to the original. |

A change starts on the branch that owns it and follows the solid arrows from there.
[How changes move between branches](https://github.com/sushi-shi/homm3-decomp/blob/decomp-complete-4.0/docs/tooling/ripple.md)

## Reading the source

| Folder | Contents |
| --- | --- |
| [src/Game](src/Game) | The game: adventure map, towns, combat, computer players, campaigns, network play |
| [src/Editor](src/Editor) | The map editor and the [random map generator](src/Editor/rmg.cpp) |
| [src/CampaignEditor](src/CampaignEditor) | The campaign editor |
| [src/ResourceManager](src/ResourceManager) | Archives, sprites, bitmaps, fonts and sounds |
| [include](include) | Headers |
| [vendor](vendor) | Victor, zlib and SDK headers |
| [maps](maps) | The events, quests and texts of the original maps and campaigns, as text |

- [Bugs in the original game](docs/bugs.md)
- [Dead code](docs/dead-code/README.md)
- [What came from Heroes II](docs/heroes2.md)
- [What changed since Shadow of Death](docs/versions.md)
- [Limits on map size, heroes and armies](docs/engine-limits.md)
- [File formats](docs/formats/README.md)
- [How to build the original executable](docs/exact-build.md)

## Build

On Linux with [Nix](https://nixos.org/download), in a clone of this repository:

```sh
nix run . -- /path/to/HEROES3.EXE
```

This writes `build/src/Game/HEROES3.EXE`. The first run downloads
Visual C++ 6.0, which runs under Wine. The path is your English GOG
executable, and only its icon is used. `nix run .` alone gives the game a
grey icon.

The editors are built the same way, from their executables or by name:

```sh
nix run . -- /path/to/h3maped.exe /path/to/h3ccmped.exe
nix run . -- h3maped h3ccmped
nix run . -- all
```

They are written to `build/src/Editor/h3maped.exe` and
`build/src/CampaignEditor/h3ccmped.exe`. Without your executables, their
toolbars, cursors and icons are grey too.

If Nix says that `nix-command` or `flakes` is disabled, add
`--extra-experimental-features 'nix-command flakes'` after `nix`.

## Run

Rename the `HEROES3.EXE` in your game folder, copy the built one there and
start it. On Linux, use `wine HEROES3.EXE`.

The original game asked for its CD. GOG removed that check from the
finished executable, and the build does the same. To keep the check, build
with CMake and `-DHOMM3_CHECK_GAME_DISC=ON`.

## Build without Nix

You need CMake 3.20 or newer, Ninja, Python 3 and the
[toolchain](https://github.com/sushi-shi/homm3-decomp/releases/tag/toolchain-vc6-sp3),
which is Visual C++ 6.0 SP3 with the DirectX 7 SDK. On Linux you also need
Wine with 32-bit support. `nix develop` opens a shell that has all of this, and
there you can leave out `HOMM3_MSVC_DIR`.

```sh
cmake -S . -B build -G Ninja -DHOMM3_MSVC_DIR=/path/to/VC98
cmake --build build --target Heroes3
```

On Windows, run this in a Visual C++ 6.0 command prompt with the SDK on
`INCLUDE` and `LIB`, and leave out `HOMM3_MSVC_DIR`.

| Option | Meaning |
| --- | --- |
| `--target MapEditor`, `--target CampaignEditor` | Build an editor. Without `--target`, everything is built. |
| `-DHOMM3_GAME_EXE=...`, `-DHOMM3_H3MAPED_EXE=...`, `-DHOMM3_H3CCMPED_EXE=...` | Take the icons and other pictures from your executables. |
| `-DHOMM3_MSVC_OVERLAYS=...` | The unpacked `homm3-mfc42-sp3.tar.xz` from the toolchain page. The editors need it on Linux. |

### Visual Studio

Write the picture files first. A program without a path gets grey ones:

```sh
python3 tools/retail_inputs.py --game /path/to/HEROES3.EXE --h3maped --h3ccmped
```

In Visual C++ 6.0, open [src/Heroes3.dsw](src/Heroes3.dsw) and choose
`Win32 Release`. The editors build only with CMake. The game still has its CD
check, which this removes:

```sh
python3 tools/gog_patch.py src/Game/Release/HEROES3.EXE
```

A current Visual Studio can open [src/Heroes3.sln](src/Heroes3.sln) for
reading, but its compiler does not accept this code yet. The
[conversion notes](src/Heroes3.upgrade.md) list what is in the way.

## Contributing

Changes made here are overwritten by the next export. Choose the branch
that fits:

| Branch | What to send there |
| --- | --- |
| [`decomp-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0) | Corrections to this source, its comments and these pages |
| [`engine-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/engine-complete-4.0) | Small C++ improvements and optional bug fixes. The game plays the same, and saves and maps stay compatible. |
| [`new-world`](https://github.com/sushi-shi/homm3-decomp/tree/new-world) | Large refactors and the port to Windows, Linux, the Mac and the browser |
