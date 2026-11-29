# Game source code review (round 2, second lane)

The second game lane of round 2 (2026-11-29) reviews a second set of game
sources in the manner of [the first lane's review](code-review.md). Its
files are `.cpp` only; headers belong to the header pass, so header changes
are listed below as proposals. Every change is meant to be behaviour- and
score-neutral and was checked with `homm3 build --fast UNIT` (game image);
see Validation.

## Method

Files were read whole, small exact units first. Bodies of non-exact
functions received comments only; what would change there is listed
under Findings. No file in this set carries a lever.

Literal domains were applied the way the first lane applied them (see its
table). A name was used only where the callee's parameter or the written
field fixes its domain, and only in exact functions. The first lane's
disposable helper (`names.py`, kept in the ignored `build/`) rewrote the
call-table domains; its long-line rewraps were then fixed by hand. The
hand-applied names:

| Site | Name |
| --- | --- |
| 800x600 desktop extents (window constructors, `heroWindowManager::open`, the fizzle clamps, `TPuzzleWindow`, `TAdventureMapWindow`) | `WINDOW_SCREEN_WIDTH/HEIGHT` |
| `drawWindow(..., -65535, 65535)` (decimal spelling) | `WINDOW_ALL_WIDGETS_LOW/HIGH` |
| `mouseManager` status stores and tests | `STATUS_ACTIVE` |
| `getBuildingName` index bases | `BUILDING_ID_TOWN_FIRST`, `BUILDING_ID_UPGRADE_FIRST` (the guards above them test those names) |
| `getPrimarySkill(2)` | `ePriSkillPower` |
| `s_lastSchool = (TSpellSchool)0` | `const_invalid_school` (as `reset()` writes it) |
| `bitmapBackedTextWidget` justify | `font::CENTER_JUSTIFIED` |
| spellbook exit `m_codeX/Y = 10` | `widget::WIDGET_END_DIALOG` |
| recruit gold index 6 | `GOLD` |
| recruit right-click qualifier `0x200` | `MESSAGE_MODIFIER_RIGHT` |
| backpack limit 64 | `HERO_BACKPACK_CAPACITY` |
| recruit animation timer `g_timers[0]` | `GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT` (as `main` reads it) |
| `(TCreatureType)-1` | `CREATURE_NONE` |
| recruit status and creature-frame ids | `RECRUIT_STATUS_ID`, `RECRUIT_CREATURE_0_ID` |
| Miles preferences 15/33/34 | `DIG_USE_WAVEOUT`, `DIG_USE_MSS_MIXER`, `DIG_DS_FRAGMENT_SIZE` (Mss.h) |
| `convertVolume(..., 100)` | `VOLUME_TYPE_100` |
| copied extents | `sizeof` of the field (the two `REG_SZ` writes, `setWinText`'s table bound) |

## Files fully reviewed

creature_bank, castle (setupCastle non-exact), slider, mousemgr,
puzzlewindow (matchPuzzle non-exact), victorylossconditions, window,
search (seedPosition non-exact), spellbookwindow, misc
(readPrefsFromRegistry non-exact), soundmgr, combatresultswindow (the
constructor is non-exact), winmgr, recruit.

Read, edits deferred: cursor and hiscore. The other game lane's edits to
these two files, and to drawing and findpath, land first. This lane's
remaining edits there are listed under "Deferred" and go on top of that
landing.

Domain pass applied and diff reviewed, body not read: adventuremapwindow,
army, armygrp, bottomviewsubwindow, event_record. Partly read: text (to
`initializeHighScoreDefaults`).

## Adopted changes

- Named constants as tabled above.
- Casts: `getSchoolFromPosition`'s C-style cast becomes `static_cast`; three
  `(TCreatureType)-1` casts become `CREATURE_NONE`.
- Comments:
  - Stale score narration removed or condensed where the function is now
    exact: `enter_trigger`'s 99.97% residual, and `check_adjacent_monster`'s
    93.26% probe, which is now dated.
  - Stale or detached notes fixed:
    - combatresultswindow's "no EGeneralTextIndex name is coined" roster
      removed (the sites use `GENERAL_TEXT_*`).
    - recruit's "NAME CONTRADICTED bVideoPaused" note removed (kbwin.h now
      names `g_remoteOn`).
    - winmgr's fadeToBlack comment (winmgr.cpp:1707) moved from above
      `nextFlashFrame` to `fadeToBlack`.
    - A truncated fragment in seedPosition merged.
    - misc's over-long comment line reflowed.
  - Two intentional fall-throughs in `enter_trigger` marked.
- Original bugs marked (below).

## Original bugs marked (not fixed)

| Site | Bug |
| --- | --- |
| `creature_bank.cpp` `initializeCreatureBankTraits` | the guard admits a 13-row sheet (two headers and one row per bank), but the loop reads one row per bank level: 2 + 11 * 4 |
| `soundmgr.cpp` `soundManager::open` | the bit-depth downgrade tests for 8-bit output and stores 8 again, so 16-bit output never retries at 8 bits and a failing 8-bit device retries forever |
| `soundmgr.cpp` `threadStopMP3` | appends to the 50-entry `g_mp3ResumePositions` with no bound check |
| `misc.cpp` `readPrefsFromRegistry` | queries up to 31 bytes into the 21-byte network name |
| `misc.cpp` `getAvailableDiskSpace` | the 32-bit product wraps once 4 GiB or more is free |
| `cursor.cpp` `validMove` | tests destY against `g_mapWidth` (harmless: maps are square); comment deferred |
| `puzzlewindow.cpp` `matchPuzzle` | the Y bound uses `g_mapWidth` (already documented there) |
| `winmgr.cpp` `fadeBlit` | clamps the height with `GetWidth` (already documented, DC line 1582) |

## Findings not applied

| Site | Finding | Reason |
| --- | --- | --- |
| `combatresultswindow.cpp` constructor | justify 0/1/2/5, `heroWindow` type 0x10, icon style 0x10, `m_creatureType != -1` would take `font::*`, `WINDOW_FLAG_SHADOWED`, `ICON_STYLE_PLAIN`, `CREATURE_NONE` | non-exact (99.86%): comments only |
| `misc.cpp` `readPrefsFromRegistry` | the 800/600 desktop clamp would read `WINDOW_SCREEN_*` | non-exact (95.93%) |
| `mousemgr.cpp` `update`, `checkUpdate` | 800/600 clipping is the screen extent | `window.h` is not included; adding an include changes the TU |
| `cursor.cpp`, `hero.h` | `m_flags & 0x40000` is the aboard-a-boat bit | no name; header proposal |
| `cursor.cpp` `validMove` | direction masks 0x83/0x38 (north and south rows) | no name exists |
| `recruit.cpp` | widget ids 0x1f4..0x230 without enumerators; dialog-exit 0x7800 | header proposals (`EXIT_BUTTON_ID` is class-scoped three times in `townmgr.h`) |
| `recruit.cpp` `updateCost`, `quickViewRecruit` | `i < 6` walks the non-gold resources | no name for that bound |
| `spellbookwindow.cpp` | `m_flags & 0x200` (damage spell), `videoPlay(0x24/0x25)`, help indices 0..10 | no names (header proposals) |
| `hiscore.cpp` | icon ids `1004 + i`/`1015 + i`, background id 500, rows 11, families 2 | no enumerators |
| `slider.cpp` `select` | the horizontal knob is a literal 16 wide, the vertical one `m_knobStart` | retail behaviour |
| `creature_bank.cpp` `splitSlot` | `m_armies[...] != -1` | `m_armies` is `int`; the creature domain is not fixed by its type |
| `window.cpp`, `winmgr.cpp` | broadcast results 1..2, `open` returning 3, manager ids 16/32/0x40/0x4000 | no proven names |
| `winmgr.cpp` | `s_screenLimits(0, 0, 799, 599)` | data initializer; left literal |
| `text.cpp` | loader loop bounds | deliberately the retail bounds (file comment) |

## Deferred (cursor, hiscore; after the other lane's landing)

Built and neutral here, then withdrawn so the coordinator's rebase stays
clean. Reapply them on top of main:
- cursor: `endMoveHero` `& 0x100` becomes `MAP_EXTRA_MONSTER`. `moveHero`'s
  stale "Residual 89.83%" paragraph shrinks to the `oldBoat` scope note.
  `validMove` gets a bug comment. The `hs_stand_e` change is already the
  other lane's.
- hiscore: `resetHighScores` `strncpy(..., 41)` becomes `sizeof(field)`.
  `THighScoreWindow` gets the `WINDOW_SCREEN_*` extent and button ids
  `CAMPAIGN_ID`/`STANDARD_ID`/`RESET_ID`. `update()`'s comment loses
  `field_58`/`field_54` and the stale "text indices are raw" sentence.
  Check which of these the other lane already made.
- drawing, findpath: this lane's `getSpellTime` names duplicate the other
  lane's; nothing else is pending.

## Header proposals (for the header pass)

1. `hero.h`: name the `m_flags` bit `0x40000` (aboard a boat), used by the
   hero.h inlines and cursor.cpp.
2. `recruit.h`: enumerators for the recruit window ids 0x1f4 (cost label),
   0x1f8/0x1fc (cost icons), 0x200/0x204 (per-troop costs), 0x209
   (available), 0x210/0x211 (total icons), 0x212/0x213 (totals),
   0x216/0x21e bases (creature icon/background), 0x222, 0x226 (title) and
   0x230 (status bar).
3. `townmgr.h`: a namespace-scope name for the dialog-exit id 0x7800, used
   outside the three classes that declare `EXIT_BUTTON_ID`.
4. `smackmgr.h` `EVideoId`: the spellbook page-turn videos 0x24 (back) and
   0x25 (forward).
5. `armygrp.h` `TSpellTraits::m_flags`: a name for bit 0x200 (damage
   spells, spellbook description).
6. `spellbookwindow.h`: an enum for `convertID2HelpID`'s help indices.
7. `hiscore.h`: the creature icon id bases 1004/1015 and CHSInputDlg's
   background id 500.
8. `armygrp.h`: the RoE creature count 118 (already a first-lane lead); the
   high-score table `g_highScoreCreatureTable[118]` is another user.

## Validation

An all-units game `homm3 build --fast` ran first, without these edits:
4757/4830, no MAX change. Then the 21 touched units were rebuilt with
`homm3 build --fast UNIT...`, still including the four deferred files: no
per-function MAX change in any unit.

## Batch 6

New rule (from the integration of the other lane): a function whose CUR is
below 100 counts as non-exact even when it is banked at MAX 100. Editing
its tokens resets MAX to CUR, and the build does not report that. The
local `names.py` skip list is now built from `cur < 100 or max < 100`. In
this lane's units, the only such function that is not otherwise
non-exact is `game::overview` (CUR 99.98, MAX 100). Every hand edit
below was checked against that list.

Read whole: adventuremapwindow, bottomviewsubwindow, smackmgr, findpath,
and the rest of text. Partly read: drawing, up to `updateMouseGrid`.
Not reached this batch: drawing (rest), army, armygrp, event_record,
ai_combat, dxplay, wingraph, and the item-4 units (spells, overview,
viewwrld, viewarmywindow, seerhut, philai).

Adopted:
- adventuremapwindow `open`: the immersion area uses `WINDOW_SCREEN_*`.
- smackmgr:
  - `MB_OK` for the four error boxes.
  - The archive header reads use `sizeof` of their counts and of
    `VideoHeaderStruct`/`SoundHeaderStruct` (both have SIZE asserts).
  - A note that `m_smkAudioStem != ""` compares pointers and holds only
    through literal pooling.
  - A data note on the descriptor table's repeated rows: rows 43/44 are
    both NeutralC, and row 98 is Evil2C where H3x2_HSb would fall.
- findpath:
  - `getTerrainCost`'s mastery stores use `eMasteryExpert`/`eMasteryInvalid`.
  - `getSpellLevel(8)` becomes `SPELL_DIMENSION_DOOR` (3 sites), and the
    comment explaining the literal is dropped (it is stale).
  - Two data comments that sat on the wrong definitions are moved back,
    and the truncated `calcTerrainCost` note is repaired.
  - The `testPossibleDirections` residual paragraph is condensed (that
    function is exact now).
  - A bug note in `markTeleport`.
- bottomviewsubwindow: the new-turn note moves from above the base
  `animate()` to its constructor and is corrected (a four-slot table, and
  named captions instead of text rows 64/65). The enemy-turn note gets back
  its lost heading (bottomviewsubwindow.cpp:599), and "general text 631"
  is replaced.
- drawing: a stale "Text row 297" comment is removed.

Original bugs marked:
- `findpath.cpp` `markTeleport`: a two-hex enemy's front hex is marked
  twice, and its second hex never.
- `smackmgr.cpp` `openSmackerVideo`: the empty-stem test compares pointers.

Not applied:
- smackmgr `nextSmackerFrame` 0x320/0x258 and `videoDrawRects`' 800/600
  (non-exact): `window.h` is not visible in smackmgr.cpp, and the first
  try failed to compile.
- drawing `getPrimarySkill(0)` (ballista attack): it is four lines from
  the other lane's `getSpellTime` edit, so it is left to avoid a rebase
  conflict.
- findpath `lowerDoor` 0x5f/0x5e are the moat gate hexes, but naming them
  through the table would add a load.
- adventuremapwindow's `@carcass` blocks are stale (their bodies now
  exist below), but the label tooling parses them.
- bottomviewsubwindow widget ids 0x7d1..0x7db and 0x836/0x837 have no
  enumerators; this is a header proposal.

Validation: after the last edit, an all-units game fast build gave
4757/4830 with no MAX change. The max-drops check gave "0 projected MAX
drop(s)" for the game, h3maped (6208) and h3ccmped (1596); the editor
images were not rebuilt in this batch (no editor edits).
