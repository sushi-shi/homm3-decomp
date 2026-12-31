# The HD edition's battle screen

With the HD data folder (`_HD3_Data` in the installed game's folder or in
[the player's](porting.md#game-paths)) the battle
screen gains the features below. Without the folder the battle looks and
plays as in the original game. The settings live in
`_HD3_Data\Settings\sod.ini`.

Some parts need room: on a screen at least 664 pixels high the panel
under the battlefield is taller and has a status line. On lower screens
(800 x 600 included) the panel keeps its height, and there is no battle
queue and no status line; it wears HD's tidier bars (`HD_CBar`,
`HD_CoPla`), with the buttons, the messages and their arrows a pixel
further right and up.

## Battle queue

A strip of 15 cells across the panel shows the stacks in the order they
will act: the stack whose turn it is first, then the rest of the round,
then a cell with the next round's number and that round's stacks, and so
on. Each cell has the stack's portrait and its count on its owner's
colour (grey for neutral stacks); an arrow tower shows a count of 1.

The order is worked out with the battle's own rules for choosing the
next stack, run ahead over the rounds to come: good morale's extra turn,
towers and the catapult first, speed, waiting stacks last and slowest
first, equal speeds taking turns between the sides. Spells that end in a
later round are counted out at that round (Haste and Prayer stop
speeding a stack up, Slow stops slowing it); blind, paralysed or
petrified stacks are left out of the rounds they cannot act in, and a
clone leaves the queue when it will vanish. Bad morale and fear are
rolled only when a turn starts and cannot be foreseen; nor can what the
stacks will still do to each other. While the ERA rules run the order is
theirs ([ERA and HD together](era-and-hd.md#battle)).

- Point at a cell: the stack is highlighted on the battlefield. Point at
  a stack on the battlefield: its first cell is framed (gold for the
  stack whose turn it is).
- Right-click a cell: the stack's details.
- **Z**, or "Creatures queue" in the combat options (in place of
  "Spell book animation", which stays in the system options), shows or
  hides the queue. Without it the panel keeps the original two-line
  message area, with a status line under it. Setting:
  `<UI.Battle.Queue> = 1`.
- The queue is not shown in quick combat, while the computer fights on
  its own, after the battle and during the tactics phase.

Pictures: the panel, cells and frames come from the HD files
(`hdq_cbar`, `hdq_roun`, `hdq_colr`, `hdq_gray`, `hdq_frm0`, `hdq_sel1`,
`hdq_sel2`, `icm001q`..`icm007q`). The portraits are the town screen's
large ones (`TwCrPort.def`), reduced to 37 x 39 and sharpened as the panel
shows them; an arrow tower has the besieged town's picture (`itpt.def`).

## Status line and combat log

In the larger panel a status line runs under the buttons: it shows the
help for whatever the pointer is on, and the passing messages the
battle shows while the pointer is on the battlefield ("Attack the
Pikemen (kills 3)"). Over something without help it repeats the last
message of the battle log. With the queue shown, the status line also
shows each new log message, on one line; without it, the panel keeps the
original two-line log with its scroll arrows.

With `HD+` the message at the start of a round says its number: "Next round
begins. (2)".

The combat log window lists every message of the battle, newest at the
bottom; its scroll bar is dimmed while they all fit. It opens with **H**,
with the log button at the right of the
queue panel, or by clicking the message area (the status line with the
queue shown). It is there on every screen size, not in the tactics phase
by a click.

On a screen under 664 rows the **mouse wheel**, anywhere over the battle,
moves the panel's two message lines back and forth, as the scroll arrows
do.

## Leaving a battle

The combat options have a row of buttons at the foot, as the system
options on the adventure map: **Load Game**, **Restart Scenario** and
**Main Menu** (hotkeys L, R and M in the window). Each asks first, as
leaving a game always does, then leaves the battle and the game: nothing
of the battle is kept. Load Game and Restart Scenario are not offered in
network games, and Restart Scenario needs the scenario's file (always
there for a campaign). **L** in battle asks to load a game, as on the
adventure map (not in network games).

## Quick finish and the quick combat setting

**Q** in a battle of yours against the computer or neutral
creatures (never between two players) asks "Finish with Quick Combat?"; yes lets
the computer fight the rest of the battle for both sides without showing
it. Your hero casts no spells in the rest of the battle. If the battle
is still going after round 30, control comes back to you and the rounds
are counted from 1 again. The quick combat setting comes back as it was
when the battle ends.

The HD edition keeps quick combat in a setting of its own,
`<HD.QuickCombat>`, which a new installation has on: every battle of a
player against the computer or neutral creatures then starts as a quick
battle. The system options' "Quick Combat" box changes it. Two players at
one computer always fight theirs by hand.

## Fighting a battle again

With HD+ the results window asks whether the result stands: "Apply battle
result", with a cancel button at the left (**Esc**) beside the usual one
at the right (**Enter**). Cancel puts both sides back as they were before
the battle, and the same battle is fought again, by hand; its results
window offers the same. Put back are both armies, the heroes' artifacts,
spells, spell points, experience, level, skills, movement points and the
morale and luck of places visited, the gold a surrender cost, and the mark a
cheat code left. Nothing else of the first result has been applied by then.

- A quick battle offers it always; a battle fought by hand only in a
  single-player game. In a hot-seat game a battle can be fought again
  once.
- A hero of yours casts no spells in a quick battle that can be fought
  again, whatever "Auto Combat Spells" says.
- In network games the offer is not made; HD makes it there when the game
  was set up so.
- A hero of yours who stands in an ally's town when it is attacked is
  commanded by you, not by the town's owner.

## Movement range, pointer shadow and tactics

These need the combat options' Movement Shadow (and, for the pointer,
Cursor Shadow).

- **Another stack's range.** Holding the left **Shift** or **Ctrl** while the
  pointer is on a stack (on the battlefield or in the queue) shows that
  stack's movement range over the current stack's shading: the hexes it
  reaches get a dark outline (`CCNSShd`), and those it could reach only
  if no stack stood in its way a double one (`CCNSSh2`). On a lava
  field or in an Inferno siege the outlines are light instead
  (`<UI.Battle.Highlight.Lava.White> = 1`). With
  `<UI.Battle.HighlightOnHover> = 1` it shows without a key. Only on
  your own turn.
- **Pointer shadow.** It shows only on hexes the current stack can
  reach, and for a two-hex creature covers both hexes it would stand on.
  When attacking, it shows where the attacker will stand.
- **Tactics phase.** Click one of your stacks still to be placed to take
  it up (war machines stay where they are); the pointer over such a
  stack is the plain arrow.
- **Network battles** ask before Auto Combat is switched on, and before
  your hero casts Death Ripple or Armageddon.

## Hero panels

On a screen at least 956 pixels wide the hero and creature panels stand
beside the battle window instead of over the battlefield. Both heroes'
panels then stay up for the whole battle and follow each action
(`<UI.Battle.ShowAlwaysHeroInfo> = 1`); **I** switches this on and off.
Not with the creature information switched off in the combat options,
in quick combat or in the tutorial.

## Berserk creatures

With HD+ (`<HD+> = 1`, the default) a berserk shooter measures its
distance to the other stacks from both hexes of a two-hex creature, its
own and the target's, and aims at the nearer half of a two-hex target;
when both halves are as near, a random draw picks one. This changes the
battle's later random results from that shot on.

A berserk creature that strikes looks for a way to both hexes of a
two-hex target and takes the shorter, or a random one when both are as
long. The original tries the target's main hex only and skips the turn
when that one is closed. When the place it would strike from lies in the
moat and is within its reach, it strikes at once; in the original it only
walks there this turn.

The new-installation combat defaults (fastest speed, hex grid, movement
and pointer shadows) come with the HD settings (see `SetGameDefaults`).

## Spell book

The spell book, in battle and on the adventure map, is HD's larger book
(`SpelBk2` from the HD files): it covers the whole 800 x 600 canvas,
framed and shadowed when the screen has room round it, and holds twelve
spells a side, three across and four down, so 24 a page. The school
tabs stand at its right edge, the bookmarks (combat spells, adventure
spells, spell points, close) below the pages, and the help line runs
along the foot. The book keeps its own colours whoever owns it, and the
pages turn without the page-turning video, whatever "Spell book
animation" says. Without HD's pictures the book is the original one.

## Sounds

Sounds never hold the game up. Where the original game waited for a
sound to end before going on (the fanfare as a battle opens, a
catapult's hit or miss, each patch of quicksand or each mine as it is
laid, a shooter's shot, spell, morale and luck sounds, and on the
adventure map the town's building sound, digging, the obelisk and the
like), the sound plays on its own while the game goes on, and a window
that closes no longer cuts its sound short.

The battle's music starts when the opening fanfare has ended (or after
ten seconds), with the first thing the battle does after that, and not
at all once the battle has turned quick. Starting it stops the sound
effects still playing, as the music always did. With HD+ the sounds
still playing also stop before raised demons, a clone or a summoned
elemental appear.

## Save before each battle

With HD+ and `<Misc.BattleSaver> = 1` (both the default) the game is
saved as **BATTLE** before each battle your hero starts on your turn.
Loading it puts the hero back where it was, with the movement points it
had before the step that led to the battle, so the approach can be tried
again. A step into a monster's zone, onto a guarded event or into an
enemy garrison is saved before the step and written when the battle
starts (a walk that ends without a battle leaves nothing); a Dimension
Door into a monster's zone saves before the hero lands. The Save window
goes on proposing the name of your own last save.
