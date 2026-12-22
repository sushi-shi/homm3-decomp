# The HD edition's battle screen

With the HD data folder (`_HD3_Data` beside the executable) the battle
screen gains the features below. Without the folder the battle looks and
plays as in the original game. The settings live in
`_HD3_Data\Settings\sod.ini`.

Some parts need room: on a screen at least 664 pixels high the panel
under the battlefield is taller and has a status line; on smaller
screens (800 x 600 included) the original panel stays and the battle
queue, the status line and the combat log are not offered.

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
stacks will still do to each other.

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
`hdq_sel2`, `icm001q`..`icm007q`); the portraits are the game's small
creature portraits.

## Status line and combat log

In the larger panel a status line runs under the buttons: it shows the
help for whatever the pointer is on, and the passing messages the
battle shows while the pointer is on the battlefield ("Attack the
Pikemen (kills 3)"). Over something without help it repeats the last
message of the battle log. With the queue shown, the status line also
shows each new log message, on one line; without it, the panel keeps the
original two-line log with its scroll arrows.

The combat log window lists every message of the battle, newest at the
bottom. It opens with **H**, with the log button at the right of the
queue panel, or by clicking the message area (the status line with the
queue shown).

## Leaving a battle

The combat options have a row of buttons at the foot, as the system
options on the adventure map: **Load Game**, **Restart Scenario** and
**Main Menu** (hotkeys L, R and M in the window). Each asks first, as
leaving a game always does, then leaves the battle and the game: nothing
of the battle is kept. Load Game and Restart Scenario are not offered in
network games, and Restart Scenario needs the scenario's file (always
there for a campaign). In the larger panels **L** in battle asks to load
a game, as on the adventure map (not in network games).

## Quick finish and the quick combat setting

**Q** in a battle of yours asks "Finish with Quick Combat?"; yes lets
the computer fight the rest of the battle for both sides without showing
it. Your hero casts no spells in the rest of the battle. If the battle
is still going after round 30, control comes back to you and the rounds
are counted from 1 again. The quick combat setting comes back as it was
when the battle ends. Not offered in network games yet.

The HD edition keeps quick combat in a setting of its own,
`<HD.QuickCombat>`, which a new installation has on: every battle with
a human player then starts as a quick battle. The system options'
"Quick Combat" box changes it. (HD also lets a quick battle be fought
again by hand; that part of HD+ is not done yet.)
