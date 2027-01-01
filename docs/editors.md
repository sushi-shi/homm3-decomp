# The map editor and the campaign editor

The [map editor](#the-map-editor) and the [campaign editor](#the-campaign-editor)
run on Linux, on Windows and [in the browser](#in-the-browser), and need no MFC
and no Windows below them ([porting](porting.md)). They have the original's
dialogs, rules and names. The Mac's build has them too, but nobody has tried that
yet. There Command does what Ctrl does elsewhere, and the menus say so.

Their windows are drawn with Dear ImGui and the font Source Sans 3. The
[licences of both](dialogs.md#the-font-and-dear-imgui) go with every copy.

## Where their pictures and words come from

Neither is in this repository. The editors read both from the player's
installed game.

```text
installed game
  h3maped.exe     toolbars, cursors, icon, splash picture    EditorPictures.h
  h3ccmped.exe    toolbar, icon, splash picture
  Data/
    H3bitmap.lod  editor.txt, CmpEditr.txt                   MapEditorText.cpp, CampaignEditorText.cpp
```

### Pictures

`installedPictures` ([EditorPictures.h](../include/EditorResources/EditorPictures.h))
finds the editor's program in the folder of the installed game, in any letter
case, and reads the resources out of the file as plain bytes. It never runs the
program and calls nothing of Windows. The result has every picture that the
editor uses, by the number it has in the editor's `resource.h`:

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
picture that the editor asks for. Every Shadow of Death editor has them, in all
the languages we have it in. The editors of the first game and of Armageddon's
Blade have not: their toolbar of roads has other buttons.

### Words

The dialogs hold no captions. `editor.txt` and `CmpEditr.txt` have them, one in
each line, and the original's own loaders
([map](../src/Editor/MapEditorText.cpp),
[campaign](../src/CampaignEditor/CampaignEditorText.cpp)) give every line a name.
Line 0 is a note to translators. After it come blocks, one for each dialog, page
and menu, and every block starts with a heading. The editor finds a text by its
place alone, counted from 0.

A menu's line has the name of the shortcut behind a tab. The loaders write the
one byte 0x85 as three dots.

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

The texts of a map are bytes of a code page, and a map does not say of which. The
originals took the page of the player's Windows. These editors
([TextCodePage.h](../include/Editor/TextCodePage.h)) take, in this order:

1. for a map or campaign that is opened, the page that
   [the game takes for it](map-texts.md#the-code-page-of-a-map): the one that
   its section or its `.lang` file names, the one that the player chose in the
   game, or the one that its letters point to;
2. for a new one, and one that does not tell, the page of the system's
   language: 1250 for Polish, Czech, Slovak, Hungarian, Slovenian, Croatian,
   Romanian and Albanian, 1251 for Russian, Ukrainian, Belarusian, Bulgarian,
   Serbian, Macedonian and Kazakh, and 1252 for all others.

A new campaign takes the page of the first map in it that tells one. All texts on
the screen are in that one page, those of the installed game too.

- Only letters of the page can be typed. A text in another one, such as a Russian
  name in an English map, shows wrong letters, and its bytes stay as they are.
- The dialogs know the pages 1250, 1251 and 1252, and their font has every
  letter of the three. It has no Chinese. The texts of a Chinese map, and of
  one in UTF-8, show as letters of 1252. They stay as they are unless they are
  edited.
- The name of a file shows question marks for letters that the page lacks. A
  campaign keeps the name of a map in the page, as the original did, and
  "Refresh Scenario Maps" finds it as long as the page has all its letters.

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
  (`ResourceManager::SelectLanguageArchive`), and to show its words in the
  pack's code page while a map has another.

## In the browser

The editors are pages beside the game's, `heroes3-map-editor.html` and
`heroes3-campaign-editor.html` ([how to build and open them](porting.md#the-browser)).
They are the same programs with the same windows.

```text
 the computer                       the browser's own store
 +-------------+  From this         +-----------------------+
 | Gem.h3m     |  computer...       | My maps               |  New Game
 |             | -----------------> |   Gem.h3m             | ----------> the game's
 | Downloads/  |  Save and download |   Gem 2.h3m           |             list of
 |   Gem 2.h3m | <----------------- |   autosave, settings  |             scenarios
 +-------------+                    +-----------------------+
```

- **Start** with the button, or choose the folder of your game if the page has no
  packaged one. The pictures of the toolbars and the cursors come from
  `h3maped.exe` and `h3ccmped.exe` in that folder. Without them the buttons
  have words.
- **Open** shows "My maps", what you saved in the browser, and "[Installed maps]".
  "From this computer..." chooses a file of the computer, and a file can be
  dropped on the page. Both open a copy among your maps, and the editor asks before
  that replaces another file. The file on the computer stays as it is.
- **Save** keeps the file in the browser, where the game's page finds it at once.
  "Save and download" in "Save As" gives the computer a copy as well. The files
  stay until you clear the site's data in the browser. The page has no other way
  to delete one.
- **Leaving** with unsaved changes makes the browser ask first. The autosave works
  as elsewhere: switch it on in the options, and the next visit offers the map.
- **Ctrl+C and Ctrl+V** share texts with the computer. Paste in the menu knows
  only what was copied in the page, as a browser gives a page the clipboard only
  for the keys. A page that comes over plain http from another computer can
  paste but not copy to the computer.
- **Several tabs** can be open. The lock that keeps two map editors from one
  autosave file is the browser's (Web Locks). A page that comes over plain http from
  another computer has none, and there each map editor writes the autosave.

The map editor reads 31 MB of the installed game before its window is there, the
campaign editor 13 MB. With the server on the same computer that takes about half a
second in a headless Chromium, and up to three on a busy one.

### Tests in the browser

| Test | What it checks |
| --- | --- |
| `editor_page_map`, `editor_page_campaign` | On Linux: the steps of a player in [map.steps](../tests/editor/pages/map.steps) and [campaign.steps](../tests/editor/pages/campaign.steps), with the mouse and the keys on SDL's dummy screen. A shipped map or campaign is opened, changed and saved. They leave the file and seven pictures of the window. |
| `browser_map_editor`, `browser_campaign_editor` | The same steps in the page, by the mouse and the keys of a headless Chromium ([editor-test.mjs](../web/test/editor-test.mjs)). The file must have the same bytes as on Linux. The pictures must be the same pixel for pixel when the page draws with SDL's software renderer. With WebGL, the usual one, up to 3.3% of the pixels differ: letters stand up to a pixel to the side, and thin frames are crisper. Then what only a page has: a file from the computer and a download, the question before leaving, the clipboard, a dropped file, the next visit with its files and settings, a chosen folder, pages of other sizes, and for the map editor the autosave and a second tab. |

`HOMM3_WEB_REFERENCE` names the Linux build's `tests/gameplay`, and the editors' tests
look beside that folder for what the Linux tests left. Without it nothing is compared.

## The campaign editor

It makes and changes campaigns: which map is played in which region, what must be
won before, the prologues and epilogues, what the heroes keep, and what the
player can choose at the start.

```sh
nix run .#campaign-editor                   # Linux, with a new campaign
nix run .#campaign-editor -- Mine.h3c       # with that one
nix build .#campaign-editor-windows         # result-campaignEditor/bin/Heroes III Campaign Editor.exe
cmake --build --preset linux --target CampaignEditor    # build/linux/CampaignEditor
heroes3-campaign-editor Mine.h3c --save-picture mine.png   # a picture of its window, which then closes
```

The builds for the [Mac](porting.md#the-mac) and for
[Windows without Nix](porting.md#windows) make it with the game.

It finds the installed game as the game does, by `HOMM3_DATA`, by the last
choice or in the usual places, and otherwise asks for its folder. Campaigns are
saved in `Maps` of the player's folder, where the game offers them. The game's
own campaigns are inside its archives, and the editor cannot open them there.
`HOMM3_USER_DATA` names another player's folder.

```text
 CampaignEditor.cpp     the start, and the commands New, Open and recent files
   MainFrame.cpp        menu, toolbar, status bar
     CampaignView.cpp     the properties of the campaign and of a scenario
       CampaignMapWnd.cpp   the map: a click selects a region
   CampaignDoc.cpp      the open campaign: Save, export, import
                        *Dlg.cpp, *Page.cpp, ScenarioPropsSheet.cpp   dialogs
                        Resources/                                    their tables
```

All commands, dialogs and windows of the original are there but these:

- **Help.** Windows Help is gone, and with it the Help buttons, the F1 key and
  "Help Topics".
- **File types.** The editor does not make itself the program that opens `.h3c`
  files. It opens one that is dropped on its window or named on the command line.

### Differences from the original

- The dialogs open inside the editor's window, so that is larger than the map.
- The files of scenario maps are refreshed from and exported to `Maps` as long
  as no campaign was opened from another folder. The original took the
  current folder of Windows, which is the same one.
- A map of `Maps` that is exported again does not replace the installed one. It
  goes to the player's folder.
- A campaign can have a movie, an artifact or a hero that the lists do not offer,
  if another program made it. Its dialog then shows nothing for it, and OK keeps it.
  The original stopped responding.
- A campaign with a number that no table of the editor has, such as artifact 200,
  is refused as damaged. The original read beyond the table, and could crash.
- An "&" in the name of a map is shown.

One campaign was compared with the original running under Wine: the part of the
map that the original's window shows is the same pixel by pixel, and the five
pages of one scenario show the same contents.

### Kept as it was

The editors have these mistakes of the originals, and a build with
`HOMM3_FIX_BUGS` has [none of them](optional-fixes.md#editors).

- **Cancel opens a new one.** Open another campaign or map while this one has
  changes, and press Cancel at the question whether to save it. The editor asks
  again, and any other answer than a second Cancel opens a new one.
- **A file that cannot be opened** leaves a new campaign or map, not the one that
  was open before. If that has changes that are not saved and the file cannot be
  read at all, the editor asks again here, too.
- **Recent files.** A file that is gone stays in the list. One that the player
  chose, and then did not open because of that question, leaves it.
- **The recovered map** of the map editor does not count as changed. Closed
  without Save As it is lost.

### Its tests

Run them with `ctest -R campaign_app`. All need `HOMM3_DATA` and none a display.

| Test | What it checks |
| --- | --- |
| `campaign_app_unchanged` | Each of the 27 campaigns is opened, and OK is pressed in its properties, on every page of every scenario and in the dialog of every starting option. The saved file must be the same, byte for byte once unpacked. There is no exception: the lists offer every value that the campaigns have. |
| `campaign_app_edits` | The same campaigns are changed through the controls: every field of the dialogs, each of the eight kinds of bonus, crossover choices, starting heroes and prerequisites. The file is saved, loaded again and compared with a campaign that got the same changes without the dialogs. With Cancel in place of OK nothing may change. |
| `campaign_app_commands` | The commands of the menus with their questions and files, and the recent files; a campaign in Russian with a map whose file has a Russian name |
| `campaign_app_window` | The window on SDL's dummy screen: clicks on regions, menus, shortcuts, tips, and every dialog drawn with real data. Started by hand with a second folder, it writes a picture of each there. |

## The campaign editor's model

See also [campaign files](formats/campaigns.md) and [text exports](formats/editor-text.md).

The library `CampaignModel`
([Model.cmake](../src/CampaignEditor/Model.cmake)) is built with the game on
every system. It opens no window and asks no questions.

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

### Differences of its files

- A damaged file is reported like any other file that is no campaign or no
  map. The original could end or stop responding.
- The text file has the line ends of Windows on every system, and either kind
  is read.

## The map editor

It opens, shows, edits and saves the maps of all three games, and it needs the
installed game for its pictures and words.

```sh
nix run .#map-editor                        # Linux, with a new map
nix run .#map-editor -- Mine.h3m            # with that one
nix build .#map-editor-windows              # result-mapEditor/bin/Heroes III Map Editor.exe
cmake --build --preset linux --target MapEditor         # build/linux/Editor
```

It finds the installed game and the player's folder as the
[campaign editor](#the-campaign-editor) does.

| What | State |
| --- | --- |
| New, also random maps; Open, Save, Save As, the last four files, a file dropped on the window; the text of a map out and in | works |
| Three zooms, both levels, grid, passability, animations, the mini map, rulers, panner, wheel and keys | works |
| Terrain, rivers, roads, obstacles, the eraser, with all their brushes | works |
| The 15 palettes of objects: placing, selecting, moving, copying with Ctrl, deleting, cut, copy, paste | works |
| Undo, redo, Find, Validate, Options, repainting the map | works |
| The properties of every object, and Map Specifications ([MapViewProperties.cpp](../src/Editor/MapViewProperties.cpp) opens them) | works |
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
- An underground that Map Specifications deleted can come back with undo and be
  looked at. The original then shows nothing there, and painting obstacles
  crashes it.
- The autosaved map goes once the map is saved. The original kept it until it
  ended, and offered the older map after a crash.
- The recovered map never has the name of another file. In the original, a map
  that was open before gave its name to it, and Save wrote over that file.
- The toolbars stay where they are. They can be hidden, but not moved.
- There is no Windows Help, and so no Help buttons and no "What's This?".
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
| `editor_map_window_properties` | For one object of each kind that has properties: a double click and the context menu open them, OK makes the same map as the model's setter, undo, redo and the saved file follow, and Cancel changes nothing. The same for the map's name and for an underground that Map Specifications deletes. |
| `editor_map_window_dialogs` | New maps, a random one, the options, Find, the validation, the autosave and its recovery, and a map in Russian. |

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
     GameTables, GameRules (the game's own objects)  ResourceManager  Platform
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
- `GameTables` ([src/Game/CMakeLists.txt](../src/Game/CMakeLists.txt)) are the
  tables and the gzip streams that the game and both editors share, and
  `GameRules` the random map generator, which only the campaign editor lacks.
  All link the same objects.
- A saved map is written beside the old file and then takes its place, as MFC
  does it. A save that fails leaves the old file. A symbolic link stays, and the
  file that it points to is written. The file keeps its permissions.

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

## The dialogs of heroes, armies, skills and spells

The library `EditorDialogsHeroes` ([DialogsHeroes.cmake](../src/Editor/DialogsHeroes.cmake))
has these dialogs over the [dialog library](dialogs.md), with the original's
classes and rules. The dialogs of towns, monsters, events and quests use the
panels and the pickers too.

| For | Class | Opened with |
| --- | --- | --- |
| A hero of the game's, on the map or visiting a town | `TNonRandomHeroPropsSheet` | the map, the level and the object; whether other owners are offered, which a town's visitor has not |
| A random hero | `TRandomHeroPropsSheet` | the same |
| A prisoner | `TPrisonPropsSheet` | the map, the level and the object |
| A hero placeholder | `THeroPlaceholderPropsDlg` | the same |
| A hero's definition in the map's specifications | `THeroPrototypePropsSheet` | the map and the hero |
| Panels in a page | `TArmyDlg`, `TArtifactsDlg`, `TPrimarySkillsDlg`, `TSecondarySkillsDlg`, `TSpellsDlg` | the page; `TArmyDlg` is made first and put into the page with `create` |
| Pickers | `TSelectHeroClassDlg`, `TSelectArtifactDlg`, `TEditArtifactDlg`, `TEditCreatureStackDlg` | what they offer |

`run()` of the first five changes the map when OK is pressed and something
is different; `wasModified()` says so.

`ctest -R editor_dialogs_heroes` runs the tests, all with `HOMM3_DATA`:

| Test | What it checks |
| --- | --- |
| `editor_dialogs_heroes_maps` | OK changes nothing: 755 heroes, prisoners and visiting heroes, 204 placeholders and 1,734 definitions of heroes in the 160 maps and the 113 maps of the campaigns are opened, with every page and every artifact's editor, and each map is saved as before. No dialog corrects a value of a shipped map. The scenarios have no placeholder, only the campaigns do. |
| `editor_dialogs_heroes_edits` | Every kind of field is changed on a small map, in the three versions of a map where they differ. With Cancel the map stays the same, with OK it has what was entered. |
| `editor_dialogs_heroes_captions` | The captions fit, with heroes of the installed maps. `homm3_editor_dialogs_heroes pictures FOLDER` writes a picture of each page. |

Three [errors of the original](bugs.md#map-and-campaign-editors) are kept unless
the build has [the fixes](optional-fixes.md#editors) that exist for some, and
`editor_dialogs_heroes_edits` shows them: the custom spells that are lost, the OK
button that lets an empty army through, and another hero's experience.

## The dialogs of towns, dwellings and small objects

`EditorDialogsTowns` ([DialogsTowns.cmake](../src/Editor/DialogsTowns.cmake))
has the properties of towns with their timed events, random dwellings, mines
and all else that a player can flag, garrisons, abandoned mines, the Grail,
shrines, signs and bottles, witch huts and scholars. The sheet of a map's own
timed events is there too, because a town's event has the same pages.

| For | Class | Opened with |
| --- | --- | --- |
| A town | `TTownPropsSheet` | the map, the level and the object |
| A random dwelling; one of a fixed level | `TRandomGeneratorPropsDlg`, `TRandomlyAlignedGeneratorPropsDlg` | the same |
| A random dwelling of a fixed town | `TRandomlyLeveledGeneratorPropsDlg` | the object |
| A garrison, a witch hut | `TGarrisonPropsDlg`, `TWitchHutPropsDlg` | the object and the map's version |
| The others | `TFlaggablePropsDlg`, `TAbandonedMinePropsDlg`, `THolyGrailPropsDlg`, `TShrinePropsDlg`, `TSignPropsDlg`, `TScholarPropsDlg` | the object |
| A timed event of the map | `TEditTimedEventSheet` | the players on the map, its version and the event; `getEvent()` has the result |

`run()` changes the map or the object when OK is pressed, and `wasModified()`
says whether something is different.

| Test | What it checks |
| --- | --- |
| `editor_dialogs_towns_unchanged` | OK in every dialog of these objects, after a look at each page and each timed event, leaves the 160 maps and the 113 of the campaigns as they were. |
| `editor_dialogs_towns_rewritten` | One thing is changed in each object, which changes that many bytes of the map, and changed back, which gives the map's own bytes. |
| `editor_dialogs_towns_edits` | A scripted player changes each kind of field, once with Cancel and once with OK. |
| `editor_dialogs_towns_captions` | Every text in these dialogs fits, for all these objects. |

`homm3_editor_dialogs_towns pictures FOLDER` writes a picture of each dialog
and page with what a map has in it.

An [error of the original](bugs.md#map-and-campaign-editors) is kept unless the
build [fixes it](optional-fixes.md#editors): what a town's
new owner undoes. `editor_dialogs_towns_edits` shows it. Three things differ:

- The garrison page of a town keeps a reference to the army it shows. The
  original's led into memory that was freed if the visiting hero was edited
  before the page first opened. Here it is the army of the map as it was.
- The page of an event's resources has no frame. The original's was behind the
  panel, which has the same size.
- The message that no hero is left comes without a beep.

## The dialogs of seer's huts and quest guards

`EditorDialogsQuests` ([DialogsQuests.cmake](../src/Editor/DialogsQuests.cmake))
has the properties of both, and the editors of a quest and of a reward, which
the properties open.

| For | Class | Opened with |
| --- | --- | --- |
| A seer's hut, a quest guard | `TSeersHutPropsDlg`, `TQuestGuardPropsDlg` | the map, the level and the object |
| A quest | `TEditQuestDlg` | the quest, or `NULL`, and the map; `getQuest()` has the result |
| A reward | `TEditRewardDlg` | the reward, or `NULL`, and the map's version; `getReward()` has the result |

`run()` of the first two changes the map when OK is pressed and something is
different, and `wasModified()` says so.

| Test | What it checks |
| --- | --- |
| `editor_dialogs_quests_unchanged` | The 414 huts and 194 guards of the 160 maps and the 113 of the campaigns are opened, with their three texts, their quest, their reward and every artifact and creature that a quest asks for. OK everywhere leaves each map as it was. No dialog corrects a value of a shipped map. |
| `editor_dialogs_quests_rewritten` | One thing is changed in each object that has a quest, which changes that many bytes of the map, and changed back, which gives the map's own bytes. |
| `editor_dialogs_quests_edits` | Every kind of quest and of reward, deadlines and the three texts are entered on a small map, with Cancel and with OK. No shipped map has a deadline, and none gives luck. |
| `editor_dialogs_quests_captions` | Every text in these dialogs fits, for all these objects. |

`homm3_editor_dialogs_quests pictures FOLDER` writes a picture of each dialog and
page with what a map has in it.

Two [errors of the original](bugs.md#map-and-campaign-editors) are kept unless
the build has [the fixes](optional-fixes.md#editors) that exist for some, and
`editor_dialogs_quests_edits` shows them: the eighth creature of a quest, and the
blank text that OK accepts. Two things differ:

- A quest or a reward can have a hero, an artifact, a spell or a creature that the
  lists do not offer, if another program made the map. Its page then shows nothing
  for it, and OK keeps it. The original stopped responding.
- The field with the description of the quest is a little higher, so that four
  lines are in sight, as with the original's smaller letters. It scrolls to the rest.

## The map's specifications

`EditorDialogsSpecs` ([DialogsSpecs.cmake](../src/Editor/DialogsSpecs.cmake))
has the sheet behind Tools|Map Specifications, `TMapSpecsSheet`, with its eleven
pages, the 16 panels of the special victory and loss conditions, and the dialog of
a rumor, `TEditRumorDlg`. The sheet gets the map and how often special tiles
appear, `TMapDoc::getSpecialTileFrequency()`. `run()` changes the map when OK is
pressed.

After Cancel the map is as it was, but `wasModified()` can be true. The
original's command goes by that alone, so it marks the map as changed.

| Test | What it checks |
| --- | --- |
| `editor_dialogs_specs_unchanged` | OK leaves the 160 maps and the 113 of the campaigns as they were, after a look at every page, player and panel, and OK in every rumor, every timed event and the definition of a hero. There is one exception, Lord Haart. |
| `editor_dialogs_specs_rewritten` | One thing is changed on each page that has something to change, for every player, rumor and event. That changes as many bytes of the map, and changed back it has its own bytes. |
| `editor_dialogs_specs_reshaped` | After a look at every page each map is made one of Shadow of Death and loses its underground or gets one. It then comes back the same from its file. |
| `editor_dialogs_specs_edits` | A scripted player changes everything on each page and sets each of the eleven victory and three loss conditions, once with Cancel and once with OK. Each map is then loaded from its file. |
| `editor_dialogs_specs_captions` | Every text fits, for all these maps. |

`homm3_editor_dialogs_specs pictures FOLDER` writes a picture of each page and
panel.

**Lord Haart.** In 218 of the 224 maps for the two expansions, OK makes him
available once the heroes' page was in front. The other six have him on the map.
This and four more [errors of the original](bugs.md#map-and-campaign-editors) are
kept, and `editor_dialogs_specs_edits` shows them. Two things differ:

- OK can delete the underground and give the map a main town or a condition in
  it. The original then read freed memory when it saved the map. Here they go
  with the underground.
- A map of another program can have a condition that the lists do not offer. The
  original stopped responding. Here the panel shows nothing for it. OK keeps it,
  or removes it if its town, hero or monster is not on the map.

## The dialogs of events, boxes, monsters and treasure

`EditorDialogsEvents` ([DialogsEvents.cmake](../src/Editor/DialogsEvents.cmake))
has the properties of events, Pandora's boxes, monsters, artifacts, spell
scrolls and resources.

| For | Class | Opened with |
| --- | --- | --- |
| An event | `TEventPropsSheet` | the object, the players on the map and the map's version |
| A Pandora's box | `TBlackBoxPropsSheet` | the object and the map's version |
| A monster, also a random one | `TMonsterPropsSheet` | the same |
| An artifact, also a random one | `TArtifactPropsSheet` | the same |
| A spell scroll | `TSpellScrollPropsSheet` | the same |
| A resource, also a random one | `TResourcePropsSheet` | the same |

`run()` changes the object when OK is pressed, and `wasModified()` says
whether something is different. All but the monster's sheet have the page of
guardians, `TTreasurePropsGuardiansPage`. An event is a box that opens by
itself, so both have the page of contents, `TBlackBoxPropsContentsPage`, with
a panel for each of ten categories.

| Test | What it checks |
| --- | --- |
| `editor_dialogs_events_unchanged` | OK leaves the 160 maps and the 113 of the campaigns as they were, after a look at every page, every category and the dialog of every skill, artifact, spell and stack in the contents: 821 events, 75 boxes, 20,975 monsters, 5,652 artifacts, 128 scrolls and 41,942 resources. No value of a shipped map is corrected. |
| `editor_dialogs_events_rewritten` | Something is changed on every page of all these objects. The saved map is the one that the model makes with the same changes, and changed back it has the map's own bytes. |
| `editor_dialogs_events_edits` | A scripted player changes each kind of field, once with Cancel and once with OK. |
| `editor_dialogs_events_captions` | Every text in these dialogs fits, for all these objects. |

`homm3_editor_dialogs_events pictures FOLDER` writes a picture of each page
and dialog with what a map has in it.

An [error of the original](bugs.md#map-and-campaign-editors) is kept unless the
build [fixes it](optional-fixes.md#editors), and
`editor_dialogs_events_edits` shows it: the quantity 0 undoes the page's other
changes. One thing differs. Another program can put a value into a map that the
dialogs do not offer, such as a morale of 5 or a spell book that a monster
guards. The dialog then shows no choice, and OK keeps the value. The original
stopped responding or read beyond its table.

## Settings

The map editor saves its options, layout and recent files in
`map-editor.toml` in the player's folder. The campaign editor keeps
its recent files in `campaign-editor.toml`. Both save changes as they
happen so the player can close a browser tab at any time.
[Editor profiles](formats/settings.md#editor-profiles) shows an example.
