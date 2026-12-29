# Battle panels

In the launcher's **Installation** page choose **Wide panels (1280 × 720)** and
apply the change to an ERA installation. A direct launch can set
`H3ERA_WIDE_BATTLES=1`. The usual 800 × 600 view stays the default. On a
small display BattleQueue shows its warning on the first menu and the spell
panel stays off. The queue's setting on the Combat page only controls the bar.

The port keeps the 800 × 600 field centred at (240, 60) in a 1280 × 720
DirectDraw surface. The two bars and their dialogs use the extra space.
The rest of the margin is black, so the HD battle-window shadow extensions
described below have no visible counterpart. The port uses the WoG frame
pieces in `era_InterfaceAssets.pac` for both bars and the dialog leather behind
the spell name when `HD_TStat.pcx` is absent. It requires no HD plugin.

The following measurements and addresses refer to the released plugins.
Coordinates are pixels from the upper left corner of the battlefield.

     x -63      -3   0                                    800  803      857
      +----------+   +--------------------------------------+   +---------+   y -4
      |  spells  |   |             battlefield              |   |  turns  |
      |  10 of   |   |                                      |   |  12 of  |
      | 50 x 38  |   +--------------------------------------+   | 42 x 50 |
      |          |   |           buttons and log            |   |         |
      +----------+   +--------------------------------------+   +---------+   y 626
        60 wide                                                   54 wide

`src/Game/era_turns.cpp` predicts the order, `era_marked_spells.cpp` handles
assignments and casting, and `era_battle_bars.cpp` draws both panels. The
`turns` integration group checks the rules. After preparing the oracle
sandbox and building EraOracle, `python3 era/tests/oracle/wide_battle.py`
plays four manual battles and a rematch in a private Wine prefix. It switches
display modes with a hero pane open, selects spells, checks the Combat page
and holds the configured health-bar key. A rematch restores the hero and
troops while retaining the last spell choice. Further fights cover a disabled
queue, cancelling and accepting quick combat, and a hero without a spellbook.
The last fight checks that the enemy enters the queue and marked spells
become available when placement ends. It aims Magic Arrow from the first
slot, checks the target's highlight in the queue, cancels and casts again.
The test also reloads all ten speeds
and checks the guild count on both the town and adventure map windows.
The first battlefield remains available as
`wide.raw`, a 1280 × 720 RGB565 image in the printed results directory.

GEM installs the guild count only above 607 pixels (0x100089A2). The town
and the Den of Thieves both report how many guilds the local player owns,
up to five, even though the den reveals all the rankings (0x100086B0).

## Attack orders on Defend

Without GEM, a right click on Defend calls WoG's `ChooseMonAttack`
(`Monsters.cpp` 6689, 0x7625E5). A local hero can turn off a shooter's
ranged attack, order a Harpy to stay after striking, or prevent a caster
from using its spells. Choosing ranged attacks or casting again restores
the shots or casts the stack had left. The orders last for the battle.
Ordinary melee stacks have no dialog, and the orders are unavailable
during placement and automatic play.

The native dialog at 0x1000FA10 ends as soon as the player chooses a row.
Original bug: the dialog draws a third row for a shooter with the return
talent, but the handler at 0x1000F9F1 accepts only the first two.
`ChooseAttack.dll` restores the game's help for Defend at 0x47265C and
provides a separate button to change the attack. The `battle-orders`
pictures cover the WoG choices. The battle window cases in `screens-*`
check ordinary stacks with and without GEM.

## The turn order bar (BattleQueue, `H3.ERA.BattleQueue.dll`)

### When it is there

The check runs at 0x4F80CE, at the start of the game (0x10002CF0). It compares the
width (0x403401) with 1076 and the height (0x4033FC) with 630 at 0x10002D18. On a
smaller screen the plugin does nothing but show one message, once, in front of the
main menu (0x4FBDBB, 0x10002CB0, a box with OK): "ERA.BattleQueue requires a minimum
resolution of", "1076x630", "in order to work." in three lines (0x1001B858; the text is
not in the Lang files).

There is no bar in a quick battle (0x46A080), while the cheat "gosolo" runs (0x691259)
and after the battle is decided (0x465410). The setting `Combat.BattleQueue` of
`ERA_SystemOptionsExtension.era` switches it on (standard) and off; it cannot be changed
while a battle window is open (0x10007580 there).

### The panel

- Built with the battle window (0x471FE8, 0x100028C0): item 11000, a picture of 54 x 630
  at (803, -4). It is filled with `DlgBluBk.PCX` in squares of 256 x 256 (0x10003D00) and
  framed with `hd_fr_lu`, `_ld`, `_ru`, `_rd`, `_u`, `_d`, `_l`, `_r.bmp`, 4 x 4 pixels each
  (0x10003E00). They are in WoG's `era_InterfaceAssets.pac`. If one is missing there is no
  frame.
- Built at the end of the battle's setup (0x462B63, 0x10002470), for i = 0 to 11: the cell,
  item 11100 + i (0x2B5C), 42 x 50 at (809, 52 i), and the text of the round, 46 x 32 at
  (803, 52 i - 1), `Verd10B.fnt`, color 1, to the right and at the top, item 0, not active, so
  that a click goes to the cell.
- The windows that a battle puts beside the field for a hero (0x46BEC5) and for a stack
  (0x46CA05) move 52 to the right if they stand right of the field (x > 0, 0x10002A10). The
  shadow of the battle window becomes 53 wider, at its right and at its lower edge, but not
  in a game with several players (0x44E2C0, 0x10002730; 0x4CE950).

### One cell (0x10001560)

1. Frame `BQframes.def`, group 0: the number of the player who owns the stack, 8 for nobody.
2. At (5, 4) the small picture, `cprsmall.def`, group 0, frame creature + 2; frame 0 without a
   stack. A tower shows `BQturret.pcx` (loaded at 0x4EEA81), or frame 0 if that is missing.
3. The number of creatures in `tiny.fnt`, color 1, in the middle and at the bottom of the
   place 41 x 15 at (1, 34). From 10000 on one decimal place with k, M or B (0x10004DE0 through
   0x10004EF6, "12.3k", "123.5k"). A tower has `BattleQueue.top_turret`, `BattleQueue.keep` or
   `BattleQueue.bottom_turret` of the Lang files there ("Top", "Mid.", "Bot.").
4. The text of the round only in the first cell of each round: the number of that round, "*"
   while the armies are placed. The number is `turn_number` + 1 + the round counted from the
   present one; without a placement before the battle it is 1 less (0x10001A90: 0x13D6C,
   minus 1 if 0x13D68 is 0 and 0x13D70 is not 0).

### The order of the turns

The list has 84 places. 0x10001E90 fills it from the present round (0) up to round 83
or until the list is full, whichever comes first (0x10002023, 0x100021BA).
In each round come both sides with 21 places each. Skipped are

- a stack without creatures and the ammunition cart; a tower whose wall section is destroyed
  (0xFF upper: section 5, 0xFB lower: section 13, 0xFE keep: section 14);
- in round 0 a stack that has had its turn (attribute 0x4000000);
- a stack that is blind (spell 62), paralysed (74) or petrified (70) for more rounds than this
  one is away: it returns in the round in which its spell ends;
- the catapult when it has nothing to shoot at. It looks for a section above 0 in the table
  0x63BE68. Original bug: it takes the state of the drawbridge (0x53A4) for the kind of the
  fortification. So the catapult disappears for good when the gate is broken (0), and with the
  bridge down (1) both towers and the keep count no more, with 2 the towers;
- while the armies are placed, every predicted round excludes war machines and the stacks of
  the side that does not place now (0x10002039, 0x132C0).

Each entry gets a phase, a kind, a speed and an index (side * 21 + place).

- Speed: in round 0 that of the stack now (0x4489F0). Later the speed without haste (spell 53)
  and prayer (48), if they have ended until then, and times the factor of slow (54) if that still
  lasts, at least 1. War machines have 0. Original bug (0x10002089): even with a duration
  of zero, the bar subtracts the old bonuses again. The game already took them off the
  speed when it cancelled the spells (0x4443DF, 0x444430).
- Kind: keep 0, upper tower 1, lower tower 2, catapult 3, creatures 4, ballista 5, first aid tent 6.
- Phase: 1 for the selected stack (0x132C8). Else, in round 0, 2 * (second phase + waited) + 2,
  minus 1 with a turn from good morale (attribute 0x1000000), at least 2 (0x10002172). "Second phase" is
  0x13DE4, "waited" the attribute 0x2000000. So 2 is a normal turn, 4 one after waiting. In later
  rounds it is always 2. Morale is not foreseen: a stack gets its second turn into the bar when
  the game has given it.

They are sorted (0x10001D30) by round, phase, kind, then by speed, in the phases 2 and 5 the
fastest first, in 3 and 4 the slowest first, then by index. Original bug: in phase 1 two different
speeds have no order.

Then the sides alternate (0x10001DA0): from the second place on, among all entries with the same
round, phase, kind and speed, the one with the lowest index of the side that did not have the
place before comes first. If there is none, the lowest index of the same side.

The first 12 go into the cells (0x10001870), without first aid tents that have nobody to heal: a
tent counts if its side has a stack that is hurt (0x58), alive and no war machine.

The bar is new after every action (0x4786B0 and its call by WoG, 0x75D358), after WoG's drawing of
an action (0x7157E6), at the end of the placement (0x474B9D, not in a game with several players)
and after the spell book (0x59ED32: only drawn again, with the panel, because the book may have
covered it). A new order takes the mark away. The turns of a computer change it in the same way.

### Mouse

There are no keys and no hints in the log line.

- The pointer on a cell (0x473A00, 0x10002A50, 0x10002340): the cell gets a border of 2 pixels, the
  first one in yellow (255, 255, 0), the others in light blue (0, 255, 255). The stack on the field
  gets its outline (0x4F1), unless it is the one whose turn it is (0x132C8). The field is drawn
  again (0x493FC0 with 1, 0, 0, 0, 1, 0).
- The pointer on a stack of the field marks its first cell with the same border: when the game
  writes the line for this stack (0x492E4A, for a hex of the columns 1 to 15 in the rows 0 to 11),
  when it looks for the target of a spell (0x59FABD, 0x10002840) and in the line of such a spell
  (0x5A8BF9, 0x10002BF0; for Resurrection 38 and Animate Dead 39 the dead stack that would rise).
  Without a stack or a cell for it the mark goes.
- The right button on a cell opens the window of the creature as on the field (0x468440 with
  1), for stacks on the field (hex below 187), not for towers. The left button does nothing.
- The end of the battle forgets the marks (0x475C51).

## The panel with spells (Game Enhancement Mod, `BattleSpellsPanel.dll`)

### When it is there

The check runs at 0x4EEAF2, in front of the main menu (0x10002560): the game is WoG's (the call at
0x588478 goes to 0x77928F), the width (0x401448) is at least 1076 at 0x10002570, the height (0x40144F)
at least 630. On a smaller screen nothing happens and nothing is said. There is no setting; the
module of the Game Enhancement Mod switches it.

A battle has it (0x471FF9, 0x100021F0) if a person plays one of the sides (0x54A4), but not both sides at
this computer (0x54A6). The side is the one of the player whom this computer shows (0x4CE6E0, 0x54A8,
0x54A6); it needs a hero (0x53CC) who can cast in this battle at all (0x41FA10).

### The panel

- Background, items 3400 (0xD48): 60 x 630 at (-63, -4) of `DiBoxBck.pcx`, in squares of 256. On it item
  3401 (0xD49), a frame of the eight pictures `hd_fr_*.pcx` (0x10002780), empty inside. WoG's archive has them
  as `.bmp` only.
- For i = 0 to 9 and y = 23 + 60 i:

| item | what | place | look |
| --- | --- | --- | --- |
| 3410 + i (0xD52) | border | (-58, y - 1), 50 x 38 | the game's second text color (0x6AAD18), drawn only on request |
| 3420 + i (0xD5C) | picture | (-57, y), 48 x 36 | `spellint.def`, frame spell + 1; frame 0 if empty |
| 3430 + i (0xD66) | key | (-56, y), 47 x 36 | "1" to "9", "0" in `verd10b.fnt`, color 1, right and bottom |

The key lies above the picture and takes the clicks.

- The windows that a battle puts left of the field for a hero and a stack (0x46BEC5, 0x46CA05, 0x10002410: x from
  -1 down or 1 to 199) move 59 to the left.
- The shadow of the battle window begins 59 further left and is 59 wider, for the first two shadows of this
  window (0x44E2C0, 0x10002450, kinds 7 and 8). Original bug: with the turn order bar it should be 53 wider
  again, but the plugin looks for the name "ERA.BattleQueue" while the bar calls itself "H3.ERA_BattleQueue".

### The spells

Each of the 8 players has 10 places with the number of a spell; below 10 means empty. They are the
player's own choice: nothing fills them by itself, not even a spell that was cast. All are empty when a map
starts (OnAfterErmInstructions, 0x100024C0). A saved game keeps them in the section
"igrik.BattleSpellsPanel": the length 320, then 8 * 10 numbers of 4 bytes (0x100024E0, 0x10002520). They
belong to the player, so another hero sees the same ones. The port uses the
`BattleBookmark` field of its own save trailer for the same 80 positions. A
rematch keeps the player's changes to these positions.

### Mouse and keys (0x473F55, 0x10001ED0)

These run where the game waits for the player, so not in the turn of a computer, and before the game
sees the message, which gets it afterwards in every case.

- The pointer on a place writes "{3:} Name of the spell" into the log line (0x4729D0), for an empty place the
  number with the empty text 508.
- The left button opens the list below. A chosen spell goes to the place and is drawn at once. A spell may
  stand in several places. With Ctrl held the place becomes empty.
- The right button on a filled place shows the spell as the spell book does (0x10001AA0): its picture and its
  text for this hero on this ground (0x59BDA0), as a popup at the pointer.
- The keys 1 to 0 cast the spell of the place. Nothing happens for an empty place, while the armies are placed
  or when the hero has cast in this round (0x54B4), unless the cheat for that is on (0x13D74). If the hero does
  not have the spell in this battle (0x430) a box shows the text 675. If the spell points are too few
  a box shows the spell's picture, its name in yellow and the text 207 with the needed and
  present points. The check at 0x1000214C passes the caster's own army and the ground to
  0x4E54B0. This can change the preview when a Pegasus is present. The ordinary casting
  path (0x59EF60) still checks the opposing army and selects the target as in the spell book.

### The list of spells (0x10001C90, window procedure 0x10001B50)

It has the spells of the hero that are usable now (0x430, numbers 10 to 69: only those of a battle), in the
order of their numbers, up to 8 in a line. Without any it does not open.

- Size: 38 + 50 * min(n, 8) wide, 96 + 38 * (n / 8) high. It opens at the pointer; at the lower edge of the
  screen it moves up until 16 pixels are left.
- Background and frame are those of a message box, `DiBoxBck.pcx` and `dialgbox.def` in the player's color
  (0x10001150).
- Picture n: item = number of the spell, 48 x 36 at (20 + 50 * (n % 8), 20 + 38 * (n / 8)), `spellint.def`,
  frame spell + 1.
- At the bottom item 4, 18 high at (8, height - 26), as wide as the window minus 16: a line with the background
  `HD_TStat.pcx`, `smalfont.fnt`, color 1, centred. It shows the name of the spell below the pointer. No
  archive of the released mods has this picture; it comes with the HD mod.
- The left button on a spell chooses it. The right button shows its text. Escape or a click outside closes
  the list without a choice.
