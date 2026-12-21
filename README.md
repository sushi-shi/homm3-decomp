# ERA for Heroes of Might and Magic III Complete

This downstream branch extends the English Complete 4.0
[engine](https://github.com/sushi-shi/homm3-decomp/tree/2b97438e49c7a42681db7dee462e78df2cc4e6b6)
with a typed, single-player mod interface and a [Rust launcher](launcher).

**Experimental.** The inventory records which code implements each script.
The [offline replay](era/tests/reference/README.md) checks selected rules
against the original ERM runtime's recorded results. The engine suite and
[short gameplay runs](era/README.md#play-through-the-linux-launcher) cover more
interactions. Full campaigns and combinations of mods remain unverified.

All 286 ERM sources in ERA Project English 2.306 have entries in the
[port inventory](era/ports.tsv). The [mod guide](era/README.md) explains
the 252 selectable Luau modules, shared libraries and engine changes,
including known differences. Use your own Complete installation and
keep the modded saves separate.

| Start here | What's inside |
| --- | --- |
| [Game](src/Game) | Adventure map, combat, AI, campaigns, menus and networking |
| [Map editor](src/Editor) | Editor tools, shared object types and the [random map generator](src/Editor/rmg.cpp) |
| [Campaign editor](src/CampaignEditor) | Campaigns, scenarios and carryover settings |
| [Resource manager](src/ResourceManager) | Archives, sprites, bitmaps, text and sound |
| [Headers](include) and [libraries](vendor) | Interfaces, SDK headers, Victor and zlib |

## Reading the source

- [Engine limits](docs/engine-limits.md) traces the original limits through
  the game, map generator, save files and network messages.
- [Dead code](docs/dead-code/README.md) explains what the unused routines
  and data do, which paths are unreachable and what still runs.
- [Shadow of Death and Complete](docs/versions.md) compares the rules
  and file readers, with separate notes on the Chinese edition.
- [File formats](docs/formats/README.md) follows the bytes from archives
  to sprites, maps, campaigns and saved games with 7-bit ASCII diagrams.

## Build

The game build below produces the ERA executable. For a playable modded profile,
[build the Luau runtime and script pack](era/README.md) as well.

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

## Rebuild after a local change

You can edit a local copy and repeat the same `nix run` command. Only
changed files and their dependents recompile. For changes you plan to
share, [choose a branch](#contributing) first.

`nix develop` opens a shell with the compilers,
Wine, CMake and Ninja, with the `HOMM3_*` variables of the next section
set to the downloaded toolchains.

When updating from an earlier ERA build, VC6 may report C1001 in
`exception` while compiling `dxplay.cpp`. Its compiler profile changed.
Move the old `build/src/Game/pch/dxplay.pch` out of the build directory
and rebuild to generate a compatible header.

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
source export. See the [engine build guide](https://github.com/sushi-shi/homm3-decomp/tree/engine-complete-4.0#visual-studio)
for the original projects and the [generated source](https://github.com/sushi-shi/homm3-decomp/tree/source-complete-4.0#the-original-game-byte-for-byte)
to reproduce the original executable.

## Contributing

Send changes to the Luau rules, mod interface and launcher to the ERA
branch. Follow the [verification guide](era/README.md#verification-without-the-game-ui)
to check script behavior and the game code that applies it.

Small, compatible C++ improvements belong on `engine-complete-4.0`.
Preserve Complete's default behavior and random draws. Put targeted bug
fixes behind opt-in compile-time switches and check both settings.
Use `new-world` for larger refactors and platform support. Correct
reconstruction or exporter mistakes on `decomp-complete-4.0` first.

## Branches

| Branch | What goes here | Compatibility |
| --- | --- | --- |
| [`decomp-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0) | Reconstruction, evidence and matching tools | 100% identical game link. The release edits reproduce the GOG executable. |
| [`source-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/source-complete-4.0) | Read-only C++ export with matching annotations and most tooling removed | A fresh checkout must reproduce the same game link byte for byte. |
| [`engine-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/engine-complete-4.0) | Small, hand-written C++ improvements, stronger types and steps toward C++17 | Preserve Complete behavior, bugs and file formats by default. Machine code may change. |
| [`review/era-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/review/era-complete-4.0) | ERA rules, engine integration, launcher and tests | Experimental single-player profiles with separate saves. |
| [`new-world`](https://github.com/sushi-shi/homm3-decomp/tree/new-world) | Large-scale refactoring and cross-platform support | Preserve the original gameplay across platforms. |

```text
decomp --export--> source --merge--> engine --merge--> new-world
                                        |                  |
                                        +-- ERA            +-- ERA*
                                        +-- HotA*          +-- HotA*
                                        +-- HD*            +-- HD*
```

An asterisk marks a planned branch.

<details><summary>Other decompilations</summary>

- [Simplified Chinese Shadow of Death 3.1](https://github.com/sushi-shi/homm3-decomp/tree/decomp-sod-chs-3.1) preserves the July 2000 Windows game and its localization.
- [Loki 1.0](https://github.com/sushi-shi/homm3-decomp/tree/decomp-loki-1.0) covers the Linux map editor built with GCC 2.95.2.

</details>
