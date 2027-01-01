# High scores, preferences and working files

[Format index](README.md) | [Game saves](saves.md) | [Network transfers](network.md)

## HiScore.dat

[The score manager](../../src/Game/hiscore.cpp) initializes the lists
from [CampHigh.txt](text.md), then overlays the bytes it can read from
`Data\HiScore.dat`. A short file leaves the remaining defaults in
place. The writer emits the full array in one call.

```text
   file offset     0                  1100                 2200
                   | campaign[11]     | standard[11]        |
                   +------------------+---------------------+

   record         offset    length
   player name       0        41
   land name        41        41    campaign or map
   padding          82         2
   score            84         4    i32
   days             88         4    i32
   rating           92         4    i32
   cheated          96         1
   padding          97         3
   end             100
```

[HighScoreRec](../../include/Game/hiscore.h) uses Windows structure
alignment. There is no signature or count before the records. The
first standard score is at 1100 + 84 = 1184. The last record begins
at 2100.

The eleventh entry explains the extra 100 bytes per list. A qualifying
score pushes tenth place down to that row. A score outside the top ten
goes directly there, as does a result marked as cheated. Equal scores
stay in their earlier order. A score of -1 marks an empty place.

## Game settings

The game reads `settings.toml` in the [player's folder](../porting.md#game-paths).
Close the game before editing it. The file is UTF-8. You can start with just
the settings you want to change.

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

[ReadPrefs and WritePrefs](../../src/Game/misc.cpp) share a list of numeric
settings and switches. A missing entry uses its default. Switches take
`true` or `false`. The game checks numbers before using them.

| Table | Setting | Range | Default |
| --- | --- | --- | --- |
| `adventure` | `hero_speed` | 1–4 | 2 |
| `adventure` | `enemy_speed` | 2–5 | 3 |
| `adventure` | `scroll_speed` | 0–2 | 1 |
| `combat` | `speed` | 0–2 | 0 |
| `audio` | `music_volume` | 0–9 | 5 |
| `audio` | `sound_volume` | 0–9 | 5 |

`game.language` names a [language pack](../localization.md). An empty
string selects English. The first run tests video playback and saves
its result. The `network` table holds the player's name and system ID.
The game and both editors read [map code pages](../map-texts.md#the-code-page-of-a-map)
by filename. Quote the filename so the dot stays part of the key.

```toml
[map_code_pages]
"arrogance.h3m" = 1251
```

[Settings.cpp](../../src/Platform/Settings.cpp) keeps the parsed file in
memory. The game saves changes when an options dialog closes or a direct
action such as F4 changes a setting. It skips unchanged saves. A save
writes a temporary file beside the old one and replaces it after the
write and close succeed. A crash before that replacement leaves the
previous settings in place. Changes in a dialog that is still open can
be lost.

A syntax error leaves the file untouched. Check the log for the line to
fix, then restart. When the game rewrites the file, it keeps unrelated
entries but drops comments and reformats the text. If two copies of the
game use the same folder, the last save can overwrite the other copy's
changes.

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

[Options](../../src/Editor/Options.cpp) resets an invalid zoom to full
size, an autosave interval over 60 minutes to off and a special tile
frequency above 8 to 4.

The map editor saves options when you accept the dialog and
[toolbar visibility](../../src/Editor/MainFrame.cpp) when you toggle it.
Both editors save [recent files](../../src/Editor/RecentFiles.cpp)
when the list changes. The map editor saves its window size and position
[on normal exit](../../src/Editor/Main.cpp). After a crash the window may
reopen at its previous size and position. These preferences leave the
H3M unchanged.
