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
  Its size is shown as "All". In the saved-game lists it lights a
  difficulty that means nothing: as in the HD mod, that of the game the
  program had when it first showed a list (Easy just after the start).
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

## Lists and text boxes

These hold in every window, not only in the menus.

- The **mouse wheel** moves every scroll bar that is level with the
  pointer, one step a notch: the scenario and saved-game lists with the
  pointer over their rows, long messages, the number to buy or split, the
  options' sliders. Two scroll bars side by side, such as the scenario
  list's and the description's, both move.
- Typed characters follow the player's **keyboard layout**, Caps Lock and
  the right Alt key included, where the game knows only the American
  layout. Cyrillic letters are typed in code page 1251, others in the
  code page of HD's language file. An accent key followed by a letter
  types the plain letter. Number pad digits type digits.
- In a text box (`UI.Ext.TextEditBox`, always on):

| Key | What it does |
| --- | --- |
| Ctrl+C, Ctrl+Insert | Copy the whole text. |
| Ctrl+V, Shift+Insert | Paste the clipboard's first line at the cursor. What no longer fits is cut from the end of the text. The Save name box leaves out the characters it does not take. |
| Ctrl+Backspace | Delete the word before the cursor. |
| Ctrl+Left, Ctrl+Right | Go to the start of the word, or of the next one. |
| Click | Put the cursor in front of the character clicked. |

- The chat box of a network game's scenario window keeps the arrow and
  page keys; they move the scenario list only while it is closed.
- A click on a closed chat line (adventure map, battle, exchange window)
  does nothing. In the original it gave the line the keyboard without
  opening it, and the game's keys stopped working until Tab or Esc.

## Random maps

### Template

The random map panel has a **Template** box above the map size. A click
opens the list of templates: the game's own (`Default`) first, then every
folder of `_HD3_Data\Templates` that holds an `rmg.txt`, by name, those
named `{[HotA]} ...` right after `Default`. A folder's file is read as
the game reads its own `rmg.txt`; when it holds several templates the
generator draws among those that fit, as with the game's file. The list
is read once per game session: a template added while the game runs
appears after a restart.

Each entry shows the most human players a template of the folder has
and the map sizes it fits, for example `Jebus Cross (4p; M - XL+U)`
(S, S+U, M, M+U, L, XL, L+U, XL+U; islands double a template's sizes,
so the list changes when Islands is chosen).

Choosing a template, and changing the size, the underground level or a
fixed player count afterwards, keeps the map within it: the map grows to
the template's smallest size or shrinks to its largest, the underground
level coming or going first, and a fixed number of human or computer
players larger than the template holds goes down. A template that fits
no size turns Islands off, or leaves Begin disabled.

The choice is remembered by its place in the list
(`UI.Ext.ScenarioMgr.Settings`, place 7): adding a folder before it
changes the template chosen.

### Roads

**Road Type** has a box for dirt, gravel and cobblestone. A new map has
one kind of road, drawn among the kinds checked; with none checked it has
no roads. Remembered in places 11 to 13. As in the HD mod the draw is
made at every **Begin**, for a scenario and a saved game too, with one
number of the game's random sequence. The computer players' towns take the
next numbers, so they differ from the game's without the folder for the
same sequence. The generator no longer draws the road itself and takes one
number fewer from its own sequence, so a map differs from the game's from
that point.

### Teams

The two team rows are gone; the computer players move up, and **Team
Alignments - Setup...** opens a dialog with a row per team and a column
per colour in play. A click on a cell puts that colour in that team; OK
(Enter) keeps the result, Cancel (Esc) drops it. The ally and enemy flags
of the window show the teams. Every random map is written with eight
teams, each colour's own number. The teams are not remembered: each time
the window opens every player is alone.

### Names

Every new random map is kept as its own file,
`random_maps\<players> <YYYY.MM.DD HH;MM> <template>.h3m` (the time in
UTC; the players are the local player outside multiplayer, else every
human, joined by `,`), instead of the game's rotation of
`random_map_1.h3m` to `random_map_15.h3m`. The map's name has the same
parts, with marker characters between them that are not drawn, so the
players' names run together. A map made by the same players with the
same template in the same minute replaces the earlier one.

### HD+ generator

With `HD+` on (the default) the generator:

- gives a zone without a town type the creatures of one of its terrain's
  towns, or neutral creatures one time in ten (the game's rule could also
  draw Castle or no town for most terrains);
- lets witch huts teach every secondary skill but Navigation, Leadership
  and Necromancy (the game: the first sixteen skills but Navigation and
  Necromancy);
- takes its seed from the time of generation (UTC, to the second, with
  the year), shows another seed near it in the map's description, and
  hides the real one after the description's end;
- names in the description the towns chosen for the players (the game names
  the town that has the player's number: Castle for red, Rampart for blue);
- leaves some objects out:

| Map | Left out |
| --- | --- |
| every size | keymaster's tents given as treasures, each with a border guard in front of another treasure; the tents and border guards of the template's own connections stay |
| small and medium, with an underground or not | also obelisks, cartographers, hill forts and trading posts |

  The HD mod shows its tournament rules at Begin and there offers to leave
  obelisks, cartographers and hill forts out of larger maps too, and more;
  this game has none of these rules.
- writes two mirrored levels from some templates (below).

The same choices and seed give the same map as in the HD mod, to the last
byte of the file. One seed also gives one map: with water or an
underground the original drew a number more or less by what the memory held
before, so that its maps could differ.

### Mirrored maps

With `HD+` on, a template whose name in the Template box begins with
`_mir`, `mir`, `mt` or `h` and a digit gives a mirrored map: `mt_Diamond`,
`mt_Skirmish` and `h3dm1` among the HD mod's own. Half the players live on
the surface and half underground, where the same land lies once more with
everything in the same place. Nothing is turned round or flipped.

The set-up window works in pairs: red with blue, tan with green, and so on.

- The numbers of human players and of computers are even; an odd or random
  number of humans, an odd number of computers and the underground's button
  do nothing. Half the players make the template's zones, so it needs to
  hold only half of them.
- The first player of a pair chooses the town and the bonus for both; the
  second has no arrows for them. Each has a hero of his own to choose, the
  computer players too, who then start with him.

```text
        surface                  underground
  +------------------+       +------------------+
  | R      m     *   |       | B      m     *   |    R red, B blue: towns of
  |    1             |       |    2             |    one type; T tan, G green
  |  *     T     t   |       |  *     G     t   |    m t * a mine, a town, a
  |             2    |       |             1    |    treasure: the same twice
  +------------------+       +------------------+    1 2 ways across: 1 leads
    generated                  the same again        to 1, and 2 to 2
```

The same on both levels: terrain, roads and rivers, scenery, towns, mines,
dwellings, treasures, artifacts, monsters and their numbers, the creatures
and spells of the towns, the contents of banks, markets, universities and
the like. Different are only

- whose towns the starting ones are;
- the heroes: the second player starts with another hero of the first one's
  class (or of the town's other class when none is left), with as many
  troops of each kind; so do the heroes in the tavern and in prisons;
- the ways across that the template names: monoliths, or a Subterranean Gate,
  that lead from one level to the other, each to the one of its colour, which
  lies in another part of the land. All other monoliths and whirlpools stay on
  their level.

The game keeps the levels alike: the second player gets the first one's
bonus and resources, and each week's and month's changes (growth, new
troops of towns nobody owns, monsters that appear, what mills and gardens
hold) are drawn above and repeated below. A battle against monsters or a
bank's guards starts from the same random numbers on both levels, and the
battlefield below looks like the one above. On large maps some mage guild
offers Town Portal, one Dimension Door and one Fly.

A mirrored map has no obelisks, and fewer of some places that both players
would want: at most half the usual number on the map of arenas, boats,
skeletons, defence towers (Marletto Towers), Gardens of Revelation,
lean-tos, libraries, schools of magic, magic springs, mercenary camps,
mystical gardens, Star Axes, learning stones, trees of knowledge and
schools of war. Some heroes appear only when no others are left.

Saving and loading keep all this, and so does Restart. A mirrored map
picked later from the list of saved random maps plays as an ordinary map,
as in the HD mod.

### Computer players

With `HD+` on, in a single-player or hot-seat game on a new random map:

- Once a town is chosen for a computer player, the arrows beside the hero
  choose its hero too. As in the HD mod the choice is only shown, and keeps
  that hero out of the map's prisons: the computer player still starts with
  a hero drawn at random, but on a [mirrored map](#mirrored-maps).
- The hero arrows pass over the hero another seat with the same town has, a
  computer's too.
- The towns, heroes and starting bonuses chosen for the computer players come
  back whenever Advanced Options open, also after a change of the random
  map's settings and in the next new game, until the text in the Template
  box changes or the program ends. The game forgets them at every change.
- In hot seat a player who takes another seat takes the chosen town and hero
  along.

## Saves

### Daily saves

Setting: `Misc.TournamentSaver` (on). It needs the game's own Autosave
option. Each time a local human ends a turn, the autosave the game makes
is also kept under the day's date, so the game can be played again from
any day:

| Folders | File |
| --- | --- |
| on | `Games\<map name>\<month><week><day>.GM<n>`; in hot seat `[hotseat] <month><week><day>.GM<n>` |
| off | `Games\<map name> <month><week><day>.GM<n>` |

A campaign uses `.CGM`, the tutorial `.TGM`. The folder is made when
missing; a copy of the same day is replaced; nothing is deleted. A random
map's folder is `Random\<the other players>\<date> <template>` (the date
of the map's generation in local time; the local player is left out);
without folders its name is ` <the other players> <date>`. The Save
window opens in the map's folder (see Folders). Maps with the same name
share a folder.

With `HD+` on, a multiplayer or hot-seat game is also saved as
`GAME_BEGIN.GM<n>` as soon as its map is set up: into the map's folder
with the daily saves and folders on (the saved-game lists then open
there), else into `Games`.

With `HD+` on, the Save window of a hot-seat game proposes the date as the
name, `<month><week><day> M`, until the player has saved the game under a
name; then it proposes the last name, as always.

### Deterministic saves

With `HD+` on, the bytes a save would take from memory the game never set
(reserved bytes of the save header, the ends of file, folder and hero
name buffers, the ends of the players' system ids, the unused bits of
map points, the unused part of a Seer's Hut's reward) are written as zeros,
so two machines with the same game write the same file. Loading reads
the same values either way, and these saves load in the game without HD.

### HD+ block

With `HD+` on, a save ends with the block HD+ writes there, which the game
without HD never reads. It holds the Universities each team has visited
(see [Universities](hd-adventure.md#hints-and-confirmations)). Saves made
by HD+ keep their visits here, and HD+ reads the ones written here; the
turn clock such a save can hold is passed over.

Before that block stand the HD mod's tournament rules, 4,106 bytes. This
game writes them as the mod does for a game without a rule: zeros, the
number of rows, and the seed of the random map. A game saved by the mod
with rules on loses them when this game saves it again: its necromancy,
hero and town rules are off from then on, in the mod too.

### Alt while loading

Alt held while a saved game loads (not in a network game) gives the turn
to the other of the first two players: red's turn becomes blue's, and
blue's red's. Who is human stays as it was saved. A switch HD has without
naming it.

### Restart

- Restart in System Options, outside campaigns, needs the map's file: when
  it is gone the game says "Map file not found. Cannot restart!" and the
  window stays open (always with the HD data).
- With `HD+` on, after a game started on a newly generated random map
  (single player and hot seat), Restart asks instead of "Are you sure?":
  **RESTART** plays the same map again, **GENERATE NEW** makes a new map
  from the same set-up (players, size, levels, counts, water, teams,
  template and roads; the monster strength is the one remembered) and
  starts it at once, **X** cancels. Loading a game ends the offer until
  the next new random map. The window has HD's own buttons, golden plates
  with captions in a Windows font (`GldBtn.bmp`, `ncs75.otf` and
  `icons.otf` in `Common`); no key presses them. Without the plate's
  picture the game's text buttons stand there, with R for Restart and Esc
  for X; without the fonts the captions are in Times New Roman.

### Leaving a network game's set-up

With `HD+` on, Back (or Esc) in a network game's scenario window asks
"Are you sure you want to go back to the main menu?" first, since leaving
ends the connection.

## Menus

### System Options

- **Show object messages** takes the place of the spell book animation
  (always with the HD data). Checked, the adventure map shows the
  messages of map objects it would otherwise put on the status panel
  (setting `UI.AdvMgr.SkipMapMsgs`, written at once; the adventure map's
  side is in its own documentation). The spell book animation keeps its
  last value and can no longer be changed in the game.
- **Quick Combat**, with `HD+` on, is the HD edition's own setting
  `HD.QuickCombat` (on for a new installation), written at once and copied
  into the game's setting when each battle starts; changing it tells no
  other player in a network game.
- **F5** or a click of the **middle mouse button** in the main menu or the
  New Game menu opens System Options with the preferences only (no Load,
  Save, Restart, Main Menu or Quit).

### Menu buttons of other editions

An edition's folder `_HD3_Data\Compability\<edition>` can bring its own menu
pictures, and its `Pack.ini` then says where the buttons go: the shipped
Russian and Polish editions do. The Complete edition (`#com_en`) is used
unless the command line names another, for example `<#sod_ru>`. The
`Pack.ini` of a pack listed in `Packs` works too, a later one winning.

| Key | What it holds |
| --- | --- |
| `ReplaceMainMenuItems` = 1 with `MainMenuItemsRects` | x, y, width and height of 15 buttons on the 800 x 600 menu: the campaign sets (Shadow of Death, Armageddon's Blade, Restoration of Erathia, custom, exit), the New Game menu (single, multi, campaign, tutorial, back), the main menu (new, load, high scores, credits, quit) |
| `ReplaceNewLoadGame` = 1 with `NewLoadGameRect` | the same four numbers for the "New Game" or "Load Game" sign |
| `NotPlaySodCredits` = 1 | the edition has no film behind its menus; the credits roll without it |

### Hot seat

The names dialog proposes `Player2` as the second player, so OK can be
pressed at once, and Enter in a name presses OK instead of moving to the
next name: Multiplayer, Hot Seat, Enter starts a two-player game.

### Custom campaigns

On the high-resolution interface, with `_HD3_Data\Common\HD_CamCu.bmp`,
the campaign list is a popup of 773 x 587 with a shadow, a little right
of and below the screen's centre, on HD's own picture.

### Town and hero picker

In Advanced Options of a new game, a click on a seat's town or hero
opens a picker beside it: the towns the seat may take on the left, the
chosen town's heroes on the right, "random" first in both, a yellow frame
round the choice.

- A press on a town takes it and shows its heroes. A press on a hero takes
  it, and letting the button go closes the picker. A town closes it only
  when the seat has no hero to choose. A press elsewhere, or Esc, closes
  it too.
- A right click on a town or a hero shows the same box as in the window;
  on a hero of a random map, the card below.
- A hero another seat already has, a computer's too, is not offered.
  Computer seats are the host's and have no heroes here, only by the arrows
  ([Computer players](#computer-players)), but for a [mirrored
  map](#mirrored-maps); in a network game a human seat
  is its own player's.
- In a network game the messages of other players wait until the picker
  closes, as with the window's other popups. (HD handles their town and
  hero choices while it is open.)

Files: `_HD3_Data\Common\DlgBluBk.bmp` and `DlgBluBo.def` (the panels),
`48x32bFr.bmp` (the cells); without them the panels use the game's dialog
box and the empty cells have no frame.

### Starting hero card

When a random map is chosen, a right click on a hero's picture, in the
window or in the picker, shows a card instead of the small hero box: the
primary and secondary skills, the biography, the specialty with its
description, the creatures the hero can start with and their numbers, the
war machine, the spell book and its spell. The second stack joins the hero
in 88 games of 100 and the third in 25, as always. A map from a file can
change its heroes, so there the small box stays.

File: `_HD3_Data\Common\HStInf.bmp`; without it the card stands on the
game's dialog box.

### High scores

As in the game, drawn at the screen's centre on larger screens.
