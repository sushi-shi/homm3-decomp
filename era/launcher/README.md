# ERA Launcher

The launcher is a native program for Windows, Linux and Mac, as the game is.
It is written in Rust with egui, eframe and wgpu. For players there is
[Playing the game](PLAYING.md). The launcher needs the
[game](../../README.md#build) and the [script
pack](../README.md#build-from-the-repository-root) from this branch.

This launcher starts a profile with rules and takes the settings of the HD mod
as they are; the [HD launcher](../../launcher/README.md) edits those settings
and starts the game without rules, plain or with the HD features.

## Build and run

Use Rust 1.89 or newer and run these commands from the repository root.
On Windows, use the Rust MSVC target with its linker and the Windows SDK.
On Linux and Windows the launcher needs Vulkan, DirectX 12 or OpenGL, on a
Mac it uses Metal. The tests need no game.

```sh
cargo build --manifest-path era/launcher/Cargo.toml --release --locked
cargo run --manifest-path era/launcher/Cargo.toml --release --locked
cargo test --manifest-path era/launcher/Cargo.toml --locked
```

On NixOS the [development shell](shell.nix) supplies the display libraries
and Rust. A build made inside that shell also looks up its display
libraries when started outside the shell.

```sh
nix-shell era/launcher/shell.nix --run 'cargo run --manifest-path era/launcher/Cargo.toml --release --locked'
```

## What it finds

| Field of **Installation** | What it is |
| --- | --- |
| **ERA build** | The folder with the game built from this branch and its `era.pack`. The program is `heroes3` on Linux, `Heroes III.exe` on Windows and `Heroes III.app` on a Mac. A build for another system is refused, and so is the original program. |
| **Another script pack** | A pack that you built yourself, used in place of the `era.pack` beside the game. Usually empty. |
| **Heroes III Complete** | The installed game, with `Data` and `Maps` in it. Everything in it is only read. The launcher checks the [required archives](../README.md#launcher-profiles) before Play. |

The HD mod has no field. **Installation check** says whether its folder
`_HD3_Data`, with `Common` in it, lies where the game looks for it: in the
folder of the active profile or in the installed game.

The game and the pack must have the same script interface. After building
again, click **Scan again**. If the saved build folder is gone, the launcher
takes another whole one that it finds. It leaves a folder that is there
alone, also one with nothing but a pack: that is enough to look through the
scripts and to edit profiles.

The launcher looks for both folders

- at the places that the variables below name;
- in the folder it lies in, and where the [build commands](../../README.md#build)
  put the game in a checkout around it: `build/linux/Game`, `result/bin`,
  `build/windows`, `build/mac/Game`;
- in the installed game that the game itself remembers;
- in the usual folders of Steam, GOG and 3DO and in `~/Games`; on Windows at
  the path in the registry, elsewhere also on the drives that a Windows
  installer has filled (`~/.wine/drive_c`, `~/Games/*/drive_c`).

| Variable | Meaning |
| --- | --- |
| `HOMM3_DATA` | The installed game, as for the game |
| `H3ERA_GAME_DIR` | One more folder to look in for the build |
| `H3ERA_HOME` | The launcher's own folder with the [profiles](PLAYING.md#profiles-and-saves) |
| `H3ERA_RESOURCES` | The folder with the mods' files, see below |
| `H3ERA_THEME_DIR` | The folder with a theme, see below |

**ERA battles** has the size of the game's screen for a game without the HD
mod. **Wide panels (1280 × 720)** is the default. The game goes back to
800 × 600 where the desktop has no room for it. **Classic** and the profile
Vanilla always use the original size. With Classic and BattleQueue installed,
the game says at every start that the turn order needs a larger screen, as ERA
does.

With the HD mod [its settings](../../docs/hd-screen.md#screen-size) choose the
size, for every profile, and the choice counts only while they switch HD's large
screen off (`UI.HiRezCore = 0`). [What a player gets with
both](../../docs/era-and-hd.md)

## How the game is started

The launcher starts the program directly and tells it the rest in its
environment. All paths are paths of the system.

```text
HOMM3_DATA           the installed game                   only read
                       and _HD3_Data, if the HD mod is installed
H3ERA_PACK           era.pack                             only read
H3ERA_RESOURCES      the folder with the mods' files      only read, not for Vanilla
H3ERA_WIDE_BATTLES   1 for Wide panels, not for Vanilla

HOMM3_USER_DATA      the profile's folder                 read and written
H3ERA_PROFILE        the same folder
  era.cfg              the chosen scripts, written by the launcher; not for Vanilla
  launcher.cfg         what the launcher wrote there last
  era.log              what the scripts reported
  Games/               saved games
  random_maps/         generated maps
  registry.reg         the game's own settings
  _HD3_Data/Settings/  the settings of HD and of the game, with the HD mod
  sessions/            logs, crash reports and what was played
  playing.lock         held while the game runs
```

`H3ERA_PROFILE` tells the game to hold `playing.lock`. While it does, the
launcher neither starts this profile again nor changes it. The system lets go
of the lock when the game ends, also after a crash, so a file that is left
behind means nothing.

The game reads every file from the profile's folder first and then from the
installed game, and writes only into the profile's folder ([Game
paths](../../docs/porting.md#game-paths)).

| The game ends with | Meaning |
| --- | --- |
| 1 | It could not start. For example, another game has the profile open, or its folder cannot be written to. |
| 2 | The scripts did not start. `era.log` says why. |

## Optional resources and themes

The launcher searches the Complete installation’s `Data` and `Mods` first,
then `resources/Mods` under [profile storage](PLAYING.md#profiles-and-saves).
Set `H3ERA_RESOURCES` to an existing absolute directory to override that
resources location, including a read-only Nix store path. An invalid
override blocks scripted games. Vanilla does not require these resources.

The launcher looks for each optional theme file independently at startup.
Use these locations in order of precedence.

1. An absolute directory in `H3ERA_THEME_DIR`.
2. The `theme` folder under profile storage.
3. The `theme` folder inside the resources directory described above.

Use the prefix `era`, `vanilla`, `wog` or `advanced` for the
corresponding preset. The presets of the mods use the ERA background when
their own background is missing, while retaining their own labels and emblems.
The built-in art and fonts fill any other gaps. For example, an ERA theme
can provide the following files.

| File | Display |
| --- | --- |
| `era-background.png` | Right-hand scene including the title, ideally 4∶3 |
| `era-title.png` | Name above the crest |
| `era-emblem.png` | Large crest above Play |
| `era-tab.png` | Small preset icon |
| `mm_texture.png` | Tiled background for presets, scripts and installation |
| `icon_mm.png`, `settings.png` | Shared Mod Manager and gear icons |
| `NotoSans-Regular.ttf`, `NotoSans-ExtraBold.ttf` | Shared topic and button fonts |

Restart the launcher after changing files. Images may be up to 4096 pixels
on each side and 24 MiB on disk. Font files may be up to 4 MiB each.

## Choose rules

Start with [the preset descriptions and controls](PLAYING.md#choose-a-profile).
The launcher reads byte-counted records and feature descriptions from
`era.pack`. There is no separate list of enabled features to maintain in
Rust. Rules may require expansion media or exclude one another. The
launcher reports those constraints before starting the game. The compiled
runtime validates the selected combination on load.

Use a separate `H3ERA_HOME` for this build. Vanilla omits `era.cfg`.
Each other profile stores its selection in that file. Keep the matching
build and pack for saved games. The launcher and runtime both require
an `ERA-LUAU-2` pack. Selections are sets of enabled rule IDs.

## Package the game

Build the release launcher, the game and its pack first. The archive holds
these three, `PLAYING.md` and the licences, and nothing of Heroes III or the
mods. Packaging reads Cargo's local dependency cache for the licences.

```sh
python3 era/launcher/bundle.py --platform linux --output build/H3ERA-Linux.zip
python3 era/launcher/bundle.py --platform windows --output build/H3ERA-Windows.zip
```

- For Linux it takes `heroes3` and `era.pack` from `build/linux/Game`. A game
  built with Nix needs Nix's own libraries and is refused: make one with the
  [build without Nix](../../README.md#build-without-nix), and the pack [with
  pack.py](../README.md#build-from-the-repository-root). The player's
  system then needs SDL3 and the version of FFmpeg that it was built with.
- For Windows it takes `Heroes III.exe` and `era.pack` from `build/windows`,
  where `nix run .` puts them. SDL3 and FFmpeg are inside the program.
- A Mac has no package. Its application is signed for the computer that
  built it.

`--game-dir` names another folder with the program and the pack. Whoever
passes a package on must keep to the licences of what is built into the
game, FFmpeg's (GNU LGPL) and SDL3's (zlib) among them, and with Nix also
2xSaI's (GNU GPL) and that of AMD's FSR (MIT)
([flake.nix](../../flake.nix)). The archive has the licences of the launcher's
own libraries, of the fonts, of Luau and Lua, of the ERA project and of the
game's zlib, not of these.

## Pictures and fonts

The built-in theme uses an [original landscape and emblems](art/) generated
for this launcher. The preset cards use the same scenes and emblems as the
Play screen. The cards use [built-in landscapes](src/art.rs) when a theme
has no scene for a preset.
The [Heroes Launcher interface](https://heroes3wog.net/how-to-install-and-setup-heroes-launcher-with-era-3-wake-of-gods/)
inspired the layout. The bundled Liberation Serif, Liberation Serif Bold
and Liberation Sans Bold fonts (2.1.5) use the
[SIL Open Font License](fonts/OFL.txt).
