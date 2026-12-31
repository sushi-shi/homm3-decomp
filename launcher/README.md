# HD launcher

The launcher of the HD mod, `HD_Launcher.exe`, rebuilt in Rust for the
[game built from this branch](../README.md#build). It has the same window:
the same five pages with the same controls in the same places, the same
lists and the same rules. It is a native program (egui, eframe and wgpu)
for Windows, Linux and Mac, as the game is. For players there is [Playing
the game](PLAYING.md).

This launcher edits HD's settings and starts the game without rules, plain or
with the HD features; [ERA's launcher](../era/launcher/README.md) starts a
profile with ERA and WoG rules and takes HD's settings as they are.

![The first page](screenshots/launcher.png)

[Build and run](#build-and-run) · [The window](#the-window) ·
[What differs from the original](#what-differs-from-the-original) ·
[Settings without effect](#settings-without-effect) ·
[What it finds](#what-it-finds) ·
[How the game is started](#how-the-game-is-started) ·
[What it writes](#what-it-writes) · [Source](#source) ·
[Package](#package)

## Build and run

Use Rust 1.89 or newer and run these commands from the repository root.
On Windows use the Rust MSVC target with its linker and the Windows SDK.
On Linux and Windows the launcher needs Vulkan, DirectX 12 or OpenGL, on a
Mac it uses Metal.

```sh
cargo build --manifest-path launcher/Cargo.toml --release --locked
cargo run --manifest-path launcher/Cargo.toml --release --locked
cargo test --manifest-path launcher/Cargo.toml --locked
```

On NixOS the [development shell](shell.nix) has the display libraries and
Rust. A build made inside it finds its display libraries outside the shell
too.

```sh
nix-shell launcher/shell.nix --run 'cargo run --manifest-path launcher/Cargo.toml --release --locked'
```

`hd-launcher --play` starts the game at once, with the game, the folder and
the settings chosen before. It ends with the game. This is what a shortcut
does.

## The window

Its words are the HD mod's own. The launcher reads them from the language
files in `_HD3_Data/Lang`, and the banner and the other pictures from the
`HD_LauncherNative.dll` beside `_HD3_Data`. That file is only read, never
run. Neither file is part of this repository. The picture above shows the
window with them; without them it has plain English labels and a banner of
our own.

| Page | What it does |
| --- | --- |
| Main Settings | The language of the HD texts; the renderer, which is the [graphics mode](../docs/hd-graphics.md#modes); the size of the game's screen and the filter that scales it; the window; HD+; the plugins; the saves |
| Tweaks | All of `sod.ini` as text, with a search. The [adventure map](../docs/hd-adventure.md), [town](../docs/hd-town.md), [battle](../docs/hd-combat.md) and [menu](../docs/hd-menus.md) pages say what the keys do. **Undo** goes back to the file as it is, **Default** to the shipped one. |
| Launcher Settings | Closing after a start, the game and the folders |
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
| Create HD exe | It patches a copy of the original game. This game has the HD features already and starts without the launcher as well. |
| Check for updates, Update, Rollback, Rollback last update | A game built from source is updated by building it again. |
| No CD/DVD | This game never asks for the disc. The box is always ticked. |
| Uninstall HoMM3 HD | This launcher did not install the HD mod. |
| Delete, in the window for a new plugin | It deletes a folder of the HD mod, whose files this launcher never changes. |

These work in another way.

| Control | The original | Here |
| --- | --- | --- |
| The list of programs | The programs in the folder of the game | The games built from this branch that were found |
| Renderer | DirectDraw, GDI or OpenGL, some in a window of a fixed size | The same names for the [graphics modes](../docs/hd-graphics.md#modes): a mode sets the number of colours and the list of filters. Every mode has a resizable window and covers the monitor in full screen. |
| Source size | The display modes of the monitor for some renderers | Always sizes in the shape of the monitor |
| Processors | How many threads scale the picture, for one renderer | Left out: the graphics card scales it |
| Plugins | Folders in `_HD3_Data/Packs` with pictures, sounds and program files | The same folders. The game takes their pictures and sounds, but runs no program files. |
| Create shortcut | A Windows shortcut | On Linux a `.desktop` file, on a Mac a `.command` file |

- **Folders** on the third page is new. The original lies in the folder of
  the game and needs none.
- With "Maximized window mode" the original offers sizes in the shape of the
  desktop without its task bar, this one in the shape of the whole monitor.
- The original opens on the monitor it was closed on.
- The controls that the original shows only for another edition are left
  out.

## Settings without effect

The HD mod has settings for things that this game does in one way only, or
leaves to the system. Their lines stay in `sod.ini` as they are, so that the
file still serves the HD mod, and the page Tweaks shows them.

| Setting | Meant for |
| --- | --- |
| `Graphics.OpenGL.Renderer`, `Graphics.OpenGL.UseSingleWindow`, `Graphics.OpenGL.ChildResizeMode` | The version of OpenGL and its window |
| `Graphics.OpenGL.VSync`, `Graphics.OpenGL.ShowFPS`, `Graphics.OpenGL.Benchmark` | Waiting for the monitor, counting pictures |
| `Graphics.Threads`, `Graphics.AdvMap.Threads` | Threads that scale the picture and draw the map |
| `Window.Position`, `Window.Monitor` | Where the window was |
| `Sys.UseSingleCpuCore`, `Sys.CPU.SmartReduceUsage` | One processor, and resting while nothing happens |
| `Sys.FullDump` | The size of a crash dump. The game writes [a report of its own](../docs/porting.md#sessions-and-recordings). |
| `Sys.UnlockGogOverlay`, `Sound.NewerLibraries` | The overlay of GOG Galaxy, the sound library |

## What it finds

| | How it is known | Without it |
| --- | --- | --- |
| The game | A program for this system that names HD's settings and the folder of the installed game: `heroes3` on Linux, `Heroes III.exe` on Windows, `Heroes III.app` on a Mac. A build for another system is refused, and so is the original program. | Nothing can start. |
| Heroes III Complete | `Data` with its eight archives. Everything in it is only read. | Nothing can start. |
| HD mod | `_HD3_Data` with `Common`, `Lang` and `Settings` in it, in the installed game or in the player's folder, where the game looks for it too | The game runs as plain Complete: 800 × 600, no HD windows, none of the settings. |

It looks for the first two

- at the places that the variables below name;
- in the folder it lies in, and where the [build commands](../README.md#build)
  put the game in a checkout around it: `build/linux/Game`, `result/bin`,
  `build/windows`, `build/mac/Game`;
- in the installed game that the game itself remembers;
- in the usual folders of Steam, GOG and 3DO and in `~/Games`; on Windows at
  the path in the registry, elsewhere also on the drives that a Windows
  installer has filled (`~/.wine/drive_c`, `~/Games/*/drive_c`).

If something is missing it opens on the third page, which says what. What
you have chosen stays chosen; an empty field is filled again.

| Variable | Meaning |
| --- | --- |
| `HOMM3_DATA` | The installed game, as for the game |
| `HOMM3_USER_DATA` | The player's folder, as for the game |
| `H3HD_GAME_DIR` | One more folder to look in |
| `H3HD_HOME` | The launcher's own folder, instead of `h3hd` in `%LOCALAPPDATA%`, in `~/.local/share` or `$XDG_DATA_HOME`, or in `~/Library/Application Support` |

## How the game is started

The game is a program of the system and is started directly. The launcher
gives it two folders in its environment:

```text
HOMM3_DATA        the installed game                 only read
  Data/ Maps/ MP3/
  _HD3_Data/        the HD mod
  HD_VGL2.dll       two filters of the HD mod

HOMM3_USER_DATA   the player's folder                read and written
  Games/            saved games
  sessions/         logs and crash reports
  _HD3_Data/
    Settings/
      sod.ini       your settings
```

The game looks for each file in the player's folder first and then in the
installed game, and writes only into the player's folder ([Game
paths](../docs/porting.md#game-paths)). So an HD mod works in either, and the
installed game stays as it is. The player's folder is

| System | Folder |
| --- | --- |
| Linux | `~/.local/share/homm3`, or `homm3` in `$XDG_DATA_HOME` |
| Windows | `%APPDATA%\homm3` |
| Mac | `~/Library/Application Support/homm3` |

The game finds the same folders without the launcher: it asks for the
installed game once and remembers it. Then it uses the same settings.

## What it writes

`_HD3_Data/Settings/sod.ini` in the player's folder. Until it is there, the
launcher shows what the game would begin with: the `sod.ini` that the HD mod
has in the installed game, or else the shipped defaults. The first change
makes the file. After that the two are separate.

A change on the first page is saved at once, an edited text when you leave
its page, go to another window, press **Play** or close the launcher. A
change goes into the file as it is at that moment: only the changed values
are written anew, and comments, spacing, order and unknown keys stay.

As in the original, the first look at the settings puts numbers in place of
the shipped "not chosen" for the renderer, the size and the OpenGL filter.
They are the ones the game would take.

The game writes the whole file while it runs, so change settings when it is
closed.

In its own folder the launcher keeps `launcher.json` with the chosen game,
the chosen folder and its own setting.

## Source

| File | Contents |
| --- | --- |
| [ini.rs](src/ini.rs) | The grammar of HD's text files, as in [hdini.cpp](../src/Game/hdini.cpp) |
| [options.rs](src/options.rs) | The settings and lists of the first page |
| [player.rs](src/player.rs) | The settings file and the files behind it |
| [words.rs](src/words.rs), [codepage.rs](src/codepage.rs), [pictures.rs](src/pictures.rs) | What is read from the HD mod for the window |
| [launch.rs](src/launch.rs), [launch/](src/launch), [places.rs](src/places.rs) | Finding and checking the game and its folders, and starting it |
| [kit.rs](src/kit.rs) | The controls of a Windows dialog, placed in dialog units |
| [window.rs](src/window.rs), [dialog.rs](src/dialog.rs) | The window with its pages, and the windows in front of it |
| [storage.rs](src/storage.rs) | The launcher's own folder |
| [art.rs](src/art.rs), [shortcut.rs](src/shortcut.rs), [main.rs](src/main.rs) | Our own drawings, the shortcut, the start |

The tests need no game and no HD mod.

## Package

Build the release launcher and the game first. The archive holds the
launcher, the game's program, `PLAYING.md` and the licences, and nothing of
Heroes III or the HD mod.

```sh
python3 launcher/bundle.py --platform linux --output build/H3HD-Linux.zip
python3 launcher/bundle.py --platform windows --output build/H3HD-Windows.zip
```

- For Linux it takes `build/linux/Game/heroes3`. A game built with Nix needs
  Nix's own libraries and is refused: make one with the [build without
  Nix](../README.md#build-without-nix). The player's system then needs SDL3
  and the version of FFmpeg that it was built with.
- For Windows it takes `build/windows/Heroes III.exe`, which `nix run .`
  makes. SDL3 and FFmpeg are inside it.
- A Mac has no package. Its application is signed for the computer that
  built it.

`--game-dir` names another folder with the program. Whoever passes a package
on must keep to the licences of what is built into the game: FFmpeg's (GNU
LGPL), SDL3's (zlib), and with Nix also 2xSaI's (GNU GPL) and that of AMD's
FSR (MIT) ([flake.nix](../flake.nix)). The archive has the licences of the
launcher's own libraries, of the fonts and of the game's zlib, not of these.

The fonts are Liberation Sans, Liberation Sans Bold and Liberation Serif
Bold 2.1.5 under the [SIL Open Font License](fonts/OFL.txt).
