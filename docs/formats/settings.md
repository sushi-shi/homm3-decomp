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

[ReadPrefs and WritePrefsToRegistry](../../src/Game/misc.cpp) use named
Windows registry values. [The in-memory preferences](../../include/Game/prefs.h)
also contain derived fields. Reading that structure as a file would
lose the value names and their types.

```text
   HKEY_LOCAL_MACHINE
     SOFTWARE
       New World Computing
         Heroes of Might and Magic\xAE III
           1.0
             Music Volume          REG_DWORD
             Show Route            REG_DWORD
             Unique System ID      REG_SZ
             Network Default Name  REG_SZ
             AppPath               REG_SZ
             CDDrive               REG_SZ
             ...
```

Here `\xAE` denotes a single byte in the Windows name. The numeric
preferences include the remaining sound levels, speeds, combat and
interface switches, video options and window coordinates. The reader
uses four bytes for a DWORD. The multi-value key has no fixed order.

```text
   CheckConfigFile           accepted values      fallback
   Walk Speed                2..5                 3
   Computer Walk Speed       1..4                 2
   Window Scroll Speed       0..2                 1
   Combat Speed              0..2                 0
   Music Volume              0..9                 5
   Sound Volume              0..9                 5
```

Many switches keep only bit 0. For example, a stored Show Route value
of 2 becomes off. The two last-volume values are set to the current
volumes during this check.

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
Its release logging method is empty. The lobby's `Heroes3.icd` is an
[application registration name](../../src/Game/remote.cpp), and
`Heroes3.hlp` is handed to [Windows Help](../../src/Game/kbwin.cpp).

## Editor profiles

[The map editor](../../src/Editor/MapEditor.cpp) and
[the campaign editor](../../src/CampaignEditor/CampaignEditor.cpp)
each give MFC a profile name under New World Computing. MFC manages
the recent-file lists. The map editor additionally reads these entries.

```text
   Settings   Zoom   Grid   Passability   Animation   Cycling
              Autosave   SpecialTileFreq                    integers
   Layout     WindowPlacement      Windows WINDOWPLACEMENT bytes
              ControlBars          MFC archive of CDockState
```

[Options](../../src/Editor/Options.cpp) resets an invalid zoom to full
size, an autosave interval over 60 minutes to off and a special tile
frequency above 8 to 4. [The main frame](../../src/Editor/MainFrame.cpp)
saves the dock state separately from window placement. These values
affect the editor window and leave the H3M unchanged.
