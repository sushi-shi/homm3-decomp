# HD mod features for Heroes III Complete

The features of the Heroes III HD mod, written into the C++ source of the
English Complete 4.0
[engine](https://github.com/sushi-shi/homm3-decomp/tree/engine-complete-4.0)
as ordinary code: larger screens and the layouts that go with them, seven
graphics modes with scaling filters, the additions to the
[menus](docs/hd-menus.md), the [adventure map](docs/hd-adventure.md), the
[town, hero and trade windows](docs/hd-town.md) and the
[battle](docs/hd-combat.md), the mod's [fixes](docs/hd-fixes.md), and the
single-player part of HD+. The mod itself patches the original program
while it runs; here nothing is patched.

The game looks for the mod's `_HD3_Data` folder beside its program. With
it, the HD features are on and the settings come from the mod's own
`sod.ini`. Without it, the game plays as the engine branch's; only the
[fixes](docs/hd-fixes.md) of crashes and memory errors are in every
build. The mod's pictures, fonts and words are read from your own
installed copy of the mod; none of them are in this repository. The
[launcher](launcher/README.md) is the mod's launcher rebuilt in Rust; it
finds the build, your game and your mod, edits the settings and
[starts the game](launcher/PLAYING.md).

Not here: the multiplayer part of HD+ (tournament rules and their
windows, the timer, simultaneous turns, the online lobby). Network games
play by Complete's rules.

Like the engine branch, this one

- also builds as C++17 with Clang and with a current Visual Studio,
- does not ask for the CD ([how to keep the check](docs/disc.md)),
- can fix some of the original bugs when you turn on
  [`HOMM3_FIX_BUGS`](docs/optional-fixes.md).

It is still a 32-bit Windows program. For other systems, see
[`new-world`](https://github.com/sushi-shi/homm3-decomp/tree/new-world).

You need your own copy of the game for the maps, graphics and sound.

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
engine-complete-4.0 ----merge----> review/hd-complete-4.0 (you are here)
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
| `review/hd-complete-4.0` | The HD mod's features in the engine's source, with its launcher. Single player and hot seat. |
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
| [launcher](launcher) | The [HD mod's launcher](launcher/README.md), rebuilt in Rust |

- [Bugs in the original game](docs/bugs.md) and [the ones this branch can fix](docs/optional-fixes.md)
- [Dead code](docs/dead-code/README.md)
- [What came from Heroes II](docs/heroes2.md)
- [What changed since Shadow of Death](docs/versions.md)
- [Limits on map size, heroes and armies](docs/engine-limits.md)
- [File formats](docs/formats/README.md)
- [Testing the game](docs/hd-testing.md)
- [HD fixes](docs/hd-fixes.md)
- The HD edition's additions: the [menus](docs/hd-menus.md), the
  [adventure map](docs/hd-adventure.md), the [town, hero and trade
  windows](docs/hd-town.md), the [battle](docs/hd-combat.md), the
  [screen size and pictures](docs/hd-screen.md) and the
  [graphics modes](docs/hd-graphics.md)

## Build

A plain clone of the repository has the source branch, so name this one:

```sh
git clone --branch review/hd-complete-4.0 https://github.com/sushi-shi/homm3-decomp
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

In the folder from the table, the game is `src/Game/HEROES3.EXE`, the map
editor `src/Editor/h3maped.exe` and the campaign editor
`src/CampaignEditor/h3ccmped.exe`.

If Nix says that `nix-command` or `flakes` is disabled, add
`--extra-experimental-features 'nix-command flakes'` after `nix`.

## Run

Rename the `HEROES3.EXE` in your game folder, copy the built one there and
start it. On Linux, use `wine HEROES3.EXE`.

The Clang build also needs `VCRUNTIME140.dll`. On Windows, install the x86
Visual C++ Redistributable. On Linux, Wine has its own version. If an error
inside the game crashes it there, install Microsoft's DLL in your Wine prefix
and start the game with `WINEDLLOVERRIDES="vcruntime140=n,b"`.

### HD launcher

The [launcher](launcher/README.md) is that of the HD mod, rebuilt in Rust.
It finds the build, your installed game and your HD mod, edits the HD
settings and starts the game. Players start with [Playing the
game](launcher/PLAYING.md).

```sh
cargo run --manifest-path launcher/Cargo.toml --release --locked
```

![The HD launcher](launcher/screenshots/launcher.png)

By hand, the game needs HD's `_HD3_Data` folder beside its own
`HEROES3.EXE`. Without that folder it runs as plain Complete.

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

Open [src/Heroes3.sln](src/Heroes3.sln) in Visual Studio 2022 or newer and
choose Build > Build Solution. You need the workload "Desktop development with
C++", MFC and Python 3. The programs are in `build\vs`.
[Building with Visual Studio](docs/visual-studio.md) has the details and lists
what differs from the original compiler.

### Visual C++ 6.0

Write the picture files first. A program without a path gets grey ones:

```sh
python3 tools/retail_inputs.py --game /path/to/HEROES3.EXE --h3maped --h3ccmped
```

Then open [src/Heroes3.dsw](src/Heroes3.dsw) and choose `Win32 Release`. The
editors build only with CMake.

## Contributing

Send small C++ improvements and optional bug fixes to this branch, and say how
you checked that the game still behaves the same. For example, an integer that
becomes an enum must keep the numbers used in maps and saved games, and a
rewritten combat loop must draw the same random numbers in the same order.

Put a bug fix inside `#if HOMM3_FIX_BUGS` and add it to
[the list](docs/optional-fixes.md). [AGENTS.md](AGENTS.md) has the rules. Open
the pull request against this branch (`gh pr create --base engine-complete-4.0`).

| Branch | What to send there |
| --- | --- |
| [`decomp-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0) | Mistakes in the reconstruction. They reach this branch from there. |
| [`source-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/source-complete-4.0) | Nothing. It is generated from the first branch. |
| [`new-world`](https://github.com/sushi-shi/homm3-decomp/tree/new-world) | Large refactors and the port to Windows, Linux, the Mac and the browser |
