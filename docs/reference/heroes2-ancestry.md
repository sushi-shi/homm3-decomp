# What Heroes III took from Heroes II

**Yes, a great deal.** Heroes III was built on the Heroes II source. Its managers,
windows and widgets, input queue, adventure map, combat and town code all come from
there. Some of that code is still the same statement for statement, mistakes included,
and a few pieces go back to Heroes I.

The strategic computer player, the graphics formats, most of the networking and the map
editors were written anew.

## The numbers

Counts are for the game program itself: 3,313 functions with an address in
Complete, 1.62 MB. The random map generator, the editors, zlib and other libraries are
not in them.

| | Heroes III functions | Heroes II functions |
| :-- | --: | --: |
| Carried over nearly unchanged | 209 | 191 |
| Carried over and extended | 354 | 321 |
| **Heroes II code still recognisable** | **563** | **512** |
| Same design, rewritten | 220 | 214 |
| Same data or rules only | 11 | 11 |
| Shared name, body too small to tell | 73 | 74 |

A function is counted once, under its strongest finding. One Heroes II function can live
on in several Heroes III functions, and the other way round.

- **Share of Heroes III:** 491 of the 563 have their own address. They are 15% of the functions and
  hold 25% of the code. The other 72 were expanded inside
  their callers or are never called.
- **That 25% is an upper limit.** An extended function also holds new code. Comparing token by token,
  about 8% of the game's source lines up with Heroes II; unrelated functions would give
  about 1%.
- **Share of Heroes II:** 512 of its 1,387 functions (37%), holding 53% of its code, have
  a recognisable descendant.

| Shared by name in both games' own symbols | Count |
| :-- | --: |
| Functions | 609 of the 1,363 named Heroes II game functions |
| Global variables | 245 of 947 |
| Classes and structures | 43 of 74 |
| Source files | 53 of 95 |

**How sure is this?** That Heroes III descends from Heroes II's source is certain. The
exact counts are not: each pair was read once, and the line between "extended" and
"rewritten" is a judgement. Counting only high-confidence rows leaves 345 functions with an
address, 19% of the code. The
real total may also be higher, because a renamed function had to be noticed to be counted.

## Why it cannot be coincidence

The Heroes II executable (Price of Loyalty 2.0) and the Heroes III Dreamcast release both
kept original names from New World Computing. The points below rest on those names, on the
compiled programs, or on both. Only the pairing of fields also relies on our reading of what
each Heroes II field does.

- **Functions stand in the same order.** Of 530 shared functions in 39 pairs of files, 493 come in
  the same order in both games. In `command.cpp` it is all 21, in `townmgr.cpp` all 24, in
  `game.cpp` 59 of 61. Shuffled, `game.cpp` would give about 13.
- **Parameters agree.** 369 shared functions have the same parameter types, 175 of them with at
  least one parameter. `DoBolt` takes seventeen integers in both.
- **Fields stand in the same order.** In 20 classes, 337 fields could be paired by position,
  type and use; 313 keep their order. `widget` keeps all 11 Heroes II fields, and
  all 26 that pair in `townManager` are in order.
- **Tables are identical.** The 256-byte table that shapes the edge of the unexplored area is the
  same byte for byte. It is already in Heroes I.
- **Hidden names fit.** VC6 places uninitialized variables by a hash of their names, so the
  shipped program shows which names are possible. Fourteen Heroes II names could be tested this way
  after being matched by use, and all fourteen fall in the right place. In the marketplace alone nine
  do, five of them in one unbroken order with their neighbours. See
  [the names taken from Heroes II](#names-in-our-source-that-come-from-heroes-ii).
- **Misspellings survive.** Both games call a table `fTradingPostEfficency`.
- **Mistakes survive.** See [the shared bugs](#shared-bugs).

## Three examples

Casts and wrapper macros are left out. Field and local names come from the
reconstructions and prove nothing.

### Adding a widget to a window

`heroWindow::AddWidget`: Heroes III `src/Game/window.cpp`, `0x005fecb0`; Heroes II
`src/BASE/WINDOW.cpp`, `0x004cf3c0`. Our two reconstructions named the ends of the list
the opposite way round, so read Heroes II's `next` as `previous` and its `head` as `tail`.
The statements then match one for one.

```cpp
// Heroes II                                    // Heroes III
if (current == NULL) {                          if (!current) {
    newWidget->m_prev = m_widgetListTail;           newWidget->nextWidget = headWidget;
    newWidget->m_next = NULL;                       newWidget->prevWidget = NULL;
    m_widgetListTail = newWidget;                   headWidget = newWidget;
    if (m_widgetListHead == NULL)                   if (!tailWidget)
        m_widgetListHead = newWidget;                   tailWidget = newWidget;
} else if (current->m_prev == NULL) {           } else if (!current->nextWidget) {
    newWidget->m_next = m_widgetListHead;           newWidget->prevWidget = tailWidget;
    newWidget->m_prev = NULL;                       newWidget->nextWidget = NULL;
    m_widgetListHead->m_prev = newWidget;           tailWidget->nextWidget = newWidget;
    m_widgetListHead = newWidget;                   tailWidget = newWidget;
}                                               }
```

The first branch has the same bug in both: the widget that used to be at that end is never
linked to the new one, so a walk from the other end misses it. Heroes I has this function
too, with the same bug (`0x0046d817` in the 2003 Buka release).

### The rumour that mixes up X and Y

`game::SetSpecialRumour` in Heroes III (`src/Game/game.cpp`, `0x004cd170`) comes from
`game::SetupNewRumour` in Heroes II (`src/SOURCE/GAME.cpp`, `0x0048558f`). It tells the player
in which part of the map the buried treasure lies, and looks at the X coordinate every time.

```cpp
// Heroes II: the ultimate artifact
if (!(width * 0.33 <= m_ultimateArtifactX || height * 0.33 <= m_ultimateArtifactX))
    direction = 7;    // north-west
else if (!(width * 0.33 <= m_ultimateArtifactX || m_ultimateArtifactX <= height * 0.66))
    direction = 5;    // south-west

// Heroes III: the grail
if (ultimateX < sMapHeader.Size * 0.33 && ultimateX < sMapHeader.Size * 0.33)
    iLoc = MAP_DIRECTION_NORTHWEST;
else if (ultimateX < sMapHeader.Size * 0.33 && ultimateX > sMapHeader.Size * 0.66)
    iLoc = MAP_DIRECTION_SOUTHWEST;
```

The tests continue through the same eight directions in the same order. On a square map only three
answers are possible: north-west, centre and south-east. Earlier in the same function both games
make up to 200 attempts at a different rumour, and then `goto` a label inside the `else` branch.

### Drawing a lightning bolt

`combatManager::DrawBolt`: Heroes III `src/Game/spells.cpp`, `0x005a5440`; Heroes II
`src/SOURCE/SPELLS.cpp`, `0x004254ed`.

```cpp
// Heroes II                                    // Heroes III
previousX = bolt->currentX;                     iLastX = psBolt->m_x;
previousY = bolt->currentY;                     iLastY = psBolt->m_y;
widthFirst = bolt->widthFirst;                  spanFirst = psBolt->m_spanFirst;
widthLast = bolt->widthLast;                    spanLast = psBolt->m_spanLast;
widthRollResult = Random(7, 12);                iUseThicknessStopOffset = Random(7, 12);
for (step = 0; step < stepCount; ++step) {      for (i = 0; i < iDrawLength; i++) {
    bolt->currentX = sin(bolt->baseAngle)           psBolt->m_x += sin(psBolt->m_angle);
        + bolt->currentX;
```

Neither game uses the random number.

## Shared bugs

These are wrong or pointless in the same way in both games. Each was checked in both sources.

| What goes wrong | Heroes III | Heroes II |
| :-- | :-- | :-- |
| The treasure rumour uses X for both axes | `game::SetSpecialRumour`, `0x004cd170` | `game::SetupNewRumour`, `0x0048558f` |
| Adding a widget or window at one end of the list leaves a link unset | `heroWindow::AddWidget`, `0x005fecb0`; `heroWindowManager::AddWindow`, `0x006023b0` | `0x004cf3c0`; `0x004cac80` |
| Removing the widget at one end can empty the whole list | `heroWindow::RemoveWidget`, `0x005fed60` | `0x004cf500` |
| Measuring a text that contains a newline never ends | `font::LineWidth`, `0x004b5920` | `0x004c7950` |
| When all sound channels are busy, the last one of a group is never reused | `soundManager::MemorySample`, `0x0059a210` | `0x004cd7f0` |
| In a network battle, the first player's gold is not updated (`> 0` where `>= 0` was meant) | `ReceiveHeroTownData`, `events.cpp` | `EVENTS.cpp:8373` |
| The next player is never considered when control of the map passes on | `ComputeAdvNetControl`, `0x0041a660` | `0x00469fc2` |
| The hero's experience bonus against retreating is an integer division, so it is 0 below 200,000 experience | `combatManager::AICheckRetreat`, `0x0041e570` | `0x004c0790` |
| The average bolt angle is an integer division and always comes out as 0 | `combatManager::ResetBoltAngle`, `0x005a5260` | `0x004251cd` |
| An empty row in the kingdom overview passes the check | `game::ProcessIconSelect`, `0x0051ee50` | `0x0040ab6c` |

One limit became a bug in Heroes III. `hero::GetMobility` (`0x004e4990`) gives computer heroes extra movement
only for players 0 to 5. Heroes II had six players; Heroes III has eight.

## By area

Each table lists the clearest cases. All 932 function rows are in
[heroes2-ancestry.tsv](heroes2-ancestry.tsv).

### Managers and main loop

| Heroes III | Heroes II | Finding | What decides it |
| :-- | :-- | :-- | :-- |
| `executive::MainLoop`<br>Game/exec.cpp, `0x004b0e40` | `executive::MainLoop`<br>BASE/EXEC.cpp, `0x004d1a90` | nearly unchanged | Same loop over the managers. Heroes I has almost the same body. |
| `executive::AddManager`<br>Game/exec.cpp, `0x004b0b20` | `executive::AddManager`<br>BASE/EXEC.cpp, `0x004d18e0` | nearly unchanged | Same priority search and three insertion cases |
| `PollSound`<br>Game/kb.cpp, `0x004ed490` | `PollSound`<br>SOURCE/KB.cpp, `0x00496450` | extended | Same work at 110 and 200 ms. The third interval, 300 ms, is live in Heroes II and a dead constant in Heroes III (seen in SoD 3.1) |
| `SetupCDRom`<br>Game/kb.cpp, no address of its own | `SetupCDRom`<br>SOURCE/KB.cpp, `0x00496cd9` | nearly unchanged | Same four error cases, and a needless `exit(0)` after `EarlyShutdown`, which already exits |
| `RobAppBlit`<br>Game/wingraph.cpp, `0x005ffe70` | `DDAppPaint`<br>SOURCE/wingraph.cpp, `0x00435601` | extended | Tests the result of `Lock` twice with nothing in between, as `DDAppPaint` does |
| `DDSD`<br>Game/wingraph.cpp, `0x006006e0` | `DDSD`<br>SOURCE/wingraph.cpp, `0x00435e4f` | extended | Same DirectDraw error report, same re-entry guard, same unused zero |

`baseManager` and `executive` keep every field in order. **New:** exceptions around nested
managers, and suspending the adventure manager without closing it. **Dropped:** WinG drawing.

### Windows and widgets

| Heroes III | Heroes II | Finding | What decides it |
| :-- | :-- | :-- | :-- |
| `heroWindow::AddWidget`<br>Game/window.cpp, `0x005fecb0` | `heroWindow::AddWidget`<br>BASE/WINDOW.cpp, `0x004cf3c0` | nearly unchanged | Same statements, same missing link (first excerpt) |
| `heroWindow::RemoveWidget`<br>Game/window.cpp, `0x005fed60` | `heroWindow::RemoveWidget`<br>BASE/WINDOW.cpp, `0x004cf500` | nearly unchanged | Same second unlink, which can empty the list by mistake |
| `heroWindowManager::AddWindow`<br>Game/winmgr.cpp, `0x006023b0` | `heroWindowManager::AddWindow`<br>BASE/WINMGR.cpp, `0x004cac80` | nearly unchanged | Same missing link in the window list |
| `textEntryWidget::SetupDisplayString`<br>Game/textntry.cpp, `0x005bb660` | `textEntryWidget::SetupDisplayString`<br>BASE/Textntry.cpp, `0x004d9570` | nearly unchanged | Same scroll loop that can only run once |
| `font::LineWidth`<br>ResourceManager/font.cpp, `0x004b5920` | `font::LineWidth`<br>BASE/FONT.cpp, `0x004c7950` | nearly unchanged | Same loop that never ends on a newline |
| `TViewWorldWindow::WindowHandler`<br>Game/viewwrld.cpp, `0x005fcb10` | `ViewWorldDialogHandler`<br>SOURCE/Viewwrld.cpp, `0x00434c1a` | extended | Same radar arithmetic, with the drag limited at 2 pixels a tile |

The widget message codes are the same: 2 to 9, and 51 to 59. Heroes III still lists codes 54 to 59, which
set, add and delete list box items, although it has no list box. **New:** a class for each window instead of a
free message handler, the slider, scrolling text. **Dropped:** windows loaded from `.bin` files,
list boxes and drop-down lists.

### Input and sound

| Heroes III | Heroes II | Finding | What decides it |
| :-- | :-- | :-- | :-- |
| `inputManager::GetEvent`<br>Game/inputmgr.cpp, `0x004ec590` | `inputManager::GetEvent`<br>BASE/INPUTMGR.cpp, `0x004ce2f0` | nearly unchanged | Same 64-entry ring |
| `inputManager::PeekEvent`<br>Game/inputmgr.cpp, `0x004ec640` | `inputManager::PeekEvent`<br>BASE/INPUTMGR.cpp, `0x004ce3a0` | nearly unchanged | Copy of `GetEvent` without the increment; still takes the index modulo 64 |
| `soundManager::MemorySample`<br>Game/soundmgr.cpp, `0x0059a210` | `soundManager::MemorySample`<br>BASE/soundmgr.cpp, `0x004cd7f0` | nearly unchanged | Same channel table, same wrap mistake |
| `SetupCDDrive`<br>Game/misc.cpp, `0x0050c1c0` | `SetupCDDrive`<br>BASE/Misc.cpp, `0x004c5a60` | extended | Same drive search, MCI commands and `Sleep(3000)`, two tries |
| `GenerateUniqueSystemID`<br>Game/misc.cpp, no address of its own | `SetGameDefaults`<br>BASE/Misc.cpp, `0x004c49a0` | nearly unchanged | Same recipe for a three-character machine name |

**New:** MP3 music. **Dropped:** MIDI and CD audio playback. Mouse drawing was largely rewritten.

### Resources

Almost everything here is new. Heroes III has the `GetBackdrop`, `GetFont`, `GetPalette` and `GetSample`
functions of Heroes II under a class now spelled `ResourceManager`, but with new bodies. Archives (LOD), sprites (DEF)
and 16-bit and 24-bit pictures are new, and Heroes II's many icon drawing routines are gone. The creature sound names survive:
both games build `%sattk.82M`, `%smove.82M`, `%skill.82M` and four more.

### Adventure map

| Heroes III | Heroes II | Finding | What decides it |
| :-- | :-- | :-- | :-- |
| `advManager::GetCloudLookup`<br>Game/advmgr.cpp, `0x0040f8c0` | `advManager::GetCloudLookup`<br>SOURCE/ADVMGR.cpp, `0x0045b7d3` | nearly unchanged | Same eight neighbour tests feeding the same 256-byte table |
| `advManager::InsertSound`<br>Game/advmgr.cpp, `0x00418c10` | `advManager::InsertSound`<br>SOURCE/ADVMGR.cpp, `0x00466ef0` | nearly unchanged | Same insertion steps, and the same `^=` where the refresh path uses `|=` |
| `advManager::TrimLoopingSounds`<br>Game/advmgr.cpp, `0x0041a1e0` | `advManager::TrimLoopingSounds`<br>SOURCE/ADVMGR.cpp, `0x004695f7` | nearly unchanged | Same limits, taken from the sound buffer size and the map size |
| `advManager::SetHeroContext`<br>Game/advmgr.cpp, `0x00417b20` | `advManager::SetHeroContext`<br>SOURCE/ADVMGR.cpp, `0x00464318` | extended | Same order, same argument that is always true |
| `ComputeAdvNetControl`<br>Game/advmgr.cpp, `0x0041a660` | `ComputeAdvNetControl`<br>SOURCE/ADVMGR.cpp, `0x00469fc2` | nearly unchanged | Same loop that skips the next player |
| `advManager::DoEventStables`<br>Game/events.cpp, `0x004a60a0` | `advManager::GenericSiteEvent[STABLES]`<br>SOURCE/EVENTS.cpp, `0x004aed38` | nearly unchanged | Same two constants stored and never read |
| `advManager::DoEventPrison`<br>Game/events.cpp, `0x004a3eb0` | `advManager::JailEvent`<br>SOURCE/EVENTS.cpp, `0x004af652` | extended | Same assignments in nearly the same order |
| `advManager::DrawGround`<br>Game/advmgr.cpp, `0x00412900` | `advManager::DrawCell[border]`<br>SOURCE/ADVMGR.cpp, `0x0045bb7c` | extended | Same tree of map-edge cases |

`advManager::DoEvent` (`events.cpp`, `0x004aaaa0`) keeps the steps around a visit; the large `switch` became separate
functions, many of them close to the old cases. **New:** the second map level, the panels at the lower right,
quick-view windows, creature banks, the rule for creatures that join, and most of the path search for travel spells.
**Dropped:** the Sphinx, Daemon Cave and passwords.

### Combat

| Heroes III | Heroes II | Finding | What decides it |
| :-- | :-- | :-- | :-- |
| `combatManager::DoBolt`<br>Game/spells.cpp, `0x005a5c20` | `combatManager::DoBolt`<br>SOURCE/SPELLS.cpp, `0x00425c4c` | nearly unchanged | Same algorithm, with an argument nobody reads and a pass count that is always 1 |
| `combatManager::DrawBolt`<br>Game/spells.cpp, `0x005a5440` | `combatManager::DrawBolt`<br>SOURCE/SPELLS.cpp, `0x004254ed` | nearly unchanged | Same stepping and clamping, same wasted random number (third excerpt) |
| `combatManager::ResetBoltAngle`<br>Game/spells.cpp, `0x005a5260` | `combatManager::ResetBoltAngle`<br>SOURCE/SPELLS.cpp, `0x004251cd` | nearly unchanged | Same average, lost to integer division |
| `combatManager::AICheckRetreat`<br>Game/ai.cpp, `0x0041e570` | `combatManager::AICheckRetreat`<br>SOURCE/AI.cpp, `0x004c0790` | extended | Same thresholds in the same order: 0.16, 0.06, 0.05, 0.04, 10000, 5000, 0.015, 200000, 0.03 |
| `combatManager::GetControl`<br>Game/command.cpp, `0x004782d0` | `combatManager::GetControl`<br>SOURCE/COMMAND.cpp, `0x004302d0` | extended | Same test of a player number against 0 |
| `combatManager::InLineOfSight`<br>Game/cmbtmgr.cpp, `0x00467840` | `combatManager::ShotIsThroughWall`<br>SOURCE/CMBTMGR.cpp, `0x00495559` | extended | Same ray trace under a new name |
| `combatManager::PowEffect`<br>Game/cmbtmgr.cpp, `0x00468990` | `army::PowEffect`<br>SOURCE/ARMY.cpp, `0x0045036a` | extended | Same frame schedule, moved from the stack to the manager |
| `combatManager::CombineGroups`<br>Game/cmbtmgr.cpp, no address of its own | `combatManager::CombineGroups`<br>SOURCE/CMBTMGR.cpp, `0x0048ff0a` | nearly unchanged | Same loops without a `break`; nothing calls it any more |

`combatManager` is the best-preserved large class: 60 fields pair, and 52 are in the same order. The four unused skill tables
(`gfSSLogisticsMod` and its neighbours in `global.cpp`) also have the Heroes II values. **New:** the computer's choice of
moves and spells, area effects, siege targets, turn order and all the combat windows.
**Dropped:** captains and bad luck.

### Strategic computer player

| Heroes III | Heroes II | Finding | What decides it |
| :-- | :-- | :-- | :-- |
| `IncrementHourGlass`<br>Game/philai.cpp, no address of its own | `philAI::IncrementHourGlass`<br>SOURCE/PHILAI.cpp, `0x004438b5` | nearly unchanged | Same hourglass step |
| `ComputeUpgradeValue`<br>Game/philai.cpp, no address of its own | `philAI::ComputeUpgradeValue`<br>SOURCE/PHILAI.cpp, `0x00443ba7` | nearly unchanged | Same upgrade value, multiplied by 1.2 |
| `ValueOfMapArtifact`<br>Game/philai.cpp, no address of its own | `philAI::EvaluateArtifactEvent`<br>SOURCE/PHILAI.cpp, `0x00446362` | extended | Same price cases for a guarded artifact |
| `philAI::DoAI`<br>Game/philai.cpp, `0x00525e80` | `philAI::DoAI`<br>SOURCE/PHILAI.cpp, `0x00439631` | rewritten | Only the outer frame of the turn is alike |

The class `philAI` kept its name and six of its function names, but no scoring, battle-odds or buying formula of Heroes II was found in
`philai.cpp` or `ai_player.cpp`. A few numbers did survive, such as the rule that keeps a hero in town on day 7 when the
best target is worth less than 75.

### Game state and save files

| Heroes III | Heroes II | Finding | What decides it |
| :-- | :-- | :-- | :-- |
| `game::SetSpecialRumour`<br>Game/game.cpp, `0x004cd170` | `game::SetupNewRumour`<br>SOURCE/GAME.cpp, `0x0048558f` | extended | Same 200 tries, same jump into the `else` branch, same X-for-Y mistake (second excerpt) |
| `GenerateStandardFileName`<br>Game/game.cpp, no address of its own | `GenerateStandardFileName`<br>SOURCE/GAME.cpp, `0x00471d89` | nearly unchanged | Same name filter, left by setting the index to 999; never called |
| `game::SetupPuzzlePieces`<br>Game/game.cpp, `0x004baf00` | `game::SetupPuzzlePieces`<br>SOURCE/GAME.cpp, `0x00471500` | extended | Same curve `(r*r + r) / 2`, and the obelisks counted three times |
| `game::PerWeek`<br>Game/game.cpp, `0x004c8780` | `game::PerWeek`<br>SOURCE/GAME.cpp, `0x0047d10b` | extended | Same weekly steps, same flag cleared by subtraction |
| `game::PerMonth`<br>Game/game.cpp, `0x004c8f40` | `game::PerMonth`<br>SOURCE/GAME.cpp, `0x0047ec44` | extended | Same month rolls; a plague halves the creatures |
| `playerData::save`<br>Game/game.cpp, `0x004ba670` | `playerData::Write`<br>SOURCE/GAME.cpp, `0x004708b0` | extended | Many fields in the same order; each game added its own |

`diff.cpp`, which finds the changes between two saved games, does a Heroes II job with new code. The save format is new: it has version
numbers and error checks. **New:** campaigns, the new-game screen, the high-score screen, quests, victory conditions and random artifacts.

### Heroes and towns

| Heroes III | Heroes II | Finding | What decides it |
| :-- | :-- | :-- | :-- |
| `hero::GetMobility`<br>Game/hero.cpp, `0x004e4990` | `hero::CalcMobility`<br>SOURCE/HERO.cpp, `0x0046c526` | extended | Same computer bonuses of 75 and 50, still limited to six players |
| `hero::CheckLevel`<br>Game/hero.cpp, `0x004da720` | `hero::CheckLevel`<br>SOURCE/HERO.cpp, `0x0046d83f` | extended | Same level loop, same unread count of levels gained |
| `THeroScreenWindow::UpdateHeroScreenStatusBar`<br>Game/hero.cpp, `0x004db660` | `UpdateHeroScreenStatusBar`<br>SOURCE/HERO.cpp, `0x0046e0be` | extended | Same ladder of texts, numbered 1 to 24 |
| `swapManager::SwapMons`<br>Game/swapmgr.cpp, `0x005b0da0` | `swapManager::SwapMons`<br>SOURCE/SWAPMGR.cpp, `0x004559cb` | nearly unchanged | Counts the stacks, ignores the count and calls `GetNumArmies` |
| `recruitUnit::Close`<br>Game/recruit.cpp, `0x005502d0` | `recruitUnit::Close`<br>SOURCE/RECRUIT.cpp, `0x0048b6e7` | nearly unchanged | Still tests a "purchased" flag that nothing sets any more |
| `THallWindow::WindowHandler`<br>Game/castle.cpp, `0x00461ab0` | `CastleHandler`<br>SOURCE/Castle.cpp, `0x0041e0fb` | extended | Same search for the clicked building, result ignored |
| `GetCategoryStats`<br>Game/townmgr.cpp, `0x005dee70` | `GetCategoryStats`<br>SOURCE/TOWNMGR.cpp, `0x0041b692` | nearly unchanged | Same thieves' guild statistics |
| `game::ProcessIconSelect`<br>Game/overview.cpp, `0x0051ee50` | `game::ProcessIconSelect`<br>SOURCE/Overview.cpp, `0x0040ab6c` | extended | Same row check, off by one |

The first 14 secondary skills keep their numbers, from Pathfinding (0) to Estates (13); 14 new ones follow.
**New:** splitting stacks, moving artifacts between heroes, the tavern, hiring heroes and the university.

### Networking

Shared: some setup and player-management functions, and names such as `gsThisNetPlayerInfo` and `RMT%sRC.BIN`. The transport code is new
(DirectPlay classes). Heroes II's modem, NetBIOS and Winsock code is gone.

### Editors and random map generator

No related function was found. The Heroes III editors are MFC programs with their own classes, and the random map
generator shares nothing visible with the one in the Heroes II editor (`RANDOM.cpp`, Gold 2.1).

## What came from Heroes I

Of the 512 Heroes II functions with a descendant, 341 have a function of the same name in the
Heroes I reconstruction. By token similarity, 99 of those bodies are already close to the Heroes II version, among them `AddWidget`, `RemoveWidget` and
`executive::MainLoop`. The `in_heroes1` column of the TSV gives this automatic estimate. Heroes I
names were partly taken from Heroes II, so only the bodies count here.

The lightning code, the rumour function and the skill tables were not found in Heroes I.

## Looks related, but is not

- **Numbering.** Spells, map objects, terrain and town buildings were all renumbered.
- `combatManager::ManaRefreshValue` and similar short formulas, message handlers that are a plain `switch` over button ids,
  and loops that save an array. They resemble many functions in both games.
- `QuickDistance` and `is_in_patrol_radius`; `CleanUpData` and `~t_scenario`; `ClearWinLoseBottom` and `UnloadTown`;
  `fullMap::Write` and the Heroes III `save` functions.
- `compress` and `uncompress`. In Heroes II they belong to an early bzip, in Heroes III to zlib.
- **Bugs that only one game has.** Heroes II misses the Curse effect in `DamageEnemy`, and loses the gold value of flotsam. Heroes III
  corrected both.
- **Shared libraries.** The C runtime, DirectDraw, DirectPlay, Miles and Smacker appear in both. They are not New World Computing's code and are not
  counted.

## Names in our source that come from Heroes II

Where Heroes III has no original name of its own, the source uses the original name from Heroes II's
symbols for the same item: 44 so far, such as `leftResource` and `rightResource` in the
marketplace, `gpHVHero` on the hero screen and `giCloudType` for the fog table.
[original-names-heroes2.tsv](original-names-heroes2.tsv) lists each with its support:

- 14 are uninitialized variables whose name also fits their place in the shipped program;
- 6 are variables nothing uses. Five are left from the chat line of Heroes II's new-game
  screen, and one from its market;
- 3 hold the same initial value or table, such as the first random seed `0x08156a03`;
- 21 rest on the same use alone. The shipped program cannot confirm those spellings.

These other names follow the Heroes II *reconstruction*, so they are not evidence and are not counted: the message
ids, modifiers and dispatch results in `message.h`, the dialog kinds in `EMBType`,
`BUTTON_REPEAT_DELAY_TICKS`, and the CD check results in `misc.h`.

## Not settled

- **Extended or rewritten.** `DrawFrame`, `DoAttack`, `Walk`, `NormalDialog`, `ViewArmy` and `ProcessRandomObjects` keep the
  order of steps but few statements. Source or a debug build from between the two games would settle them.
- **`strip`.** The first 28 bytes of the Heroes III class are never used. Heroes II has a window pointer and 24 unused bytes
  there, and in both games X, Y and the strip kind follow at the same offsets. The gap is probably that old header. Later gaps
  remain unexplained.
- **Classes compared by name only.** `heroWindowManager`, `iconWidget`, `textWidget`, `town`, `SBolt` and a few others were
  not aligned field by field.
- **Dead constants.** Some leftovers, such as the 300 ms interval, are visible only in the unoptimized Shadow of Death 3.1 build. Whether Complete's
  source still had them cannot be seen in Complete.
- **When it was copied.** The evidence includes `DoEventStables`, which comes from the Stables that Price of Loyalty added.
  Heroes III therefore started from source at least as late as that expansion.

## How it was compared

Heroes III is `decomp-complete-4.0` at `24f4bcaf0`; Heroes II is `decomp-pol-2.0` at `515f2bfa` (and
`decomp-gold-2.1-buka` at `7b2d9280` for the editor).

1. Names, parameters and function order came from the debug records of the two original programs.
2. All 608 pairs with a native name on both sides and a Heroes III body were read, with their neighbours in the source where needed.
3. Every Heroes II function was also compared with every Heroes III function by calls, constants, strings and control
   flow. The closest matches for the functions without a namesake were read, which added 324 rows.
4. Classes were compared by field order, enumerations by value, and every named Heroes II table with all of Heroes III's data.

In the TSV, an entry such as `DoEvent[ARTIFACT guarded]` means one case of a larger function. Heroes II line numbers refer to the commit above.
