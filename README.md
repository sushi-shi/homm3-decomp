# Heroes of Might and Magic III: New World

Heroes III Complete 4.0 for Linux, the Mac, the browser and the Nintendo Switch,
built from the reconstructed C++ source. The game plays the same as the original
and uses the same maps and saved games. You can switch between ten languages
while playing. Network games do not work yet.

You need your own copy of Heroes III Complete, from GOG or Steam. The maps,
graphics and sound come from there.

## Play on Linux

With [Nix](https://nixos.org/download):

```sh
nix run .#play -- /path/to/Heroes3
```

The path is the installed game's folder, the one with `Data`, `Maps` and `MP3`.
It is remembered, so the next time `nix run .#play` is enough.

Saved games and settings are in `~/.local/share/homm3`. When something goes
wrong, the newest folder in `~/.local/share/homm3/sessions` has a log, a
recording of what you did and, after a crash, the last picture. Please attach it
to your report. `nix run .#play -- --replay <that folder>` plays it again.

If Nix says that `nix-command` or `flakes` is disabled, add
`--extra-experimental-features 'nix-command flakes'` after `nix`.

## Play on a Mac

This version is new. It has been played on a Mac, also with a PS5 controller.
[Gamepads](docs/porting.md#gamepads-on-linux-and-the-mac)

You need Apple's command line tools (`xcode-select --install`),
[CMake](https://cmake.org) and [Ninja](https://ninja-build.org):

```sh
tools/mac/build.sh
open "build/mac/Game/Heroes III.app"
```

The first start asks for the installed game's folder, the one with `Data`,
`Maps` and `MP3`. You can copy it from a Windows computer. Saved games,
settings and recorded sessions are in `~/Library/Application Support/homm3`.
[More about the Mac version](docs/porting.md#the-mac)

## Play in the browser

```sh
HOMM3_DATA=/path/to/Heroes3 nix run .#wasm
nix develop .#wasm -c node web/serve.mjs build/wasm/Game
```

Then open `http://127.0.0.1:8080/heroes3.html` and choose the folder of your
game. The page reads the files on your computer and uploads nothing.
[More about the browser version](docs/porting.md#the-browser)

## Play on a Nintendo Switch

This version is new. It has run on a console.

You need a console that runs homebrew, and [Docker](https://www.docker.com) to
build the program:

```sh
tools/switch/build.sh
```

Make the folder `switch/homm3` on the SD card. Copy
`build/switch/Game/homm3.nro` into it, and `Data`, `Maps` and `Mp3` from the
installed game. Then hold R while opening a game to reach the homebrew menu, and
start it there, not from the album.

You play with the buttons, the sticks or the touch screen.
[What each control does](docs/switch.md#controls)

Saved games and settings are in `switch/homm3-saves`, in one folder for each
user of the console. When something goes wrong, please attach
`switch/homm3/log.txt` to your report.
[More about the Switch version](docs/switch.md)

## Languages

Besides English, the game can switch to Czech, French, German, Italian, Polish,
Russian, Spanish, and Simplified and Traditional Chinese in System Options. The
translations come from the official releases, so you need a copy of the release
in that language. [How to make a language pack](docs/localization.md#language-packs)

A map can carry its texts in several languages.
[How to translate a map](docs/map-texts.md#translate-a-map)

## Build

| Command | Result |
| --- | --- |
| `HOMM3_DATA=/path/to/Heroes3 nix run .#linux` | Linux: `build/linux/Game/heroes3`, and its tests |
| `tools/mac/build.sh` | Mac: `build/mac/Game/Heroes III.app` |
| `HOMM3_DATA=/path/to/Heroes3 nix run .#wasm` | Browser: `build/wasm/Game/heroes3.html`, and its tests |
| `tools/switch/build.sh` | Switch: `build/switch/Game/homm3.nro` |
| `nix run .` | Windows, with Visual C++ 6.0: `build/src/Game/HEROES3.EXE` |
| `nix run .#cxx17` | Windows, with Clang: `build/cxx17/src/Game/HEROES3.EXE` |

The two Windows commands also build the map editor and the campaign editor, as
on the [engine branch](https://github.com/sushi-shi/homm3-decomp/tree/engine-complete-4.0#build).
The editors are not ported to other systems.

On Windows, you can also open [src/Heroes3.sln](src/Heroes3.sln) in
[Visual Studio](docs/visual-studio.md) 2022 or newer.

`-DHOMM3_FIX_BUGS=ON` fixes [some bugs of the original](docs/optional-fixes.md).
The Linux, Mac, browser and Switch versions always correct its
[drawing mistakes](docs/porting.md#drawing).

### Build without Nix

For Linux and the browser, see
[Build and run on Linux](docs/porting.md#build-and-run-on-linux) and
[in the browser](docs/porting.md#build-and-run-in-the-browser). For Windows,
follow the
[engine branch](https://github.com/sushi-shi/homm3-decomp/tree/engine-complete-4.0#build-without-nix).

## Reading the source

| Folder | Contents |
| --- | --- |
| [src/Game](src/Game) | The game: adventure map, towns, combat, computer players, campaigns, network play |
| [src/Platform](src/Platform) | Window, sound, movies and files on each platform: [Windows](src/Platform/Windows), Linux, the Mac, the browser and the Switch |
| [src/Editor](src/Editor) | The map editor and the [random map generator](src/Editor/rmg.cpp) |
| [src/CampaignEditor](src/CampaignEditor) | The campaign editor |
| [src/ResourceManager](src/ResourceManager) | Archives, sprites, bitmaps, fonts and sounds |
| [include](include) | Headers |
| [vendor](vendor) | Victor, zlib and SDK headers |

- [How the port works](docs/porting.md)
- [Bugs in the original game](docs/bugs.md)
- [Dead code](docs/dead-code/README.md)
- [What came from Heroes II](docs/heroes2.md)
- [What changed since Shadow of Death](docs/versions.md)
- [Limits on map size, heroes and armies](docs/engine-limits.md)
- [File formats](docs/formats/README.md)

## Contributing

Send ports and large refactors to `new-world`. Say which systems you tested and
how you checked that the game still behaves the same.

| Branch | What to send there |
| --- | --- |
| [`decomp-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0) | Mistakes in the reconstruction |
| [`engine-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/engine-complete-4.0) | Small C++ improvements and optional bug fixes |

Both reach this branch by merges.
