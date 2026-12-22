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
the original game does. The status line names the action while the keys
are held over a slot.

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
(HD's `trade3.pcx`, loaded from `_HD3_Data\Common`) with these
controls:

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

Modifier clicks on the heroes' items, for a hero the player may change:

- Doll slot: Alt puts the artifact in this hero's backpack; Ctrl gives
  it to the other hero (on the doll when it fits, else in the backpack).
  A click on the spell book opens it to read.
- Backpack place: Ctrl gives the item to the other hero (doll first),
  Shift puts it in the other hero's backpack, Alt puts it on this hero's
  doll.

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
- Click a portrait: the recruit window of that dwelling (the Portal of
  Summoning's window for its portrait). Ctrl+click: buy as many as the
  pool and the treasury allow, without a window. Alt+click: the same as
  basic creatures from the upgraded dwelling's pool.
- Ctrl+click the fort icon: buy everything that can be afforded, highest
  level first; Alt+click: the same as basic creatures.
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
