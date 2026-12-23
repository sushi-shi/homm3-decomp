# Heroes of Might and Magic III Complete

The C++ source of Heroes III Complete 4.0 for Windows, English version, with
its map editor and campaign editor. It was reconstructed from the released
programs. Built with the original compiler, the game is
[identical to the original](#the-original-executable), byte for byte.

You need your own copy of the game for the maps, graphics and sound.

This branch is generated. To change something, see
[Contributing](#contributing).

## Reading the source

| Folder | Contents |
| --- | --- |
| [src/Game](src/Game) | The game: adventure map, towns, combat, computer players, campaigns, network play |
| [src/Editor](src/Editor) | The map editor and the [random map generator](src/Editor/rmg.cpp) |
| [src/CampaignEditor](src/CampaignEditor) | The campaign editor |
| [src/ResourceManager](src/ResourceManager) | Archives, sprites, bitmaps, fonts and sounds |
| [include](include) | Headers |
| [vendor](vendor) | Victor, zlib and SDK headers |

- [Bugs in the original game](docs/bugs.md)
- [Dead code](docs/dead-code/README.md)
- [What came from Heroes II](docs/heroes2.md)
- [What changed since Shadow of Death](docs/versions.md)
- [Limits on map size, heroes and armies](docs/engine-limits.md)
- [File formats](docs/formats/README.md)

## Build

On Linux with [Nix](https://nixos.org/download):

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

## The original executable

```sh
nix run .#exact -- /path/to/HEROES3.EXE
```

This writes two files to `build/exact/src/Game`:

- `HEROES3.EXE` is the game as the original linker wrote it in September
  2000. Its SHA-256 is
  `be59a0885795071b482ed02400a699497781d9ee684865ccde193d4f1447fc27`.
- `HEROES3-GOG.EXE` is the same file with the 461 bytes that differ in GOG's
  release: the CD check, the import table and leftovers of the copy
  protection ([full list](cmake/gog-edits.tsv)). The build checks that it is
  identical to yours.

## Build without Nix

You need CMake 3.20 or newer, Ninja, Python 3 and the
[toolchain](https://github.com/sushi-shi/homm3-decomp/releases/tag/toolchain-vc6-sp3),
which is Visual C++ 6.0 SP3 with the DirectX 7 SDK. On Linux you also need
Wine with 32-bit support.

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

### The original executable without Nix

This works on Linux only. The compiler and linker put times and folder names
into the program, and the original build used three compiler versions. These
options repeat that:

| Option | What it is for |
| --- | --- |
| `HOMM3_REPRODUCIBLE=ON` | Uses the original folder names, line numbers and build times. |
| `HOMM3_FAKETIME_LIB` | [libfaketime](https://github.com/wolfcw/libfaketime), which makes the compiler and linker see the original date and time. Most distributions have a package for it. |
| `HOMM3_MSVC5_DIR` | [Visual C++ 5.0 SP3](https://github.com/sushi-shi/gruntz-decomp/releases/tag/toolchain-vc50-sp3-r3), which compiled the Victor library. |
| `HOMM3_MSVC6_RTM_DIR` | The first release of Visual C++ 6.0, which compiled zlib. The archive on the toolchain page has only `bin`, so copy `include`, `lib`, `lib-rtm` and `mfc` from the SP3 toolchain next to it. |
| `HOMM3_MSVCRT` | `MSVCRT.DLL` from Visual C++ 6.0 SP3, also on the toolchain page. The linker runs on it, and it decides the order of the imports. |

```sh
cmake -S . -B build/exact -G Ninja -DHOMM3_REPRODUCIBLE=ON \
  -DHOMM3_MSVC_DIR=/path/to/VC98 \
  -DHOMM3_MSVC5_DIR=/path/to/VC5/VC \
  -DHOMM3_MSVC6_RTM_DIR=/path/to/VC6-RTM/VC98 \
  -DHOMM3_MSVCRT=/path/to/MSVCRT.DLL \
  -DHOMM3_FAKETIME_LIB=/path/to/libfaketime.so.1 \
  -DHOMM3_GAME_EXE=/path/to/HEROES3.EXE
cmake --build build/exact --target Heroes3
```

## Contributing

Changes made here are overwritten by the next export. Choose the branch
that fits:

| Branch | What to send there |
| --- | --- |
| [`decomp-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0) | Corrections to this source, its comments and these pages |
| [`engine-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/engine-complete-4.0) | Small C++ improvements and optional bug fixes. The game plays the same, and saves and maps stay compatible. |
| [`new-world`](https://github.com/sushi-shi/homm3-decomp/tree/new-world) | Large refactors and ports to other systems |

Each branch is merged into the next: decomp, this one, engine, new-world.

Two older versions of the game are on branches of their own:
[Shadow of Death 3.1, Simplified Chinese](https://github.com/sushi-shi/homm3-decomp/tree/decomp-sod-chs-3.1), and
[the Linux map editor by Loki](https://github.com/sushi-shi/homm3-decomp/tree/decomp-loki-1.0).
