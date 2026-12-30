# HD adventure map

The HD edition adds the adventure map features below. Each needs the HD
data folder, `_HD3_Data`, beside the executable; without it the map looks
and plays as in the original game. Settings are keys of
`_HD3_Data\Settings\sod.ini`; the [HD fixes](hd-fixes.md) are listed
separately.

## Object messages in the status panel

Setting: `UI.AdvMgr.SkipMapMsgs` (on by default), also the System
Options checkbox "Show object messages", which takes the place of
"Spell Book Animation": ticked, the messages come as dialogs; clear, they
go to the panel. The choice is saved at once. A right click on the box
names it.

When the player's hero visits most map objects, the news no longer comes
in a dialog with an OK button. The status panel at the bottom right shows
it for seven seconds instead, and the hero walks on:

- a message without a picture is shown whole, in a small font;
- a message with pictures shows its first line over one or two pictures,
  each with its caption (an amount, an artifact, spell or skill name);
- a few objects show a short title instead: a spell scroll, an artifact
  picked up (its picture and name), the Magic Well and Magic Spring (the
  spell points gained), an empty Pyramid or Warrior's Tomb, an empty
  creature bank of the undead, and the creatures raised by Necromancy
  after a battle;
- a Shrine whose spell the hero cannot learn and a Witch Hut whose skill
  the hero cannot learn show the message's first line and the spell or
  skill.

Objects that ask a question still do. Three questions are skipped as if
the player had said yes: a creature dwelling opens its recruit window at
once (except a dwelling whose first creature is of the lowest level and
waiting, which join for free, so the question still matters), and so do
the Refugee Camp and the War Machine Factory. The recruit windows can be
closed without buying, as before. The battle's tactics hint is not shown
either. Messages that HD leaves as dialogs stay dialogs: treasure chests
and other choices, Scholars, the Idol of Fortune except on odd weekdays,
map events, the Eye and Hut of Magi, and the like.

Nothing here changes what a visit does: the panel only replaces the
dialog, and the setting is not saved in games or sent to other players.

## Dragging the map and the quick menu

Setting: `UI.AdvMgr.DragMap`: 1 (default) drag on; 2 drag on, and the
map no longer scrolls when the pointer touches the screen's edge (a full
screen also stops holding the pointer in); 0 drag off.

- Hold the right or the middle mouse button on the map and move the
  mouse: the map follows the pointer pixel by pixel and stays where it
  is let go, part of a cell off the grid until a hero is selected again.
  The right button first shows the usual information about the cell;
  once the pointer has moved more than 23 pixels the information closes
  and the drag goes on. Ctrl and the right button drag without the
  information. While the map is dragged it does not scroll at the
  screen's edge.
- A middle click (press and release on the same spot) on the map opens
  the quick menu at the pointer. With the drag off, releasing the middle
  button anywhere opens it. **F5** opens it too, but always at the top of
  the screen near its left end, as in the HD mod.
- The quick menu has buttons for the marketplace (on your own turn, if
  one of your towns has a marketplace; the rate counts your
  marketplaces), the Thieves' Guild (if one of your towns has a tavern),
  and, on screens larger than 800 x 600, a switch that shows how far
  Dimension Door and Scuttle Boat reach. Releasing the right or middle
  button closes it.

## Smooth movement

Setting: `UI.AdvMgr.HigherFPS`: 2 (default) smooth while the game draws
fast enough; 1 always; 0 as in the original. With the OpenGL picture
modes (`Graphics.v2.Mode` 3 and 6) a 2 counts as 1.

- A walking hero glides at 60 frames a second, one to five pixels a
  frame, instead of jumping 8 to 16 pixels twenty times a second. A walk
  still takes 200 ms a cell and a gallop 100 ms; a canter takes 133 ms
  instead of 150. The hero's legs move at the old pace. The fourth speed
  still jumps from cell to cell.
- Scrolling at the screen's edge or with Ctrl and the arrow keys glides
  the one to three cells in 70 ms. A map dragged part of a cell off the
  grid is back on it after a scroll.
- With 2 the game starts with the old steps and changes over when a step
  leaves it more than 33 of its 50 ms to spare; it goes back when frames
  come late (3 of the last 30 by a whole frame, or 10 by more than 3 ms).
- The pointer the game draws itself (`Graphics.SystemCursors = 0`) follows
  the mouse every 16 ms instead of 33.

## Hints and confirmations

- Hero list: pointing at a hero's portrait, movement bar or mana bar
  shows the hero's movement points left and the day's total in the
  status bar; a right click on the movement bar shows them in a popup.
- Artifacts on the map: pointing at a visible artifact names it in the
  status bar ("Artifact (Centaur's Axe)"); a right click shows its
  picture and name in a box over it.
- Digging (D or the dig button) asks "Are you sure you want to dig
  here?" first, when the hero could dig at all.
- Town Portal at no or Basic mastery, which picks the nearest town by
  itself, asks "Are you sure you want to teleport to ...?" first; No
  costs no spell points and no movement. At Advanced and Expert the
  town is chosen from a list of all your towns and then your allies',
  with their portraits: a town another hero stands in, or the one the
  hero is in, is greyed and cannot be chosen; clicking a town shows it
  on the radar, and a right click shows its quick view.
- Universities (with HD+ on): once your team has visited a University,
  pointing at it or right-clicking it names its four skills. The visits
  are kept in saved games, in the place and form the HD mod keeps them,
  so a game saved by either is loaded by the other with them. The mod's
  tournament rules in such a save are lost when this game saves it again
  ([HD+ block](hd-menus.md#hd-block)).
- Quick views: the hero and town quick views have a frame in the
  owner's colours; a garrison's quick view shows its seven places in
  one row.

## Keys

On the adventure map, in the HD edition (not while typing in the chat
line):

| Key | Does |
| --- | --- |
| B | Opens the marketplace on your own turn, if one of your towns has a marketplace; the rate counts your marketplaces |
| G | Opens the Thieves' Guild overview, if one of your towns has a tavern |
| R | Shows or hides the reach of Dimension Door and Scuttle Boat (screens larger than 800 x 600) |
| F5 | Opens the quick menu at the top of the screen, wherever the pointer is |
| 1 to 9 | Puts the selected hero's artifact suit 1 to 9 on, on your own turn; artifacts the suit does not use go to the backpack, or stay worn where they fit with Left Shift held |
| 0 | Puts back the outfit worn before the last suit |
| Space | Visits the object under the hero when the key is released, so holding it does not repeat |
| Escape | Does nothing in a network game (it no longer offers to leave) |

Suits are stored in the hero screen with Ctrl and a number key; there
are ten, shared by every hero, kept until the game is closed and not
saved. After any key the status bar describes again whatever the
pointer is on.

## Quest log

The quest log (Q or its button on the map, the buttons in the hero and
exchange screens) lists every Seer's Hut and Quest Guard whose quest you
have heard and can still finish, four at a time, five on screens at least
664 pixels high. Each has its picture, its name and the days left, and
beside them what it asks for in pictures: a level, skills, a hero or a
monster to defeat, artifacts, creatures, resources, a hero to be or a
flag to fly. The status line names what the pointer is on, or the quest's
requirement.

A click on a hut's or guard's picture, or on the monster of a monster
quest, closes the log and shows that place on the map; from the hero
screen it closes that screen too.

## Map grid and drawing

- The quick menu's grid button lays a darkened line along every cell
  border of the map, under the objects and following a dragged map. It is
  off when the game starts.
- Setting `Graphics.AdvMap.Threads` (default -1, one thread per
  processor, at most 16): the map view is drawn by several threads, each
  taking a band of rows. The picture is the same with any number of
  threads. With 0 the original game's drawing stays, and as in HD two
  things look different then: the grid also covers mines, dwellings and
  the border round the map, and the lower half of a road on the map's last
  row shows over the border.
- Setting `Graphics.AdvMap.ShowFPS`: the frame rate of the map in the
  chat line, for testing.
- The road of the row above the view shows when a dragged map leaves part
  of a cell at the top.

## Hero and town lists

- On screens at least 664 pixels high the right-hand panel is taller:
  the hero list shows all eight heroes without arrows, the town list
  seven towns, and four buttons under Kingdom Overview open View World,
  the replay of the opponents' turns, the puzzle map and Dig (the last
  two on your own turn); Scenario Information takes the Adventure
  Options button's place (A still opens Adventure Options).
- Alt and a click on a hero puts it first in the list (it trades places
  with the first hero); for towns, Alt puts the town first, Left Shift
  moves it up one place and Left Ctrl down one place.
- The mouse wheel over the town list scrolls it, and over the hero list
  when the list has arrows.

## Army in the status panel

On your own turn the army shown in the status panel (the selected hero's,
or the selected town's) can be managed there: a click marks a stack, a
second click on it shows the creature (with Dismiss and Upgrade), a
click on another stack of the same creature merges the two and on any
other slot swaps them; with a stack marked, Shift and a click on an
empty slot or one of the same creature splits. The modifier keys of the
quick army management work there too, and a right click shows the
creature. The town panel keeps each stack in its own place for this.
When the hero's army changes there, the hero's movement for the day is
worked out again.

## Turn replay

- The replay of the opponents' moves (Adventure Options, or the taller
  panel's button) stops only on Escape; other keys and clicks no longer
  cut it short. Afterwards the selected hero or town is selected again.
- The quick menu's replay button (`UI.ReplayOwnTurn`, on your own turn)
  replays your own moves of this turn.

## Processor use

Setting: `Sys.CPU.SmartReduceUsage`, everywhere in the game: 1 (default)
gives the processor away while the game waits, except for 10 ms after a
key or a movement of the mouse; 2 always (a network game as 1); 0 keeps a
processor busy as the original does. A pause ends with the next message
and lasts a millisecond at most. The smooth walk and scrolling do not
pause.

## Map consistency check

Always on in the HD edition; there is no setting. The game keeps some
facts in more than one place: a hero's owner and that player's hero
list, a hero's position and the map cell showing it, a town's garrison
and visiting heroes. On your own turn the game compares them: when the
adventure screen comes back after any other window (a message, a
battle, the town or hero screen, the menus), when a game is loaded and
after a replay of the turns. Where two disagree, one is taken as right
and the other changed to match. It repairs hero lists that name a hero
twice or name heroes no one owns, a hero listed by two players, tavern
offers of heroes already in play, troops counted in empty army slots,
learned skills without a place in the skill list (two skills sharing a
place keep the higher), towns whose garrison or visiting hero stands
elsewhere, heroes of eliminated players left on the map, and hero and
town cells that point at the wrong hero or town. A hero hired in a town
is also taken off the map first, so it is drawn at the town. Nothing is
shown during play. The rules are the HD edition's and can be rough: a
learned skill can be dropped, and a hero can stay listed while no cell
shows it.

Each change is one line of `HD3_Autofix.log`, beside `HEROES3.EXE`:
the month, week and day, whose turn it was, the check and the heroes,
towns or cells it changed. The file is only created when something was
changed, so a game whose records agree leaves none. A line there means
some other part of the game left its records out of step; please keep
the file and the saved game.
