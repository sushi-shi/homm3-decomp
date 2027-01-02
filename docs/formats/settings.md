# High scores, preferences and working files

[Format index](README.md) | [Game saves](saves.md) | [Network transfers](network.md)

## HiScore.dat

[The score manager](../../src/Game/hiscore.cpp) initializes the lists
from [CampHigh.txt](text.md). A complete `Data\HiScore.dat` replaces
both lists. [Each record](../../include/Game/hiscore.h) reserves enough
bytes for 40 Unicode scalar values in the player name and 60 in the
map or campaign name. The UTF-8 strings end in a zero byte.

```text
   file offset     0                  4620                 9240
                   | campaign[11]     | standard[11]        |
                   +------------------+---------------------+

   record         offset    length
   player name       0       161
   land name       161       241    campaign or map
   padding         402         2
   score           404         4    i32
   days            408         4    i32
   rating          412         4    i32
   cheated         416         1
   padding         417         3
   end             420
```

A qualifying
score pushes tenth place down to that row. A score outside the top ten
goes directly there, as does a result marked as cheated. Equal scores
stay in their earlier order. A score of -1 marks an empty place.

## Generate default settings

Use `--write-default-settings FILE` to create a new UTF-8 TOML file with
every option and its initial value. The program refuses to overwrite an
existing file. The command needs no game data and does not open a window
or read your current settings. Omit `FILE` to write to standard output.

```sh
heroes3 --write-default-settings
heroes3 --write-default-settings settings.toml
heroes3-map-editor --write-default-settings map-editor.toml
heroes3-campaign-editor --write-default-settings campaign-editor.toml
```

On Windows all three programs are GUI applications. They do not attach
to the parent console. In Command Prompt, supply a new filename to keep
the output and redirect standard error to capture any error message.

```bat
"Heroes III.exe" --write-default-settings settings.toml 2> game-errors.txt
"Heroes III Map Editor.exe" --write-default-settings map-editor.toml 2> map-errors.txt
"Heroes III Campaign Editor.exe" --write-default-settings campaign-editor.toml 2> campaign-errors.txt
```

You can also redirect standard output with `> defaults.toml` when you
omit `FILE`. The shell can overwrite that file before the program runs.

Run these commands in the [player's folder](../porting.md#game-paths) to
install a missing profile, or in another folder to make a copy for reference.
In a Nix checkout, use `nix run .#play -- --write-default-settings` for the
game, or replace `.#play` with `.#map-editor` or `.#campaign-editor`.

The game leaves `network.system_id` empty in the template. The first
start generates a local ID and runs the video test. The map editor shows
`left` and `top` as comments. Uncomment both to choose a window position.
An older profile gets new options at their defaults on its next save.

### Adding an option

Declare the field in [GameSettings](../../include/Game/GameSettings.h)
or [EditorSettings](../../include/Editor/EditorSettings.h).

```cpp
Flag fullscreen = field("display", "fullscreen", true);
Number musicVolume = range<0, 9, 5>("audio", "music_volume");
```

[Settings](../../include/Platform/Settings.h) uses each declaration to
load the value and generate the template. A flag accepts only a `bool`,
so `gameSettings().fullscreen.set(1)` fails to compile. The three
arguments to `range` are the minimum, maximum and default. The compiler
checks the default against the bounds. The same bounds appear as a comment
in the template and apply when the game reads or changes the value.

A decimal takes its minimum, maximum and default as ordinary arguments,
because C++17 has no template arguments of that type. The compiler
cannot check this default against the bounds.

```cpp
Decimal glow = range("lights", "glow", 0.0f, 2.5f, 0.2f);
```

The file can also give a whole number, as in `glow = 1`. A decimal is a
`float` and is saved with up to six digits, so 0.2 stays `0.2`. If an unknown
setting in the same file needs more digits, every decimal is written in full.

Use `.get()` and `.set(value)` for the new field. If a dialog keeps a
separate integer in `gConfig`, bind it in
[the preferences visitor](../../src/Game/misc.cpp) for loading and saving.
The generator and the spelling suggestions use the same declarations.
The constructor of each complete profile calls `checkUnknown()` after
C++ has initialized every field, including any inherited fields.

## Game settings

The game reads `settings.toml` in the [player's folder](../porting.md#game-paths).
Close the game before editing it. The profiles use UTF-8 on every platform,
including language folder names, map filenames and the editors' recent
paths. You can start with just the settings you want to change.

```toml
[audio]
music_volume = 5
sound_volume = 7

[adventure]
hero_speed = 2
enemy_speed = 3
show_route = true

[display]
fullscreen = false

[game]
show_intro = false
autosave = true
language = "de"
```

A missing entry uses the declared default without a warning. Switches
take `true` or `false`. Run
`--write-default-settings` to see the defaults and ranges for this build.
For `combat.army_info` use 0 for none, 1 for verbose or 2 for compact.

`game.language` names a [language pack](../localization.md). An empty
string selects English. The first run tests video playback and saves
its result. The `network` table holds the player's name and system ID.
The profile default is `Player` in all languages. A name longer than 30
Unicode scalar values uses that default for this run. With `HOMM3_FIX_BUGS`
the game keeps the first 20 characters, matching the network name box.
Both builds log a warning and keep the original spelling in the file
until the player edits the name.

The [map importer](../map-texts.md#the-code-page-of-a-map) reads overrides
by filename for the game and both editors. A page selected here applies
to every field unless the map declares its own encoding. In automatic
mode, valid UTF-8 fields pass through unchanged. Quote the filename so the
dot stays part of the key.

```toml
[map_code_pages]
"arrogance.h3m" = 1251
```

[Settings.cpp](../../src/Platform/Settings.cpp) opens the profile for
each settings operation. The game saves the profile when an options
dialog closes or an action such as F4 changes a setting. It writes a
temporary file beside the old one and replaces it after the
write and close succeed. A crash before that replacement leaves the
previous settings in place. Changes in a dialog that is still open can
be lost.

### Warnings and errors

A value of the wrong type or a number outside its range falls back to
the declared default. The game saves these corrections at startup.
Unknown keys and sections are ignored and kept on disk. A close match
can suggest a spelling. The game never renames a key automatically.

Look in `session.log` in the newest game session under `sessions`.
All three programs also write warnings to standard error. On Windows,
use `2> warnings.txt` in Command Prompt to capture them, especially for
the editors. The file and line refer to the text as it was read, before
any changes were saved.

```text
settings.toml:3: warning: audio.music_volume must be an integer from 0 to 9, got 99. Using 5.
settings.toml:8: warning: Unknown setting 'game.autosvae'. Did you mean 'game.autosave'?
```

Under `[map_code_pages]`, keys are filenames. Quote the full name and
use `0` to return to automatic detection. The other choices are `1250`,
`1251`, `1252`, `936` and `950`. An invalid override is ignored.

A TOML syntax error leaves the entire file untouched. Fix the line in the
error message and restart to enable saving again. A successful rewrite
preserves unrelated entries but drops comments and reformats the text.
If two copies of the game use the same folder, the last save can
overwrite the other copy's changes.

## Multiplayer working files

The local system ID occupies three characters and a zero terminator.
A generated ID starts with a capital letter and ends with two capital
letters or digits. `ReadPrefs` uses it to form three filenames.

```text
   for ID A7Q
   RMTA7QSC.BIN    current outgoing save
   RMTA7QRC.BIN    current received or rebuilt save
   RMTA7QRD.BIN    reserved receive-difference name
   orig.dat        baseline save
   diff.dat        gzip member containing difference records
```

The [transfer code](../../src/Game/game.cpp) uses `diff.dat` for the
actual difference. The reserved RD name is constructed in preferences.
SC and RC can be opened as [saved games](saves.md).
[The difference layout](network.md#origdat-and-diffdat) explains how
the receiver builds RC from the baseline.

The `game.log` name belongs to [CLogFile](../../include/Game/remote.h).
Its release logging method is empty. `Heroes3.hlp` is handed to
[Windows Help](../../src/Game/kbwin.cpp).

## Editor profiles

The map editor writes `map-editor.toml` and the campaign editor writes
`campaign-editor.toml` in the player's folder. Each editor keeps its own
four most recent files in `files.recent`, newest first. The map editor
also keeps its view, editing options and window placement.

```toml
[files]
recent = ["Maps/Arrogance.h3m", "Maps/Faeries.h3m"]

[view]
grid = true
animation = false
cycling = false

[editing]
autosave_minutes = 5
special_tile_frequency = 4

[window]
width = 1200
height = 900
maximized = false
```

Set `view.zoom` to 0 for full size, 1 for half size or 2 for quarter size.
Set `editing.autosave_minutes` to 0 to turn autosave off. The generated
template shows the allowed range for each of the editing options.

The map editor saves options when you accept the dialog and
[toolbar visibility](../../src/Editor/MainFrame.cpp) when you toggle it.
Both editors save [recent files](../../src/Editor/RecentFiles.cpp)
when the list changes. The map editor saves its window size and position
[on normal exit](../../src/Editor/Main.cpp). After a crash the window may
reopen at its previous size and position. These preferences leave the
H3M unchanged.
