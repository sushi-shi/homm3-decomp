# ERA for Heroes of Might and Magic III Complete

This downstream branch extends the English Complete 4.0
[engine](https://github.com/sushi-shi/homm3-decomp/tree/c56f9324b59fc37b693ece9323ff37b54449cb4f)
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

The game build below produces the ERA executable. For a playable modded profile,
[build the Luau runtime and script pack](era/README.md) as well.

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
| `game` | `src/Game/H3ERA.EXE` |
| `h3maped` | `src/Editor/h3maped.exe` |
| `h3ccmped` | `src/CampaignEditor/h3ccmped.exe` |

A program named by argument gets placeholder pictures. Supply your own
English GOG Complete executable in its place for the original icon, cursors
and toolbar art. The executable supplies resources only.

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
`H3ERA.EXE` there (on Linux, `wine H3ERA.EXE`). A complete local
installation opens the full menu without a CD. Required archives and
free space are still checked. To use the original physical CD checks
on manual startup, set [`HOMM3_CHECK_GAME_DISC`](docs/disc.md) when
building the game. Launcher profiles use the installed media.

The C++17 build also needs the x86 `VCRUNTIME140.dll` runtime. On
Windows, install the x86 Visual C++ Redistributable. On Wine you can
use the prefix's Microsoft runtime with
`WINEDLLOVERRIDES="vcruntime140=n,b" wine H3ERA.EXE`.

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
Preserve Complete's default behavior and random draws. Use `#if HOMM3_FIX_BUGS`
for optional engine fixes and check both settings. The physical CD check
remains independent. Both settings default to off.
Use `new-world` for larger refactors and platform support. Correct
reconstruction or exporter mistakes on `decomp-complete-4.0` first.

## Branches

| Branch | What goes here | Compatibility |
| --- | --- | --- |
| [`decomp-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0) | Reconstruction, evidence and matching tools | 100% identical game link. The release edits reproduce the GOG executable. |
| [`source-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/source-complete-4.0) | Read-only C++ export with matching annotations and most tooling removed | A fresh checkout must reproduce the same game link byte for byte. |
| [`engine-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/engine-complete-4.0) | Compatible C++ improvements, stronger types and C++17 support | Preserve Complete behavior, bugs and file formats by default. Machine code may change. |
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
