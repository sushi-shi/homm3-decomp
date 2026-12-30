# HD launcher

The launcher finds the [game built from this branch](../README.md#build),
your installed Heroes III Complete and your HD mod, edits the HD settings
and starts the game. It is a native Rust application (egui, eframe and
wgpu) after the launcher of the ERA branch. For players there is
[Playing the game](PLAYING.md).

![The launcher's first page](docs/launcher.png)

[Build and run](#build-and-run) · [What it finds](#what-it-finds) ·
[How the game is started](#how-the-game-is-started) ·
[Settings](#settings) · [What it writes](#what-it-writes) ·
[Source](#source) · [Package](#package)

## Build and run

Use Rust 1.89 or newer and run these commands from the repository root.
On Windows use the Rust MSVC target with its linker and the Windows SDK.
Linux needs Wine with 32-bit support for the game, and a Vulkan or OpenGL
desktop for the launcher.

```sh
cargo build --manifest-path launcher/Cargo.toml --release --locked
cargo run --manifest-path launcher/Cargo.toml --release --locked
cargo test --manifest-path launcher/Cargo.toml --locked
```

On NixOS the [development shell](shell.nix) has the display libraries,
Wine and Rust. A build made inside it finds its display libraries outside
the shell too.

```sh
nix-shell launcher/shell.nix --run 'cargo run --manifest-path launcher/Cargo.toml --release --locked'
```

## What it finds

| Folder | How it is known | Without it |
| --- | --- | --- |
| Game build | A `HEROES3.EXE` that names HD's settings. The original program has the same name and is refused. | Nothing can start. |
| Heroes III Complete | `Data` with its eight archives, and `binkw32.dll`, `smackw32.dll`, `mss32.dll` and `IFC20.dll`. The game opens the four `.lod` archives for writing, though it only reads them, so they must not be read-only. | Nothing can start. |
| HD mod | A folder with `_HD3_Data`, and `Common`, `Lang` and `Settings` in it | The game runs as plain Complete: 800 × 600, no HD windows, none of the settings here. The launcher says so and still starts it. |

It looks in the folder it lies in, in `build/src/Game`,
`build/cxx17/src/Game` and `build/vs` of a checkout around it, in the
usual folders of GOG and 3DO on Windows and in the Wine prefix, in
`~/Games`, and at the path the installed game has in the Windows registry.
These variables add absolute paths. Each of the first three may hold
any of the three folders.

| Variable | Meaning |
| --- | --- |
| `H3HD_GAME_DIR`, `H3HD_COMPLETE_DIR`, `H3HD_DATA_DIR` | More folders to look in |
| `H3HD_HOME` | The launcher's own folder, instead of `%LOCALAPPDATA%\H3HD`, `$XDG_DATA_HOME/h3hd` or `~/.local/share/h3hd` |
| `WINEPREFIX` | The Wine prefix, on Linux |

**Installation** shows what was found, takes other folders by hand, and on
Linux another Wine. A folder you have chosen stays chosen.

## How the game is started

The game runs in the folder of Heroes III Complete. It reads `Data`, `Maps`
and the DLLs there and keeps its saved games in `Games` there, like the
original. No file of the installed game is replaced.

The game looks for `_HD3_Data` beside its own program and nowhere else.

| Edition | Where the build lies | What is started |
| --- | --- | --- |
| HD, HD+ | beside `_HD3_Data` (copied there [by hand](../README.md#run)) | that program, with the HD mod's own settings file |
| HD, HD+ | anywhere else | a copy in the launcher's folder `hd` |
| Complete | beside `_HD3_Data` | a copy in the launcher's folder `complete`, where no HD data is |
| Complete | anywhere else | that program |

The folder `hd` is a copy of what the game needs, about 30 MB:

```text
hd/
  HEROES3.EXE              the build
  HD_VGL2.dll              for two OpenGL filters, when the HD mod has it
  _HD3_Data/
    Common/  Compability/  Lang/  Packs/  Templates/  CD Data/
    Settings/
      #default#sod.ini  #common.ini
      sod.ini              your settings
```

Before each start the launcher copies the files that have changed in the
build or the HD mod, and removes those that are gone there. Nothing is
written into the HD mod. Its other files, such as its own programs and
libraries, are neither copied nor started.

On Linux the program is given to Wine. **Automatic** starts HD directly,
since it has its own window and full screen, and Complete in a Wine desktop
of 800 × 600, since few Linux desktops can change to its 16-bit mode.

## Settings

The three tabs in the middle choose the edition. HD+ is the setting `HD+`
of the settings file; Complete is the launcher's own choice.

The pages show every setting the game reads
([hdoptions.cpp](../src/Game/hdoptions.cpp)), with the value the game
would take: from your file, else from `#default#sod.ini`, else from
`#common.ini`, else the one of a new installation.

| Page | Settings |
| --- | --- |
| Screen | The size of the screen, the seven [graphics modes](../docs/hd-graphics.md) with their filters, window or full screen, the pointer, and the options of the OpenGL modes |
| Interface | The rest, in groups with a search: the [adventure map](../docs/hd-adventure.md), [towns and armies](../docs/hd-town.md), [battles](../docs/hd-combat.md), [menus](../docs/hd-menus.md), saved games, the system, the language of the HD texts and the packs |
| Colours | The [colour adjustment](../docs/hd-graphics.md#color-adjustment) of the OpenGL modes, with a test picture that goes through the game's own formula |

![The Screen page](docs/screen.png)

Not offered are the keys the game loads and never uses (`Sys.NoCD`,
`Sound.NewerLibraries`, `Graphics.NewTrue32`, `Memory.Mod`, `Hacky.Hack`),
those of the HD mod it does not know, and what the game remembers by
itself, such as the window's place. They stay in the file as they are.

Full screen is one of the game's own preferences. It is in the settings
file while **Preferences in the settings file** is on, as it is in a new
installation.

## What it writes

A change is saved at once, into the file as it is at that moment: only the
changed values are written anew, and comments, spacing, order and unknown
keys stay. The game writes the whole file while it runs, so the settings
are locked until the game that the launcher started has ended. Close a
game started in another way before you change settings.

In its own folder the launcher keeps

- `launcher.json`: the folders, Wine and the edition,
- `hd` and `complete`: the folders above, with `sod.ini` in
  `hd/_HD3_Data/Settings`. When it is first made it is a copy of the HD
  mod's `sod.ini`, or, if you never started the HD mod, what the game would
  begin with. From then on the two are separate.

When the build lies beside `_HD3_Data` the launcher edits the `sod.ini`
there, which the HD mod uses too.

## Source

| File | Contents |
| --- | --- |
| [ini.rs](src/ini.rs) | The grammar of HD's text files, as in [hdini.cpp](../src/Game/hdini.cpp) |
| [options.rs](src/options.rs) | Every setting: key, values, default, words |
| [player.rs](src/player.rs) | The settings file and the files behind it |
| [launch.rs](src/launch.rs), [launch/](src/launch) | Finding and checking the folders, the folder `hd`, Wine and Windows |
| [main.rs](src/main.rs), [chrome.rs](src/chrome.rs), [home.rs](src/home.rs), [screen.rs](src/screen.rs), [interface.rs](src/interface.rs), [colours.rs](src/colours.rs), [setup.rs](src/setup.rs) | The window and its pages |

A setting that the game gains or loses must be changed in `options.rs`
too. The tests need no game and no HD mod.

## Package

Build the release launcher and the game first. The archive holds the
launcher, `HEROES3.EXE`, `PLAYING.md` and the licences, and nothing of
Heroes III or the HD mod.

```sh
python3 launcher/bundle.py --platform linux --output build/H3HD-Linux.zip
python3 launcher/bundle.py --platform windows --output build/H3HD-Windows.zip
```

A game built with Nix contains 2xSaI, which is under the GNU GPL, and
AMD's FSR ([flake.nix](../flake.nix)). Whoever passes such a package on
must keep to their licences. The plain [CMake
build](../README.md#build-without-nix) has neither.

The launcher draws all of its pictures itself. The fonts are Liberation
Serif, Liberation Serif Bold and Liberation Sans Bold 2.1.5 under the
[SIL Open Font License](fonts/OFL.txt).
