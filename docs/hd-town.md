# HD town, hero and army windows

With the HD data folder (`_HD3_Data` beside the executable) the town,
garrison, hero and trade windows gain the shortcuts below. Without the
folder they behave as in the original game. Settings live in
`_HD3_Data\Settings\sod.ini`.

## Army shortcuts

A left click with modifier keys on an army slot acts at once, in the
town screen (garrison and visiting hero), the garrison and creature
join windows, the hero screen and the hero trade window. The keys must
be exactly these; any other combination, or the right button, does what
the original game does. The status line keeps the game's own text.

| Keys | On a stack |
| --- | --- |
| Shift | Even out the stacks of this creature that hold more than one; when they are already even, give the creature one more stack from an empty slot. |
| Ctrl | Split one creature into the first empty slot. On a single creature: put it back on a larger stack of its kind. |
| Ctrl+Shift | Split one creature into every empty slot. |
| Alt | Join every stack of this creature into this one. |
| Alt+Shift | Dismiss the stack, after the game's question. |
| Ctrl+Alt | Move the stack to the other army. |
| Ctrl+Alt+Shift | Move the whole army to the other army, except one creature of this stack. |

On a portrait (the town's crest or a hero's picture):

| Keys | Action |
| --- | --- |
| Ctrl | Town and garrison windows: swap the garrison and the visiting army slot by slot, when the garrison holds a creature and both belong to the same player. |
| Ctrl+Alt | Move the whole army to the other army, strongest stacks first (higher level, then the upgraded creature, then the faster one). |

Rules that apply throughout:

- Only the local player's own armies in that player's turn.
- A hero's army never gives away its last creature: a move of its only
  stack leaves one creature behind. A town garrison without a hero may
  be emptied.
- A moved stack joins a stack of the same creature in the other army
  (one of more than one creature if there is such a stack), else takes
  the same slot when it is empty, else the first empty slot. Stacks that
  find no room stay.
- With a stack selected, Shift on a second slot that is empty or holds
  the same creature still opens the game's split window.
- The hero screen has no other army, so the two moves do nothing there.
- Dragging a hero's only stack of more than one creature to the other
  army in the town, garrison or trade window moves all but one creature
  (the original refuses).

`UI.QuickArmyManagementMode = 1` changes two things: Shift splits the
stack in half into the first empty slot, and a moved stack takes the
same slot first and joins a stack of its kind only when no slot is free.

## Hero exchange window

With the HD data folder the window two heroes meet in has a new layout
(HD's `trade3.pcx`, loaded from `_HD3_Data\Common`). On screens at
least 664 pixels high with the high-resolution layout it is 800 x 626
(`TRADE626`): the artifact buttons sit lower, the dolls, backpacks and
the bottom row 25 pixels lower. Its controls:

| Control | Key | Action |
| --- | --- | --- |
| Arrow under each army slot | | Move that stack to the other hero; a hero's only stack leaves one creature. Alt: move the whole army except one creature of this stack. Ctrl: one creature into an empty slot. Shift: one creature onto the largest stack of its kind. |
| Creatures right / left (top row, middle) | | Move the whole army to the other hero, strongest stacks first; the giver keeps one creature of the selected stack, else of the weakest one. |
| Exchange armies (top row, middle) | F10 | Swap the two armies slot by slot. |
| Artifacts right / left (second row) | | Give every artifact on the doll to free slots of the same kind (else to the backpack; war machines stay) and then the backpack. Ctrl: the doll only. Shift: the backpack only. The catapult and the spell book stay; no combination is offered. |
| Exchange artifacts (second row) | F11 | Swap the dolls (spell books stay) and the backpacks. Ctrl: the dolls only. Shift: the backpacks only. |
| | Q | Exchange armies and artifacts together (Ctrl and Shift as above). |
| Left close button | Left arrow, Esc | Close the window. |
| Right close button | Right arrow | Close the window and select the right hero. |
| Backpack button under each doll | | Open that hero's backpack window (below). |

Modifier clicks on the heroes' items, for a hero the player may change:

- Doll slot: Shift (also with Ctrl) or a middle click opens the
  artifact picker; Alt puts the artifact in this hero's backpack; Ctrl
  gives it to the other hero (on the doll when it fits, else in the
  backpack). A click on the spell book opens it to read.
- Backpack place: Ctrl gives the item to the other hero (doll first),
  Shift puts it in the other hero's backpack, Alt puts it on this hero's
  doll.
- Right click on a backpack place: assemble or take apart a combination
  artifact inside the backpack (below), else describe the item.
- The mouse wheel over a hero's half of the window turns a backpack of
  more than five items, as its arrows do.

The status line names each control; the artifact buttons change their
picture while Ctrl or Shift is held. The army slots take the army
shortcuts above. The buttons that give from a hero the player does not
control are disabled; in a network trade only the giving side's work.

## Town creature panel

The panel of creature portraits at the bottom left of the town screen:

- Under each portrait the number of creatures for hire now, instead of
  the weekly growth (`UI.Ext.TownMgr.AvailableInsteadGrowth`, on by
  default). The status line names the growth over a portrait, or the
  creatures for hire when the setting is off.
- The portraits (with their numbers), the fort icon and the town hall
  icon work as buttons: they look pressed while the left button is held
  and act when it is released over them (with the high-resolution
  layout, `UI.HiRezCore`). A right click anywhere on a portrait's place
  shows the creature.
- Click a portrait: the recruit window of that dwelling (the Portal of
  Summoning's window for its portrait). Ctrl+click: buy as many as the
  pool and the treasury allow, without a window. Alt+click: the same as
  basic creatures from the upgraded dwelling's pool.
- Click the fort icon: the recruit-all window (below). Ctrl+click: buy
  everything that can be afforded, highest level first; Alt+click: the
  same as basic creatures. The Portal of Summoning is not part of it.
- Click the town hall icon: open the town hall.
- Bought creatures join the garrison's largest stack of their kind, else
  its first empty slot; with no room nothing is bought.

## Recruit window

`UI.RecruitDlg.AutoSet` (on by default): the window opens with one
creature chosen, or with the most that can be bought when
`UI.RecruitDlg.AutoSet.Max` is on, so Enter buys at once. Maximum
switches between the most and one. Choosing another creature card keeps
the count (at least one, at most what can be bought), and the keys 1 to
4 choose the cards.

## Backpack window

The backpack buttons of the exchange window open a window with all 64
places of the hero's backpack in an 8 x 8 grid. The status line names
the item under the pointer. A click on a place picks its item up or
drops the artifact in hand there and closes the window; Ctrl gives the
item to the other hero (on the doll when it fits, else at the front of
its backpack), Shift puts it at the front of the other hero's backpack,
Alt puts it on the hero's doll, and the window stays open for the next
item. A right click on an item works as on the backpack places. Esc or
a click outside the grid closes it.

## Artifact picker

Shift or a middle click on a doll slot shows the backpack items that fit
that slot, the most valuable first and spell scrolls (highest level
first) on rows of their own. Choosing one puts it in the slot and the
slot's artifact in its place in the backpack; no combination is offered.
A right click describes an item; any other click closes the picker.

## Combination artifacts in the backpack

A right click on a backpack item that is part of a combination whose
other parts are all in the backpack offers to assemble the combination
there; a right click on a combination in the backpack offers to take it
apart into its parts, when the backpack has room for them. The original
game assembles and takes apart combinations only on the doll.

## Recruit-all window

The fort icon of the town panel opens a window with one column for each
built dwelling level: the creature (a click switches between the basic
and the upgraded creature when the dwelling offers both), the number
left for hire, the number to buy (typed, with the slider, or with the
minimum and maximum buttons below it) and its cost. Below the columns
the total cost of each resource. The window opens with the most of each
level that the treasury allows, highest level first. Maximum fills the
levels again from the highest one that is not full down, and empties
them all when every level is full. Recruit buys into the garrison, each
level onto its largest stack of the creature or into an empty slot; a
level that finds no room is skipped and costs nothing. Only the town's
owner sees the window; buying needs the owner's turn.

## Hero screen

For the player's own hero, with the HD data folder:

- An Open Backpack button under the backpack (Dismiss moves to the
  right) opens the backpack window: a click on a place takes its item in
  hand, or puts the artifact in hand there (closing the window puts it
  at the first free place); Alt puts the item on the doll and keeps the
  window open. Out of the player's turn the window only shows the
  backpack.
- Alt+click on a doll item (not the spell book) puts it at the front of
  the backpack; Alt+click on a backpack item puts it on the doll where it
  fits.
- Shift+click or a middle click on a doll slot opens the artifact picker.
- A right click on a backpack item assembles or takes apart a
  combination inside the backpack, as in the exchange window.
- The mouse wheel turns a backpack of more than five items.
- Switching the tactics formation off asks first.
- Artifact suits: Ctrl+1 to Ctrl+9 store the worn body and
  miscellaneous artifacts as a suit; 1 to 9 put a suit on, taking its
  artifacts from the doll and the backpack and putting the rest in the
  backpack (with Left Shift held the rest stays on the doll where it
  fits); 0 puts back the outfit worn before the last suit. The suits are
  shared by all heroes and kept until the game is closed; they are not
  saved.
- When the screen is opened from the level-up window, a right click on
  an artifact only describes it and the middle-button picker is off.

## Spell scrolls

Every spell scroll shows the picture of its spell instead of the same
scroll: on the hero screen, in the exchange window, the backpack window
and the artifact picker, the kingdom overview, the market's sale pane,
the Altar of Sacrifice, the boxes that announce an artifact, and on the
pointer that carries a scroll. The pictures are made from the game's own
spell pictures.

## Dismissing heroes

With `HD+` (on by default) the hero screen's Dismiss works in more
places than the adventure map:

- in the town screen, for the hero in the garrison and the visiting
  hero;
- in the kingdom overview, for every hero of both lists;
- on the adventure map also for a hero who stands in a town.

The usual limits stay: not the player's last hero when there is no town,
and not a hero whose loss loses the scenario. Out of the town and the
overview the map is left as it was; the hero list there follows when the
map is shown again.

## Level-up window

- A click on the hero's portrait opens the hero screen, without Dismiss;
  a right click shows it while the button is held. Back on the map the hero
  has to be selected again: the first Enter does that, the second opens the
  hero screen.
- A double click on a skill takes it and closes the window. The second
  press must follow the first within 0.3 seconds.

## Keys

Town screen (HD data folder):

| Key | Action |
| --- | --- |
| T | Open the town's tavern. |
| G | Open the Thieves' Guild when the player owns a town with a Tavern (or a Castle with the Brotherhood of the Sword); G closes it again. |
| B | Open the marketplace, from any town once the player owns one with a Marketplace; the visiting hero can sell artifacts only in a town with its own Marketplace. |
| Z or F10 | Swap the garrison and the visiting army (also in the garrison window). |
| H | Open the town hall. |
| S, Space | Move the visiting hero into the garrison, the garrison hero out, or swap the two. With `UI.Town.SpaceAsEnter` Space presses the town's Enter buttons instead. |
| Wheel | Scroll the town list. |

Tavern: 1 and 2 choose the first or the second hero.

## Inviting a hero

With `UI.Tavern.InviteHero` (off by default), in a game without network
players or hot seat, the tavern window has an "Invite a Hero" row: its
arrows (or the mouse wheel) step through the free heroes that could take
the place of the selected offer, of another class than the other offer
when there are such heroes, and the random hero before the first and
after the last. The status line names the hero over the row; a right
click on the portrait shows the hero with one creature of its lowest
stack. When the player hires, the invited hero takes the empty place
instead of a hero drawn at random, and stays invited for later hires
until a tavern window opens again or an offer is clicked. Choosing an
offer with 1 or 2 keeps the invited hero, whose list was made for the
other offer. With no second offer only the random hero is listed.

Message boxes: 1 and 2 choose the first or the second option of a
choice, and a double click on an option chooses it and closes the box;
Escape also closes a plain message. `UI.SpaceAsEnter` (on by default):
Space presses every button Enter presses. `UI.CapsAsEnter` (off by
default): Caps Lock presses Enter and never locks while the game is in
front.

Alt and F10 reach the game as keys instead of opening the window menu.
With Num Lock on the number pad types digits; the arrows work whatever
scan codes the keyboard driver sends. Keys the game has no use for
(Pause, the Windows keys, F13 and up, media keys, the extra key of ISO
keyboards) are not passed to it.

## Castle Gate

The Castle Gate of an Inferno town opens the same list as Town Portal:
the towns with a gate, each with its portrait. The town the hero leaves
and towns with a visiting hero are listed in another colour and cannot be
chosen; a right click shows the town. With `HD+` (on by default) the
gates of allied players' towns follow the player's own.

## Altar of Sacrifice, Skeleton Transformer and University

| Window | Action |
| --- | --- |
| Altar, artifacts | Ctrl+click an artifact of the hero: straight to the first free place on the altar (not the war machines). Ctrl+click an offering: back to the front of the backpack. All Artifacts takes the fifth miscellaneous slot too, before the others. With an artifact in hand it also gives that one the value of the fifth slot's, which is taken off the total when the artifact goes back to the hero. The mouse wheel turns the backpack, unseen while creatures are offered. |
| Altar | Escape leaves, as Enter does. |
| Skeleton Transformer | Ctrl+click a stack: to the other side, into the same slot when it is empty, else the first empty one; it never joins a stack there. Alt+click: the side's stacks of the same creature join this one. Enter (and Space) transforms, Escape leaves. |
| University | 1 to 4 choose a skill as a click on it does; Enter (and Space) learns. |

## Selling artifacts

In the market's pane for selling artifacts:

- The fifth miscellaneous place of the doll has a slot of its own, left of
  the fourth: click it to offer the artifact, right click it for its
  description.
- After a sale from the backpack the artifact that moved into the place is
  offered at once for the same resource, so Deal sells one after another.
- The mouse wheel turns the backpack strip, as its arrows do.

With `HD+` (on by default), the market of a town does not let a hero of
another player, such as an ally's visiting hero, trade or give resources:
the two tabs are hidden.

The market, the merchants and other trade buildings are also closed out of
turn and under another player's visiting hero; see
[the fixes with HD+](hd-fixes.md#with-hd).

## Chat in the town screen

The lines of the chat are shown over the town as on the adventure map.
Tab opens a line to type in over the status line, Enter sends it and
Escape closes it. Meanwhile the town's keys are only letters, but for H,
which also opens the town hall. A redraw of the whole town, or a key, clears
the status line until the pointer reaches something else.

## Building outline and kingdom overview

When a building is bought the town shows its outline cycling through
the seven colours as before, each colour for two 50 ms steps, and a key
or a mouse click during the cycle ends it at once. In the kingdom
overview the status line names nothing over the empty row below the
list, and on a larger screen it keeps its text while the pointer is
outside the overview. With `HD+` on, Esc closes the overview as Enter does.
