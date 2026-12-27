# Heroes of Might and Magic III: New World

Heroes III Complete 4.0 for Windows, Linux, the Mac and the browser: one
program over SDL3 and FFmpeg, built from the reconstructed C++ source. The game plays the same as the original and uses the
same maps and saved games. You can switch between ten languages while playing.
Network games do not work yet.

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

This version is new. It builds and passes its tests, but nobody has played it on
a Mac yet.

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
| `nix build .#windows` | Windows, 64-bit, built on Linux: `result/bin/Heroes III.exe`, which needs no other file |
| `nix run .#campaign-editor` | Linux: builds and starts the [campaign editor](docs/editors.md#the-campaign-editor) |
| `nix run .` or `nix run . -- all` | The game and the campaign editor for Linux, in the Nix store (it prints the paths), and for Windows, in `build/windows` |

The game is the same code on every system, and so is the campaign editor,
except in the browser. The map editor is being rewritten to run on all of them
too, and does not build here until then. The original editors for Windows build on the
[engine branch](https://github.com/sushi-shi/homm3-decomp/tree/engine-complete-4.0#build).

`-DHOMM3_FIX_BUGS=ON` fixes [some bugs of the original](docs/optional-fixes.md).
Every build corrects the original's
[drawing mistakes](docs/porting.md#corrected-drawing).

### Build without Nix

See [Build and run on Linux](docs/porting.md#build-and-run-on-linux),
[Windows](docs/porting.md#windows) and
[in the browser](docs/porting.md#build-and-run-in-the-browser). The
[engine branch](https://github.com/sushi-shi/homm3-decomp/tree/engine-complete-4.0#build-without-nix)
says how to build the original editors.

## Reading the source

| Folder | Contents |
| --- | --- |
| [src/Game](src/Game) | The game: adventure map, towns, combat, computer players, campaigns, network play |
| [src/Platform](src/Platform) | Window, sound, movies and files through SDL3 and FFmpeg, with a small folder for each of Windows, Linux, the Mac and the browser |
| [src/Editor](src/Editor) | The map editor, being rewritten, and the [random map generator](src/Editor/rmg.cpp) of the game |
| [src/CampaignEditor](src/CampaignEditor) | The [campaign editor](docs/editors.md#the-campaign-editor) |
| [src/Dialogs](src/Dialogs) | The [dialogs](docs/dialogs.md) of the two editors, on every system |
| [src/ResourceManager](src/ResourceManager) | Archives, sprites, bitmaps, fonts and sounds |
| [include](include) | Headers |
| [vendor](vendor) | zlib |
| [maps](maps) | The events, quests and texts of the original maps and campaigns, as text |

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
