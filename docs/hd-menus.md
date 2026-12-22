# HD menus, set-up and saves

What the HD edition changes in the game's menus, the scenario window,
random maps and saved games. Everything here needs the HD data folder
`_HD3_Data` beside the game; without it the game behaves as the engine
does. Settings are read from `_HD3_Data\Settings\sod.ini` (see
[hdoptions.h](../include/Game/hdoptions.h)).

## Scenario window

### Folders

Setting: `UI.Ext.ScenarioMgr.Folders` (on).

The scenario list (New Game) and the saved-game lists (Load, Save) show
the folders inside `Maps` and `Games` as rows at the top of the list,
with a folder icon. Inside a folder the first row is `..`, which goes
back up.

- A click on a folder row, or Enter while it is selected, opens it.
- A folder row shows no map details, and Begin and Load wait for a file.
- Each folder remembers the row last selected in it until the game is
  closed; a folder opened for the first time selects its newest file.
- New Game and the saved-game lists each reopen in the folder of the last
  game started (Load and Save share theirs).
- Saving from the map writes into the folder shown; loading, the
  overwrite question and Del (delete a saved game) work in it.
- Sorting keeps the folders together: first, or last when a column is
  sorted the other way. The size filter keeps them.
- With `Misc.TournamentSaver` on (the default), the Save window opens in
  the folder of the map's saves, `Games\<map name>`, made when missing.
- Folders whose names start with a dot are not listed, nor folders whose
  path is 100 characters or longer. A folder named like a map
  (`old.h3m`) is not read as one.
- In a network game's set-up the lists keep to `Maps` and `Games`.

Files: `_HD3_Data\Common\FM_DirBk.bmp` (the rows' strip) and
`FM_Dir.bmp` (the icon); without them a folder row shows only its name.

### Other changes

- Right-click a map in the list: its title and file name; a saved game:
  its file name.
- The map's name is written in the medium font, as in Scenario
  Information.
- The difficulty last used is chosen again for every map
  (`UI.Ext.ScenarioMgr.Settings`, below). A first start uses Expert (160%).
- The Save name box refuses only the characters Windows does not allow in
  file names (`" * / : < > ? \ |`), whatever key types them. A name is
  still cut at its first `.`.
- Loading a multiplayer game offers no Random Map button.
- On the high-resolution interface (`UI.HiRezCore`, with
  `_HD3_Data\Common\HD_GSelP.bmp`) the window is a 766 x 591 popup with
  a shadow, a little right of the screen's centre, over the menu behind
  it; Scenario Information uses the same picture.

### Remembered choices

`UI.Ext.ScenarioMgr.Settings` in `sod.ini` holds the window's choices as
a list of numbers, written when a game starts:

| Place | Choice | Fresh installation |
| --- | --- | --- |
| 0 | difficulty, 0 (Easy) to 4 (Impossible); written for every game, a loaded one included | 3 |
| 1 | random map size: 36, 72, 108 or 144 | 72 |
| 2 | random map levels, 1 or 2 | 2 |
| 3 | human players, 1 to 8, -1 random | 2 |
| 4 | computer players, 0 to 7, -1 random | 0 |
| 5 | water: 0 none, 1 normal, 2 islands, 3 random | 0 |
| 6 | monsters: 0 weak, 1 normal, 2 strong, -1 random | 2 |
| 7 | random map template, by its place in the list | 0 |
| 8-10 | unused, written as 0 | |
| 11-13 | road types allowed: dirt, gravel, cobblestone (0 or 1) | 1, 1, 1 |

Places 1 to 6 are written only when a random map starts. A value the
window cannot show counts as the fresh installation's.
