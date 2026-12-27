# The map editor and the campaign editor

Both editors are being rewritten so that they need neither MFC nor Windows
([porting](porting.md)). The original dialogs, rules and names stay; what goes is
MFC and Windows below them.

## Where their pictures and words come from

Neither is in this repository. The editors read both from the player's
installed game, through the library [EditorResources](../include/EditorResources).

```text
installed game
  h3maped.exe     toolbars, cursors, icon, splash picture    EditorPictures.h
  h3ccmped.exe    toolbar, icon, splash picture
  Data/
    H3bitmap.lod  editor.txt, CmpEditr.txt                   EditorTexts.h
```

### Pictures

`installedPictures` finds the editor's program in the folder of the installed
game, in any letter case, and reads the resources out of the file as plain
bytes. It never runs the program and calls nothing of Windows. The result has
every picture that the editor uses, by the number it has in the editor's
`resource.h`:

| | Map editor | Campaign editor |
| --- | --- | --- |
| Toolbars, 16 by 15 pixels for each button | 8, with 75 buttons | 1, with 4 buttons |
| Other bitmaps | 6 | 1 |
| Cursors, 32 by 32 pixels in black and white | 14 | none |
| Icon in 16, 32, 48 and 64 pixels | 1 | 1 |

- **Toolbars.** MFC gave a toolbar the colors of the player's Windows, so that
  the light gray of its bitmap became the color of the buttons. Here that gray
  is transparent. The terrain toolbar has none: its buttons are full squares.
- **Cut-outs.** The arrows of the panner and the check mark of a customized
  object are drawn without the color of their top left pixel. That color is
  transparent here.

If the program is missing, damaged or of another edition, the result is a
sentence that says so, and no picture. The editor then shows buttons with
words. It never makes up a picture.

The known program is the one of GOG's Complete 4.0. Steam's is the same with a
signature at its end. Any other build is taken as well when it has every
picture that the editor asks for, and `EditorPictures::build` tells it apart.
Every Shadow of Death editor does, in all the languages we have it in. The
editors of the first game and of Armageddon's Blade do not: their toolbar of
roads has other buttons.

### Words

The dialogs hold no captions. `editor.txt` and `CmpEditr.txt` have them, one in
each line, and `mapEditorText` and `campaignEditorText` give a line by its
number, counted from 0, through the resource manager. Line 0 is a note to
translators. After it come blocks, one for each dialog, page and menu, and
every block starts with a heading. The editor finds a text by its place alone.

A menu's line has the name of the shortcut behind a tab. The original's own
loaders ([map](../src/Editor/MapEditorText.cpp),
[campaign](../src/CampaignEditor/CampaignEditorText.cpp)) name every single
line, and write the one byte 0x85 as three dots.

`H3ab_bmp.lod` has older files of the same names, with 805 and 147 lines in
other places. Complete never reads those, because it searches `H3bitmap.lod`
first.

| Lines of `editor.txt`, 889 lines | Block |
| --- | --- |
| 2 to 249 | General: messages, words of several dialogs, captions |
| 251 to 257 | Abandoned Mine Properties Dialog |
| 259 to 261 | Army Dialog |
| 263 to 267 | Garrison Properties Dialog |
| 269 to 272 | Artifact Properties General Page |
| 274 | Black Box Properties General Page |
| 276 to 279 | Event Properties General Page |
| 281 to 308 | Black Box Properties Contents Page |
| 310 to 318 | Resource Quantities Dialog |
| 320 to 324 | Edit Secondary Skill Dialog |
| 326 to 327 | Edit Creature Stack Dialog |
| 329 to 336 | Edit Timed Event General Page |
| 338 to 339 | Edit Town Event Buildings Page |
| 341 to 343 | Edit Town Event Creatures Page |
| 345 to 346 | Edit Artifact Dialog |
| 348 to 349 | Edit Rumor Dialog |
| 351 to 353 | Find Dialog |
| 355 to 357 | Flaggable Properties Dialog |
| 359 to 374 | Hero Properties General Page |
| 376 to 378 | Hero Properties Creatures Page |
| 380 to 382 | Secondary Skills Dialog |
| 384 to 391 | Hero Properties Artifacts Page |
| 393 to 406 | Map Specs General Page |
| 408 to 426 | Map Specs Player Specs Page |
| 428 to 432 | Map Specs Teams Page |
| 434 to 438 | Map Specs Rumors Page |
| 440 to 446 | Map Specs Timed Events Page |
| 448 to 478 | Map Specs Special Victory Condition Page |
| 480 to 487 | Map Specs Special Loss Condition Page |
| 489 to 501 | Monster Properties General Page |
| 503 to 511 | Monster Properties Treasure Page |
| 513 to 537 | New Map Dialog |
| 539 to 546 | Options Dialog |
| 548 to 554 | Resource Properties General Page |
| 556 to 560 | Scholar Properties Dialog |
| 562 to 572 | Seer's Hut Properties Dialog |
| 574 to 576 | Shrine Properties Dialog |
| 578 | Sign Properties Dialog |
| 580 to 592 | Town Properties General Page |
| 594 to 596 | Town Properties Garrison Page |
| 598 to 603 | Town Properties Buildings Page |
| 605 to 607 | Town Properties Spells Page |
| 609 to 615 | Town Properties Timed Events Page |
| 617 to 652 | Edit Quest Dialog |
| 654 to 679 | Edit Reward Dialog |
| 681 to 687 | Hero Placeholder Properties Dialog |
| 689 to 690 | Hero Properties Biography Page |
| 692 | Map Specs Artifacts Page |
| 694 to 695 | Map Specs Available Heroes Page |
| 697 to 712 | Random Generator Properties Dialog |
| 714 | Witch Hut Properties Dialog |
| 716 to 717 | Hero Properties Primary Skils Page |
| 719 to 720 | Hero Properties Spells Page |
| 722 | Hero Prototype Properties Artifacts Page |
| 724 | Hero Prototype Properties Biography Page |
| 726 to 728 | Hero Prototype Properties General Page |
| 730 | Hero Prototype Properties Primary Skills Page |
| 732 | Hero Prototype Properties Secondary Skills Page |
| 734 | Hero Prototype Properties Sheet |
| 736 | Hero Prototype Properties Spells Page |
| 738 to 741 | Primary Skills Dialog |
| 743 | Spells Dialog |
| 745 to 746 | Map Specs Secondary Skills Page |
| 748 to 749 | Map Specs Spells Page |
| 751 to 756 | Main Menu |
| 758 to 765 | File Menu |
| 767 to 776 | Edit Menu |
| 778 to 787 | View Menu |
| 789 to 797 | Tools Menu |
| 799 to 812 | Tools\|Terrain Menu |
| 814 to 818 | Tools\|Rivers Menu |
| 820 to 823 | Tools\|Roads Menu |
| 825 to 828 | Tools\|Erase Menu |
| 830 to 844 | Tools\|Objects Menu |
| 846 to 854 | Player Menu |
| 856 to 857 | Help Menu |
| 859 to 870 | Context Menu |
| 872 to 888 | Tools\|Erase Menu (that of the obstacles: the heading is wrong in the file) |

| Lines of `CmpEditr.txt`, 163 lines | Block |
| --- | --- |
| 2 to 51 | General: messages, words of several dialogs, captions |
| 53 to 61 | Campaign Properties Dialog |
| 63 to 65 | Edit Hero Crossover Option Dialog |
| 67 to 89 | Edit Starting Bonus Type Dialog |
| 91 to 93 | Edit Starting Hero Option Dialog |
| 95 to 99 | New Campaign Dialog |
| 101 to 111 | Scenario Properties Crossover Page |
| 113 to 124 | Scenario Properties General Page |
| 126 to 128 | Scenario Properties Prologue Page |
| 130 to 141 | Scenario Properties Starting Options Page |
| 143 to 145 | Main Menu Text |
| 147 to 156 | File Menu |
| 158 to 159 | Edit Menu |
| 161 to 162 | Help Menu |

The words of the status bar and the tips of the toolbars are in two other
files, `editrcmd.txt` and `CmpEdCmd.txt`, a row for each command
([text formats](formats/text.md)).

### Other languages

The [language packs](localization.md) leave out what only the editors read, so
the editors are English in every language. To translate them:

- `tools/language_pack.py` has to take `editor.txt` and `cmpeditr.txt` (its list
  `TEXTS`) and `editrcmd.txt` and `cmpedcmd.txt` (`SPREADSHEETS`), and the names
  that only the editors show: `crgenerc.txt`, `garrison.txt`, `monolith.txt` and
  `towntype.txt` (`TEXTS`).
- The Russian, Polish, French, Czech, German and both Chinese releases have the
  two big files with the lines of Complete, 889 and 163. The Italian and
  Spanish ones have only the first game's `editor.txt` of 651 lines and no
  campaign editor. Their lines have to be matched by the English words, as the
  tool does for the game's own texts.
- The headings must stay as they are in English, or the check of the installed
  files (`tests/editor/resources_installed.cpp`) must leave them out.
- The editors have to select the pack's archive as the game does
  (`ResourceManager::SelectLanguageArchive`), and to show the words in the
  pack's code page.

## The campaign editor's model

See also [campaign files](formats/campaigns.md) and [text exports](formats/editor-text.md).

The library `CampaignModel`
([Model.cmake](../src/CampaignEditor/Model.cmake)) is built with the game on
every system. It opens no window and asks no questions. The windows and
dialogs are still the MFC sources, which nothing compiles.

| Source | Contents |
| --- | --- |
| [Campaign.cpp](../src/CampaignEditor/Campaign.cpp) | The campaign and its scenarios, and the rules: what needs what, which starting options a new map keeps |
| [CampaignFile.cpp](../src/CampaignEditor/CampaignFile.cpp) | Campaigns, scenario maps and text files, from a path or from memory. Failures are exceptions with the editor's own message. |
| [GameMapHeader.cpp](../src/CampaignEditor/GameMapHeader.cpp) | The header of a map |
| [CampaignEditorText.cpp](../src/CampaignEditor/CampaignEditorText.cpp) | The editor's texts, from the game's archives |

The map editor has classes of the same names with other contents, so the two
editors are two libraries.

Of a scenario's map the editor reads only the header: the name, the players
with their towns and heroes, and the heroes who may appear. It keeps the map
file as it is, still packed, and writes the same bytes into the campaign.

There is no command that checks a whole campaign. The editor checks a map when
it becomes a scenario: it must be of a version that the campaign's game reads,
and a human must be able to play it.

### What the round trip proves

`editor_campaign_files` loads each of the 28 campaigns in the two archives of
the installed game, 113 maps in all, saves it and compares the unpacked header
and every map with the file's. 27 campaigns are the same, and even the packed
bytes are. One is an exception:

| Exception | Why |
| --- | --- |
| `Neutral.h3c` in `H3ab_bmp.lod` does not open | It has file version 4. The editor knows 3, 5 and 6 (`kFileVersions`), one for each game, and says that the version is invalid. The file is a draft of `Neutral1.h3c`, the campaign that the game plays. |

The editor would change these files when it saves them. No shipped campaign is
one of them:

- A campaign of version 3, made for Restoration of Erathia, gets two fields of
  version 5 and [does not open again](bugs.md#map-and-campaign-editors).
- A scenario that needs A and B, where B itself needs A, is saved as needing B
  alone.
- A region without a map keeps only its color.
- Whatever follows the last map is left out, such as
  [translations](formats/campaigns.md#translations).

### The other tests

Run them with `ctest -R editor_campaign`. All need `HOMM3_DATA`.

| Test | What it checks |
| --- | --- |
| `editor_campaign_edits` | In each campaign every scenario is taken out and put back, a map is added to each empty region, and every map is replaced by every other one of the campaign. The starting options must fit the new map, and after the changes are undone the file must be the same. The texts go out to a file and come back. |
| `editor_campaign_formats` | Campaigns of versions 3, 5 and 6, written byte by byte in the test, with every kind of starting option and bonus; campaigns cut short; other versions; damaged maps, and maps that nobody can play. |

### Differences from the original

- A damaged file is reported like any other file that is no campaign or no
  map. The original could end or stop responding.
- The text file has the line ends of Windows on every system, and either kind
  is read.

## The map editor

It opens, shows, edits and saves the maps of all three games, and it needs the
installed game for its pictures and words.

```sh
nix build .#map-editor              # Linux: result/bin/heroes3-map-editor
nix build .#map-editor-windows      # result-mapEditor/bin/Heroes III Map Editor.exe
cmake --build --preset linux --target MapEditor     # build/linux/Editor

HOMM3_DATA=/path/to/Heroes3 heroes3-map-editor [MAP]
```

The installed game is found as the game finds it
([porting](porting.md#build-and-run-on-linux)). The browser build has no
editor: the dialogs are not there yet.

| What | State |
| --- | --- |
| New, also random maps; Open, Save, Save As, the last four files, a file dropped on the window; the text of a map out and in | works |
| Three zooms, both levels, grid, passability, animations, the mini map, rulers, panner, wheel and keys | works |
| Terrain, rivers, roads, obstacles, the eraser, with all their brushes | works |
| The 15 palettes of objects: placing, selecting, moving, copying with Ctrl, deleting, cut, copy, paste | works |
| Undo, redo, Find, Validate, Options, repainting the map | works |
| The properties of objects and Map Specifications | A message names the dialog that is missing ([MapViewProperties.cpp](../src/Editor/MapViewProperties.cpp) has every call) |
| Batch Convert, which the original has only as a shortcut without a command | not there |

### How it is made

```text
 +----------------------------------------------------------+
 | TMainFrame   menu, two toolbars                          |
 +----------------------------------------------------------+
 | TMapView, the middle                                     |
 |  +--TMapFrameWnd------------------+ +--TMiniMapWnd-----+ |
 |  |     TTileHRuler                | |                  | |
 |  +---+--------------------------+-+ +------------------+ |
 |  | T | TMapEditWnd              |^| +--TToolkitWnd-----+ |
 |  | V |  the map in a picture    || | | the tool's       | |
 |  | R |  of 15-bit colours       || | | buttons, or      | |
 |  |   |                          |v| | TObjectPaletteWnd| |
 |  +---+--------------------------+-+ |                  | |
 |      |<                        >|   +------------------+ |
 +----------------------------------------------------------+
 | status bar: prompt, object, player, size                 |
 +----------------------------------------------------------+
```

The windows keep the original's classes and logic, over the
[dialog library](dialogs.md) instead of MFC. The map is the original's own
picture in memory, drawn by the model and shown pixel for pixel.
[Program.cmake](../src/Editor/Program.cmake) lists the sources.
[MapEditor.cpp](../src/Editor/MapEditor.cpp) is the application and
[MapView.cpp](../src/Editor/MapView.cpp) carries out the commands.

**The player's files.** The installed game is only read. Saving a map that
belongs to it asks for a file of the player's, in `Maps` of the player's
folder, where the game finds it too.

**Two editors at once.** Only one of them writes the autosave file,
`autosave.h3m` in the player's folder. It holds `autosave.lock` there, which
the system lets go of when the program ends, by a crash too
(`platform::holdFile`). The others look every ten seconds whether they can
have it. The original has a named mutex of Windows for this. An editor that
starts and finds an autosaved map offers it, as the original does.

**The clipboard** has an object as a line of text, `Heroes III map object`,
the version and the bytes that a map file has for it, so two editors can
exchange objects.

### Differences from the original

- While a mouse button is down for a stroke or a moved object, the commands and
  shortcuts rest. In the original an undo at that moment can stop the editor.
- The toolbars stay where they are. They can be hidden, but not moved.
- There is no Windows Help and so no "What's This?", and no splash picture.
- The brushes and types of a tool stand side by side; the original has one in
  each row.
- The editor makes no sounds, where the original had Windows beep.

### Tests

Run them with `ctest -R editor_map_window`. They need `HOMM3_DATA` and use the
real window on SDL's dummy screen, with SDL's events for the mouse and the keys.

| Test | What it checks |
| --- | --- |
| `editor_map_window_pictures` | 13 maps of all versions and sizes, both levels, three zooms, screen by screen: the picture is the one that the model draws in one piece, and the window shows it pixel for pixel. |
| `editor_map_window_session` | A look around in every way there is, then the files: the saved map has the bytes of the model's round trip. |
| `editor_map_window_tools` | Each brush, by the mouse on both levels and two zooms, makes the same map as the model's own call, and undo and redo go back and forth. |
| `editor_map_window_objects` | The same for placing, moving, copying, deleting and the clipboard. |
| `editor_map_window_dialogs` | New maps, a random one, the options, Find, the validation, the autosave and its recovery. |

`homm3_editor_map_window look FOLDER` leaves pictures of the program in a folder.

**Beside the original.** On 2026-12-27 the original `h3maped.exe` ran under Wine
on four maps, on both levels, at the three zooms and with grid and
passability, 32 screens of 698 by 603 pixels of the map in all, and this
editor with a window of the same size. The view stands at the same place after
each zoom. The pixels are the same but for two things:

- Objects with animations stand at a random frame, in the original too. Four
  runs of the original differ from each other at the same objects.
- At the smallest zoom shadows and flags lie where they belong
  ([corrected drawing](porting.md#corrected-drawing)).

## The map editor's model

See also [map files](formats/maps.md) and [text exports](formats/editor-text.md).

The library `EditorModel` ([Model.cmake](../src/Editor/Model.cmake)) is
built with the game on every system. It has the map with its objects, texts
and rules, the validation, undo, the painting operations, random maps, the
files and the saved options. It opens no window and asks no questions.

```text
   EditorWindows                          tests/editor
          |        ^ TMapDoc::TView            |
          v        | what changed              v
   +---------------------------------------------------------+
   | EditorModel                                             |
   |   MapDoc    undo, painting, random maps, autosave       |
   |   MapFile   .h3m files          MapValidation   notes   |
   |   GameMap   the map and its rules                       |
   |   GUIGameObject   objects drawn into a 16-bit picture   |
   |   EditorData      the start: archives, texts, tables    |
   +---------------------------------------------------------+
     GameRules (the game's own objects)  ResourceManager  Platform
```

- [EditorData.h](../include/Editor/EditorData.h) starts it:
  `openEditorData` opens the archives and the texts, `loadEditorTables`
  loads the rest. Then maps can be made.
- [MapDoc.h](../include/Editor/MapDoc.h) is the document. The original's
  asked for file names, showed errors and ran a thread for the autosave.
  Here failures are exceptions whose text is the editor's own message
  ([MapFile.h](../include/Editor/MapFile.h)), and the program calls
  `autosaveAll` when it is idle. The questions are in
  [MapDocDlgs.cpp](../src/Editor/MapDocDlgs.cpp).
- The program says with `setOwnsAutosave` whether the autosave file is this
  document's ([two editors at once](#the-map-editor)).
- The objects draw inside a rectangle of a
  [picture in memory](../include/Editor/T16bppBitmap.h) with 5 bits a
  colour. The check mark of customized objects is a picture in the original
  program; `setCheckMarks` takes it.
- `GameRules` ([src/Game/CMakeLists.txt](../src/Game/CMakeLists.txt)) are the
  tables, the gzip streams and the random map generator that the game and the
  editor share. Both link the same objects.
- A saved map is written beside the old file and then takes its place, as MFC
  does it. A save that fails leaves the old file.

## What the round trip proves

`editor_map_roundtrip` loads each of the 159 scenarios of the installed game
and the tutorial, saves it and compares the bytes before gzip with the
file's. 50 are the same as they are. The others differ in what follows, and
in nothing else; the original editor changes the same things.

| Exception | Files | Why |
| --- | --- | --- |
| The town flags of absent players | 100 | The header has a record for each of the eight players. For one whom nobody may play, the original saves two flags from memory it never set: that a random town is allowed and, in Shadow of Death maps, that the town types are the author's own. This editor saves 0. Nobody reads them. |
| Objects beyond the edge | 12 | `TGameMap::_TImpl` reads an object and drops it if none of its cells lies on the map (`_isOnMap`). Each file has one or two such obstacles right of the map. The count of objects goes down, and in two files a template that a dropped object was the first to use moves back. The test names each object. |
| The order of a backpack | 2 | The model keeps a hero's backpack in the order of the artifacts' numbers (`THeroPrototype::TArtifactContainer` has a multiset). In both Thousand Islands maps one hero has artifact 89 before 86. |

The link ids of heroes, towns and monsters come from the file. Restoration
of Erathia maps have none; a map loaded from one gets new ids, which are not
saved in that format. The frame at which an object's animation starts is
random and is in no file.

The bytes after gzip are the original's too. The editor's writer
([gzinflatebuf.cpp](../src/Game/gzinflatebuf.cpp)) puts ten bytes in front,
`1F 8B 08`, no flags, no time and `0B` for Windows, and compresses with
zlib's default level. For all 160 files it makes the very bytes of the file
from the unpacked map.

## The other tests

Run them with `ctest -R editor_map`. All but the first need `HOMM3_DATA`.

| Test | What it checks |
| --- | --- |
| `editor_map_basics` | The obstacle tool's mask, pictures with a transparent colour, blank texts, replacing a file. |
| `editor_map_validation` | Every map is validated. [The expected notes](../tests/editor/map_validation.txt) name the 16 maps with problems. |
| `editor_map_texts` | The exported texts of each map come back without a change to it, a changed text arrives, and another map's texts are refused. |
| `editor_map_document` | Thirteen kinds of edits, each undone and redone to the byte; new maps of all versions and sizes; damaged files; the autosave and its recovery; the options. |
| `editor_map_random` | Random maps of each version in three sizes. |
| `editor_map_drawing` | Every object of the palette at each zoom: whole, cut by a rectangle and cell by cell, and the hit test against the drawn pixels. |

The notes and the text exports have not been compared with those of the
original program.

## Settings

The options stay where the game keeps its own, in `registry.reg` of the
player's folder, under the original's names
([Editor profiles](formats/settings.md#editor-profiles)).
