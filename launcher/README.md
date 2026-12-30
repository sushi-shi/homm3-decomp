# HD launcher

The launcher of the HD mod, `HD_Launcher.exe`, rebuilt in Rust for the
[game built from this branch](../README.md#build). It has the same window:
the same five pages with the same controls in the same places, the same
lists and the same rules. It is a native program (egui, eframe and wgpu)
for Windows and Linux. For players there is [Playing the
game](PLAYING.md).

![The first page](screenshots/launcher.png)

[Build and run](#build-and-run) · [The window](#the-window) ·
[What differs from the original](#what-differs-from-the-original) ·
[What it finds](#what-it-finds) ·
[How the game is started](#how-the-game-is-started) ·
[What it writes](#what-it-writes) · [Source](#source) ·
[Package](#package)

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

`hd-launcher --play` starts the game at once, with the folders and the
settings chosen before. It ends with the game. This is what a shortcut
does.

## The window

Its words are the HD mod's own. The launcher reads them from the language
files in your `_HD3_Data\Lang`, and the banner and the other pictures from
the `HD_LauncherNative.dll` beside it. That file is only read, never run.
Neither file is part of this repository. The picture above shows the window
with them; without them it has plain English labels and a banner of our own.

| Page | What it does |
| --- | --- |
| Main Settings | The language of the HD texts; the renderer, which is the [graphics mode](../docs/hd-graphics.md); the size of the game's screen, with the filter and the processors that scale; the window; HD+; the plugins; the saves |
| Tweaks | All of `sod.ini` as text, with a search. The [adventure map](../docs/hd-adventure.md), [town](../docs/hd-town.md), [battle](../docs/hd-combat.md) and [menu](../docs/hd-menus.md) pages say what the keys do. **Undo** goes back to the file as it is, **Default** to the shipped one. |
| Launcher Settings | Closing after a start, and the folders |
| Information | The texts and links of the HD mod's author |
| Uninstall | Nothing here (see below) |

**Play** saves the settings and starts the game; Enter does the same.
**Create shortcut** writes a file for the desktop that starts the game
without the window.

## What differs from the original

These controls stand at their places and cannot be used. Point at one to
read why.

| Control | Why |
| --- | --- |
| Check for updates, Update, Rollback, Rollback last update | A game built from source is updated by building it again. |
| No CD/DVD | The game never asks for the disc ([unless it is built so](../docs/disc.md)). It is always ticked. |
| Uninstall HoMM3 HD | This launcher did not install the HD mod. |
| Delete, in the window for a new plugin | It deletes a folder of the HD mod, whose files this launcher never changes. |

These work in another way for the same purpose.

| Control | The original | Here |
| --- | --- | --- |
| The list of programs | The programs in the folder of the game | The games built from this branch that were found |
| Create HD exe | Patches a copy of the game, so that it starts without the launcher | Copies the build into the folder of the game, where it finds `_HD3_Data` by itself. It needs the HD mod in that folder. It never replaces another program. |
| Plugins | Folders in `_HD3_Data\Packs` with pictures, sounds and program files | The same folders. The game takes their pictures and sounds, but runs no program files. |
| Create shortcut | A Windows shortcut | On Linux a `.desktop` file |

- **Folders** on the third page is new. The original lies in the folder of
  the game and needs none.
- With "Maximized window mode" the original offers sizes in the shape of the
  desktop without its task bar, this one in the shape of the whole monitor.
- The original opens on the monitor it was closed on.
- The controls that the original shows only for another edition are left
  out.

## What it finds

| Folder | How it is known | Without it |
| --- | --- | --- |
| The build | A program that names HD's settings. The original program has the same name and is refused. | Nothing can start. |
| Heroes III Complete | `Data` with its eight archives, and `binkw32.dll`, `smackw32.dll`, `mss32.dll` and `IFC20.dll`. The game opens the four `.lod` archives for writing, though it only reads them, so they must not be read-only. | Nothing can start. |
| HD mod | A folder with `_HD3_Data`, and `Common`, `Lang` and `Settings` in it | The game runs as plain Complete: 800 × 600, no HD windows, none of the settings. |

It looks in the folder it lies in, in `build/src/Game`,
`build/cxx17/src/Game` and `build/vs` of a checkout around it, in the
usual folders of GOG and 3DO on Windows and in the Wine prefix, in
`~/Games`, and at the path the installed game has in the Windows registry.
If something is missing it opens on the third page, which says what. A
folder you have chosen stays chosen; an empty field is filled again.

These variables add absolute paths. Each of the first three may hold any
of the three folders.

| Variable | Meaning |
| --- | --- |
| `H3HD_GAME_DIR`, `H3HD_COMPLETE_DIR`, `H3HD_DATA_DIR` | More folders to look in |
| `H3HD_HOME` | The launcher's own folder, instead of `%LOCALAPPDATA%\H3HD`, `$XDG_DATA_HOME/h3hd` or `~/.local/share/h3hd` |
| `WINEPREFIX` | The Wine prefix, on Linux |

## How the game is started

The game runs in the folder of Heroes III Complete. It reads `Data`, `Maps`
and the DLLs there and keeps its saved games in `Games` there, like the
original.

The game looks for `_HD3_Data` beside its own program and nowhere else.

- If the chosen program lies beside `_HD3_Data`, it is started there and
  uses the HD mod's own `sod.ini`.
- Any other is started as a copy in the launcher's folder `hd`:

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

This is about 30 MB. Before each start the launcher copies the files that
have changed in the build or the HD mod, and removes those that are gone
there. Nothing is written into the HD mod.

On Linux the program is given to Wine. HD has its own window and full
screen and is started directly. Plain Complete gets a Wine desktop of
800 × 600, since few Linux desktops can change to its 16-bit mode.

## What it writes

A change on the first page is saved at once, an edited text when you leave
its page, go to another window, press **Play** or close the launcher. A
change goes into the file as it is at that moment: only the changed values
are written anew, and comments, spacing, order and unknown keys stay.

As in the original, the first look at the settings puts numbers in place of
the shipped "not chosen" for the renderer, the size, the threads and the
OpenGL filter. They are the ones the game would take.

The game writes the whole file while it runs, so change settings when it is
closed.

In its own folder the launcher keeps `launcher.json` with the folders, and
`hd`. When `sod.ini` there is first made it is a copy of the HD mod's, or,
if you never started the HD mod, what the game would begin with. From then
on the two are separate.

## Source

| File | Contents |
| --- | --- |
| [ini.rs](src/ini.rs) | The grammar of HD's text files, as in [hdini.cpp](../src/Game/hdini.cpp) |
| [options.rs](src/options.rs) | The settings and lists of the first page |
| [player.rs](src/player.rs) | The settings file and the files behind it |
| [words.rs](src/words.rs), [codepage.rs](src/codepage.rs), [pictures.rs](src/pictures.rs) | What is read from the HD mod for the window |
| [launch.rs](src/launch.rs), [launch/](src/launch) | Finding and checking the folders, the folder `hd`, Wine and Windows |
| [kit.rs](src/kit.rs) | The controls of a Windows dialog, placed in dialog units |
| [window.rs](src/window.rs), [dialog.rs](src/dialog.rs) | The window with its pages, and the windows in front of it |
| [art.rs](src/art.rs), [shortcut.rs](src/shortcut.rs), [main.rs](src/main.rs) | Our own drawings, the shortcut, the start |

The tests need no game and no HD mod.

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

The fonts are Liberation Sans, Liberation Sans Bold and Liberation Serif
Bold 2.1.5 under the [SIL Open Font License](fonts/OFL.txt).
