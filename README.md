# Heroes of Might and Magic III: New World

Heroes III Complete 4.0 for Windows, Linux, the Mac and the browser: one
program over SDL3 and FFmpeg, built from the reconstructed C++ source. The game
plays the same as the original and uses the same maps and saved games. You can
switch between ten languages while playing. Network games do not work yet.

You need your own copy of Heroes III Complete, from GOG or Steam. The maps,
graphics and sound come from there.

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
engine-complete-4.0
    |
    | merge
    v
new-world (you are here)
```

An **export** generates the whole branch from the one above it, so nobody edits
it by hand. A **merge** brings the new commits over. A dashed arrow shows where a
branch began; nothing is carried along it any more.

| Branch | Contents |
| --- | --- |
| [`decomp-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0) | The reconstruction of Complete 4.0, the English version that GOG sells, with its evidence and tools. The game is identical to the original. |
| [`source-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/source-complete-4.0) | The same source without the tools. It still builds the identical game. It is the repository's default branch. |
| [`engine-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/engine-complete-4.0) | Small C++ improvements and optional bug fixes. The game plays the same, and saves and maps stay compatible. |
| `new-world` | Large refactors and the port to Windows, Linux, the Mac and the browser |
| [`decomp-sod-chs-3.1`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-sod-chs-3.1) | The reconstruction of Shadow of Death 3.1, the Simplified Chinese version from July 2000. It helped to find the source of Complete. The work on it has ended. |
| [`decomp-loki-1.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-loki-1.0) | The reconstruction of the map editor in Loki's Linux version. It is identical to the original. |

A change starts on the branch that owns it and follows the solid arrows from there.
[How changes move between branches](https://github.com/sushi-shi/homm3-decomp/blob/decomp-complete-4.0/docs/tooling/ripple.md)

## Play on Linux

With [Nix](https://nixos.org/download):

```sh
nix run github:sushi-shi/homm3-decomp/new-world#play -- /path/to/Heroes3
```

The path is the installed game's folder, the one with `Data`, `Maps` and `MP3`.
It is remembered, so the next time you can leave it out. In a checkout of this
branch, `nix run .#play` does the same. The first start builds the game.

Saved games and settings are in `~/.local/share/homm3`. When something goes
wrong, the newest folder in `~/.local/share/homm3/sessions` has a log, a
recording of what you did and, after a crash, the last picture. Please attach it
to your report. `--replay <that folder>` in place of the path plays it again.

If Nix says that `nix-command` or `flakes` is disabled, add
`--extra-experimental-features 'nix-command flakes'` after `nix`.

## Play on Windows

This version is new and has hardly been played on Windows yet.

Build the program on Linux or in WSL, with Nix:

```sh
nix build github:sushi-shi/homm3-decomp/new-world#windows
```

Copy `result/bin/Heroes III.exe` to your computer with Windows, for example into
the folder of your game, and start it. It needs Windows 10 (version 1903) or
newer and no other file. It does not replace the original `HEROES3.EXE`. If it
does not find your game, it asks for the folder. Saved games, settings and
recorded sessions are in `%APPDATA%\homm3`.
[More about the Windows version](docs/porting.md#windows)

## Play on a Mac

This version is new. It builds and passes its tests, but nobody has played it on
a Mac yet.

You need Apple's command line tools (`xcode-select --install`),
[CMake](https://cmake.org) and [Ninja](https://ninja-build.org):

```sh
git clone --branch new-world https://github.com/sushi-shi/homm3-decomp
cd homm3-decomp
tools/mac/build.sh
open "build/mac/Game/Heroes III.app"
```

The first start asks for the installed game's folder, the one with `Data`,
`Maps` and `MP3`. You can copy it from a Windows computer. Saved games,
settings and recorded sessions are in `~/Library/Application Support/homm3`.
[More about the Mac version](docs/porting.md#the-mac)

## Play in the browser

On Linux or in WSL, with Nix:

```sh
git clone --branch new-world https://github.com/sushi-shi/homm3-decomp
cd homm3-decomp
HOMM3_DATA=/path/to/Heroes3 nix run .#wasm
nix develop .#wasm -c node web/serve.mjs build/wasm/Game
```

Then open `http://127.0.0.1:8080/heroes3.html` and choose the folder of your
game. The page reads the files on your computer and uploads nothing. The map
editor and the campaign editor are pages beside it, with links under the Start
button. The game lists the maps that you save there.
[More about the browser version](docs/porting.md#the-browser)

## Controls

The game is played with the mouse, as the original was. These keys work on the
adventure map:

| Action | Keyboard / mouse |
| --- | --- |
| Select, move, confirm | Left mouse button |
| Information about anything | Hold the right mouse button |
| Move the selected hero one step | Arrow keys or keypad |
| Scroll the map | Ctrl + arrow keys |
| Next hero / next town | H / T |
| Open the selected hero or town | Enter |
| Cast an adventure spell | C |
| Dig for the Grail / view the puzzle | D / P |
| View the world | V |
| Change between the surface and the underground | U |
| Kingdom overview / quest log | K / Q |
| Scenario or campaign information | I |
| End the turn | E |
| Save / load / new game / main menu | S / L / N / Escape |
| Full screen or a window | F4 |

## Languages

Besides English, the game can switch to Czech, French, German, Italian, Polish,
Russian, Spanish, and Simplified and Traditional Chinese in System Options. The
translations come from the official releases, so you need a copy of the release
in that language. [How to make a language pack](docs/localization.md#language-packs)

A map can carry its texts in several languages.
[How to translate a map](docs/map-texts.md#translate-a-map)

## ERA and WoG rules

The game can also play by the rules of the mods Wake of Gods and ERA:
commanders, stack experience, adventure caves, hero careers, more creatures and
objects on random maps, and much more. They are 339 features, each of them a
script that you can switch on or off. They are all off until you choose a
profile: without one, the game plays like the original.

The [launcher](launcher/README.md) has the profiles and starts the game with the
one that you choose. Each profile has its own saved games.

- [How to play with the rules](launcher/PLAYING.md)
- [How the rules work, and how to build them](era/README.md)
- [How to write a rule](era/AUTHORING.md)

## Build

| Command | Result |
| --- | --- |
| `HOMM3_DATA=/path/to/Heroes3 nix run .#linux` | Linux: `build/linux/Game/heroes3`, and its tests |
| `tools/mac/build.sh` | Mac: `build/mac/Game/Heroes III.app` |
| `HOMM3_DATA=/path/to/Heroes3 nix run .#wasm` | Browser: `build/wasm/Game/heroes3.html` with the editors' pages, and their tests |
| `nix build .#windows` | Windows, 64-bit, built on Linux: `result/bin/Heroes III.exe`, which needs no other file |
| `nix build .#era-pack` | The scripts of the [ERA and WoG rules](era/README.md) for every system: `result/era.pack` |
| `nix run .#map-editor` | Linux: builds and starts the [map editor](docs/editors.md#the-map-editor) |
| `nix run .#campaign-editor` | Linux: builds and starts the [campaign editor](docs/editors.md#the-campaign-editor) |
| `nix run .` or `nix run . -- all` | The game and the editors for Linux, in the Nix store (it prints the paths), and for Windows, in `build/windows` |

The game and its [two editors](docs/editors.md) are the same code on every
system. The original editors for Windows build on the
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
| [src/Editor](src/Editor) | The [map editor](docs/editors.md#the-map-editor) and the [random map generator](src/Editor/rmg.cpp) of the game |
| [src/CampaignEditor](src/CampaignEditor) | The [campaign editor](docs/editors.md#the-campaign-editor) |
| [src/Dialogs](src/Dialogs) | The [dialogs](docs/dialogs.md) of the two editors, on every system |
| [src/ResourceManager](src/ResourceManager) | Archives, sprites, bitmaps, fonts and sounds |
| [era](era) | The [ERA and WoG rules](era/README.md): the scripts, the tools that check and pack them, and their runtime |
| [launcher](launcher) | The [launcher](launcher/README.md) for playing with these rules |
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

Send large refactors and work on the platforms to `new-world`
(`gh pr create --base new-world`). Say which systems you tested and how you
checked that the game still behaves the same. [AGENTS.md](AGENTS.md) has the
rules.

| Branch | What to send there |
| --- | --- |
| [`decomp-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0) | Mistakes in the reconstruction |
| [`engine-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/engine-complete-4.0) | Small C++ improvements and optional bug fixes |

Both reach this branch by merges.
