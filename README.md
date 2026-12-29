# ERA Rules for Heroes III Complete

ERA and WoG gameplay with strict Luau on the English Complete 4.0
[engine](https://github.com/sushi-shi/homm3-decomp/tree/e48a7435f15d09958cc254ea52c9ec4978f588ac).
Try [a fresh profile](launcher/PLAYING.md), [build from source](era/README.md)
or [write a rule](era/AUTHORING.md). The [launcher](launcher/README.md)
uses your installed game data. Each profile has its own save directory.
Single player and local hot seat use the selected rules. Network games
use Complete's rules.

The pack has **335 selectable features**, including towns, neutral armies,
map generation, equipment, companions, hero careers and adventure sites.
The [migration table](era/migration.tsv) maps each of the 255 earlier modules
to its intent, required information, design review and implementation.
The native engine owns legal actions, choices, AI, random draws, state and
application. Content defines when rules apply. Pure Luau describes their
outcomes. Start a new game with the matching executable, DLL and pack.

The [reference port](era/REFERENCE_PORT.md) records the earlier 255-module
experiment with ERA Project English 2.306. Its
[source mapping](era/ports.tsv), [plugin inventory](era/parity/plugins.tsv)
and [comparisons](era/tests/oracle/README.md) describe that experiment.
The new runtime deliberately breaks compatibility with those scripts,
settings and saves. It does not execute ERM or load the release's plugins.

## Branches

```text
decomp-complete-4.0 - - + - -> decomp-sod-chs-3.1
    |                   :
    | export            + - -> decomp-loki-1.0
    v
source-complete-4.0
    |
    | merge
    v
engine-complete-4.0 ----merge----> review/era-luau-rules (you are here)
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
| [`source-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/source-complete-4.0) | The same source without the tools. It still builds the identical game. It is the repository's default branch. |
| [`engine-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/engine-complete-4.0) | Small C++ improvements and optional bug fixes. The game plays the same, and saves and maps stay compatible. |
| `review/era-luau-rules` | Single-player and hot seat ERA rules, game integration, launcher and tests with separate saves. |
| [`new-world`](https://github.com/sushi-shi/homm3-decomp/tree/new-world) | Large refactors and the port to Windows, Linux, the Mac and the browser |
| [`decomp-sod-chs-3.1`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-sod-chs-3.1) | The reconstruction of Shadow of Death 3.1, the Simplified Chinese version from July 2000. It helped to find the source of Complete. The work on it has ended. |
| [`decomp-loki-1.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-loki-1.0) | The reconstruction of the map editor in Loki's Linux version. It is identical to the original. |

A change starts on the branch that owns it and follows the solid arrows from there.
[How changes move between branches](https://github.com/sushi-shi/homm3-decomp/blob/decomp-complete-4.0/docs/tooling/ripple.md)

## Reading the source

| Folder | Contents |
| --- | --- |
| [era](era) | Typed Luau modules, the runtime and tests |
| [launcher](launcher) | Profiles, script selection and game startup |
| [src/Game](src/Game) | The game: adventure map, towns, combat, computer players, campaigns, network play |
| [src/Editor](src/Editor) | The map editor and the [random map generator](src/Editor/rmg.cpp) |
| [src/CampaignEditor](src/CampaignEditor) | The campaign editor |
| [src/ResourceManager](src/ResourceManager) | Archives, sprites, bitmaps, fonts and sounds |
| [include](include) | Headers |
| [vendor](vendor) | Victor, zlib and SDK headers |
| [maps](maps) | The events, quests and texts of the original maps and campaigns, as text |

- [Bugs in the original game](docs/bugs.md) and [the ones this branch can fix](docs/optional-fixes.md)
- [Dead code](docs/dead-code/README.md)
- [What came from Heroes II](docs/heroes2.md)
- [What changed since Shadow of Death](docs/versions.md)
- [Limits on map size, heroes and armies](docs/engine-limits.md)
- [File formats](docs/formats/README.md)

## Build

The game build below produces the ERA executable. For a playable modded profile,
[build the Luau runtime and script pack](era/README.md) as well.

A plain clone of the repository has the source branch, so name this one:

```sh
git clone --branch review/era-luau-rules https://github.com/sushi-shi/homm3-decomp
cd homm3-decomp
```

On Linux with [Nix](https://nixos.org/download):

| Command | Compiler | Folder |
| --- | --- | --- |
| `nix run .` | Visual C++ 6.0 SP3 under Wine | `build` |
| `nix run .#cxx17` | Clang 21 | `build/cxx17` |

Both build the game. Add names for the editors, or the paths of your own
executables to get the original icons and toolbar pictures. Without them the
pictures are grey.

```sh
nix run .#cxx17 -- all
nix run .#cxx17 -- h3maped h3ccmped
nix run .#cxx17 -- /path/to/HEROES3.EXE /path/to/h3maped.exe
```

In the folder from the table, the game is `src/Game/H3ERA.EXE`, the map
editor `src/Editor/h3maped.exe` and the campaign editor
`src/CampaignEditor/h3ccmped.exe`.

If Nix says that `nix-command` or `flakes` is disabled, add
`--extra-experimental-features 'nix-command flakes'` after `nix`.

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

## Build without Nix

You need CMake 3.20 or newer, Ninja, Python 3 and the
[toolchain](https://github.com/sushi-shi/homm3-decomp/releases/tag/toolchain-vc6-sp3),
which is Visual C++ 6.0 SP3 with the DirectX 7 SDK. The editors also need
`homm3-mfc42-sp3.tar.xz` from the same page.

`nix develop` opens a shell that has all of this, with the two variables set.

```sh
export HOMM3_MSVC_DIR=/path/to/VC98
export HOMM3_MSVC_OVERLAYS=/path/to/homm3-mfc42-sp3

# Visual C++ 6.0. On Linux this needs Wine with 32-bit support.
cmake -S . -B build -G Ninja
cmake --build build --target Heroes3

# Clang. This needs clang-cl, lld-link and the other LLVM 21 tools, but not Wine.
cmake -S . -B build/cxx17 -G Ninja -DHOMM3_CXX17=ON
cmake --build build/cxx17 --target Heroes3
```

On Windows, run the Visual C++ 6.0 commands in its own command prompt with the
SDK on `INCLUDE` and `LIB`, and leave out the two variables.

| Option | Meaning |
| --- | --- |
| `--target MapEditor`, `--target CampaignEditor` | Build an editor. Without `--target`, everything is built. |
| `-DHOMM3_FIX_BUGS=ON` | Fix [these bugs](docs/optional-fixes.md). |
| `-DHOMM3_CHECK_GAME_DISC=ON` | Ask for the CD, like the original. |
| `-DHOMM3_ASSERTIONS=ON` | Turn on the original `assert` checks. The program stops when one fails. |
| `-DHOMM3_WARNINGS_AS_ERRORS=ON` | Stop at compiler warnings. The Nix commands do this. |
| `-DHOMM3_GAME_EXE=...`, `-DHOMM3_H3MAPED_EXE=...`, `-DHOMM3_H3CCMPED_EXE=...` | Take the icons and other pictures from your executables. |

The Clang build uses the C++17 language with the standard library of
Visual C++ 6.0, so newer library headers are not available.

### Visual Studio

The [Visual Studio solution](docs/visual-studio.md) also builds the ERA game.
It keeps the upstream output name `build\vs\HEROES3.EXE`. Rename this copy
to `H3ERA.EXE` before installing it alongside the original game. The
[runtime and script pack](era/README.md) are built separately.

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
