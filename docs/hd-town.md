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
