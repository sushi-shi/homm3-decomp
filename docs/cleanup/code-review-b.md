# Game source code review (round 2, second lane)

## Coverage (final, batch 14)

Every file below was read by this lane; "line by line" means a worker read
every line of the stated range, "audited" that a worker reviewed another
worker's diff against its base without rereading the file. Batch 14 then
checked every file in the table for lane A's names, the open non-exact
items and stale score notes (see batch 14).

| Files | How |
| --- | --- |
| creature_bank, castle, slider, mousemgr, puzzlewindow, victorylossconditions, window, search, spellbookwindow, misc, soundmgr, combatresultswindow, winmgr, recruit, cursor, hiscore | line by line (first worker) |
| adventuremapwindow, bottomviewsubwindow, smackmgr, findpath, text, drawing | line by line (batches 6 and 7) |
| army, armygrp, event_record, ai_combat, dxplay, wingraph, viewarmywindow, viewwrld, seerhut | line by line (batch 7) |
| overview, spells, philai | line by line (batches 7 and 8 together) |
| ai, campaignbrief, customcampaign | line by line (batch 8) |
| ai_player, kb | line by line (batch 9) |
| advmgr | line by line: the first worker's ranges were audited in batch 10 and reread in batch 11 |
| bitmap16, bitmap24, bitmap816, csprite, lodfile, palette, font, gzinflatebuf (shared with the editors) | line by line (batch 10) |
| cspriteframe (shared) | line by line (batch 11) |
| game | line by line (batches 11 and 12) |
| resourcemanager, artifact, objecttype, herodefs (shared) | line by line (batch 12; herodefs' two tables in batch 13) |
| rmg_support, rmg_river, rmg_road, rmg_voronoi; the seven victor units | line by line (batch 12) |
| rmg_terrain, rmg (including the uncompiled `HOMM3_RMG_HOTFIX` blocks) | line by line (batch 13) |

Read by the first game lane, not this one: sample, csequence, textresource,
spelldefs, creaturetype, and every game source not listed here.

Not covered:
- Headers are lane A's; this lane read them only as far as a use site needed.
- The `HOMM3_RMG_HOTFIX` blocks of rmg.cpp were read but are not compiled by
  any image, so no build checked them.
- herodefs.cpp rows 19-99 were read with each row's constant tail stripped
  (batch 13); every other field was read.
- Function bodies whose CUR is below their MAX (listed per batch) were read
  but keep their tokens; non-exact bodies took only value-preserving names.

What remains open for other lanes is listed at the end ("What the lane
leaves open").

The second game lane of round 2 (2026-11-29) reviews a second set of game
sources in the manner of [the first lane's review](code-review.md). Its
files are `.cpp` only; headers belong to the header pass, so header changes
are listed below as proposals. Every change is meant to be behaviour- and
score-neutral and was checked with `homm3 build --fast UNIT` (game image);
see Validation.

## Method

Files were read whole, small exact units first. Bodies of non-exact
functions received comments only; what would change there is listed
under Findings. No file in the first worker's set carries a lever; the
later batches name the levers they met and left untouched.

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
| `GetBuildingName` index bases | `BUILDING_ID_TOWN_FIRST`, `BUILDING_ID_UPGRADE_FIRST` (the guards above them test those names) |
| `getPrimarySkill(2)` | `ePriSkillPower` |
| `s_lastSchool = (TSpellSchool)0` | `const_invalid_school` (as `reset()` writes it) |
| `bitmapBackedTextWidget` justify | `font::CENTER_JUSTIFIED` |
| spellbook exit `m_codeX/Y = 10` | `widget::WIDGET_END_DIALOG` |
| recruit gold index 6 | `GOLD` |
| recruit right-click qualifier `0x200` | `MESSAGE_MODIFIER_RIGHT` |
| backpack limit 64 | `HERO_BACKPACK_CAPACITY` |
| recruit animation timer `glTimers[0]` | `GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT` (as `main` reads it) |
| `(TCreatureType)-1` | `CREATURE_NONE` |
| recruit status and creature-frame ids | `RECRUIT_STATUS_ID`, `RECRUIT_CREATURE_0_ID` |
| Miles preferences 15/33/34 | `DIG_USE_WAVEOUT`, `DIG_USE_MSS_MIXER`, `DIG_DS_FRAGMENT_SIZE` (Mss.h) |
| `ConvertVolume(..., 100)` | `VOLUME_TYPE_100` |
| copied extents | `sizeof` of the field (the two `REG_SZ` writes, `SetWinText`'s table bound) |

## Files fully reviewed (first worker; the Coverage table above supersedes this)

creature_bank, castle (SetupCastle non-exact), slider, mousemgr,
puzzlewindow (match_puzzle non-exact), victorylossconditions, window,
search (SeedPosition non-exact), spellbookwindow, misc
(ReadPrefsFromRegistry non-exact), soundmgr, combatresultswindow (the
constructor is non-exact), winmgr, recruit.

Read, edits deferred: cursor and hiscore. The other game lane's edits to
these two files, and to drawing and findpath, land first. This lane's
remaining edits there are listed under "Deferred" and go on top of that
landing.

Domain pass applied and diff reviewed, body not read: adventuremapwindow,
army, armygrp, bottomviewsubwindow, event_record. Partly read: text (to
`InitializeHighScoreDefaults`).

## Adopted changes

- Named constants as tabled above.
- Casts: `GetSchoolFromPosition`'s C-style cast becomes `static_cast`; three
  `(TCreatureType)-1` casts become `CREATURE_NONE`.
- Comments:
  - Stale score narration removed or condensed where the function is now
    exact: `enter_trigger`'s 99.97% residual, and `check_adjacent_monster`'s
    93.26% probe, which is now dated.
  - Stale or detached notes fixed:
    - combatresultswindow's "no EGeneralTextIndex name is coined" roster
      removed (the sites use `GENERAL_TEXT_*`).
    - recruit's "NAME CONTRADICTED bVideoPaused" note removed (kbwin.h now
      names `gbRemoteOn`).
    - winmgr's FadeToBlack comment (winmgr.cpp:1707) moved from above
      `NextFlashFrame` to `FadeToBlack`.
    - A truncated fragment in SeedPosition merged.
    - misc's over-long comment line reflowed.
  - Two intentional fall-throughs in `enter_trigger` marked.
- Original bugs marked (below).

## Original bugs marked (not fixed)

| Site | Bug |
| --- | --- |
| `creature_bank.cpp` `initialize_creature_bank_traits` | the guard admits a 13-row sheet (two headers and one row per bank), but the loop reads one row per bank level: 2 + 11 * 4 |
| `soundmgr.cpp` `soundManager::open` | the bit-depth downgrade tests for 8-bit output and stores 8 again, so 16-bit output never retries at 8 bits and a failing 8-bit device retries forever |
| `soundmgr.cpp` `ThreadStopMP3` | appends to the 50-entry `g_mp3ResumePositions` with no bound check |
| `misc.cpp` `ReadPrefsFromRegistry` | queries up to 31 bytes into the 21-byte network name |
| `misc.cpp` `get_available_disk_space` | the 32-bit product wraps once 4 GiB or more is free |
| `cursor.cpp` `ValidMove` | tests destY against `MAP_WIDTH` (harmless: maps are square); comment deferred |
| `puzzlewindow.cpp` `match_puzzle` | the Y bound uses `MAP_WIDTH` (already documented there) |
| `winmgr.cpp` `FadeBlit` | clamps the height with `GetWidth` (already documented, DC line 1582) |

## Findings not applied

| Site | Finding | Reason |
| --- | --- | --- |
| `combatresultswindow.cpp` constructor | justify 0/1/2/5, `heroWindow` type 0x10, icon style 0x10, `m_creatureType != -1` would take `font::*`, `WINDOW_FLAG_SHADOWED`, `ICON_STYLE_PLAIN`, `CREATURE_NONE` | non-exact (99.86%): comments only |
| `misc.cpp` `ReadPrefsFromRegistry` | the 800/600 desktop clamp would read `WINDOW_SCREEN_*` | non-exact (95.93%) |
| `mousemgr.cpp` `update`, `CheckUpdate` | 800/600 clipping is the screen extent | `window.h` is not included; adding an include changes the TU |
| `cursor.cpp`, `hero.h` | `m_flags & 0x40000` is the aboard-a-boat bit | no name; header proposal |
| `cursor.cpp` `ValidMove` | direction masks 0x83/0x38 (north and south rows) | no name exists |
| `recruit.cpp` | widget ids 0x1f4..0x230 without enumerators; dialog-exit 0x7800 | header proposals (`EXIT_BUTTON_ID` is class-scoped three times in `townmgr.h`) |
| `recruit.cpp` `UpdateCost`, `QuickViewRecruit` | `i < 6` walks the non-gold resources | no name for that bound |
| `spellbookwindow.cpp` | `m_flags & 0x200` (damage spell), `VideoPlay(0x24/0x25)`, help indices 0..10 | no names (header proposals) |
| `hiscore.cpp` | icon ids `1004 + i`/`1015 + i`, background id 500, rows 11, families 2 | no enumerators |
| `slider.cpp` `select` | the horizontal knob is a literal 16 wide, the vertical one `m_knobStart` | retail behaviour |
| `creature_bank.cpp` `split_slot` | `m_armies[...] != -1` | `m_armies` is `int`; the creature domain is not fixed by its type |
| `window.cpp`, `winmgr.cpp` | broadcast results 1..2, `open` returning 3, manager ids 16/32/0x40/0x4000 | no proven names |
| `winmgr.cpp` | `ScreenLimits(0, 0, 799, 599)` | data initializer; left literal |
| `text.cpp` | loader loop bounds | deliberately the retail bounds (file comment) |

## Deferred (cursor, hiscore; after the other lane's landing)

Built and neutral here, then withdrawn so the coordinator's rebase stays
clean. Reapply them on top of main:
- cursor: `end_move_hero` `& 0x100` becomes `MAP_EXTRA_MONSTER`. `MoveHero`'s
  stale "Residual 89.83%" paragraph shrinks to the `oldBoat` scope note.
  `ValidMove` gets a bug comment. The `hs_stand_e` change is already the
  other lane's.
- hiscore: `ResetHighScores` `strncpy(..., 41)` becomes `sizeof(field)`.
  `THighScoreWindow` gets the `WINDOW_SCREEN_*` extent and button ids
  `CAMPAIGN_ID`/`STANDARD_ID`/`RESET_ID`. `update()`'s comment loses
  `field_58`/`field_54` and the stale "text indices are raw" sentence.
  Check which of these the other lane already made.
- drawing, findpath: this lane's `get_spell_time` names duplicate the other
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
non-exact is `game::Overview` (CUR 99.98, MAX 100). Every hand edit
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
  - `GetTerrainCost`'s mastery stores use `eMasteryExpert`/`eMasteryInvalid`.
  - `getSpellLevel(8)` becomes `SPELL_DIMENSION_DOOR` (3 sites), and the
    comment explaining the literal is dropped (it is stale).
  - Two data comments that sat on the wrong definitions are moved back,
    and the truncated `CalcTerrainCost` note is repaired.
  - The `TestPossibleDirections` residual paragraph is condensed (that
    function is exact now).
  - A bug note in `mark_teleport`.
- bottomviewsubwindow: the new-turn note moves from above the base
  `animate()` to its constructor and is corrected (a four-slot table, and
  named captions instead of text rows 64/65). The enemy-turn note gets back
  its lost heading (bottomviewsubwindow.cpp:599), and "general text 631"
  is replaced.
- drawing: a stale "Text row 297" comment is removed.

Original bugs marked:
- `findpath.cpp` `mark_teleport`: a two-hex enemy's front hex is marked
  twice, and its second hex never.
- `smackmgr.cpp` `openSmackerVideo`: the empty-stem test compares pointers.

Not applied:
- smackmgr `NextSmackerFrame` 0x320/0x258 and `VideoDrawRects`' 800/600
  (non-exact): `window.h` is not visible in smackmgr.cpp, and the first
  try failed to compile.
- drawing `getPrimarySkill(0)` (ballista attack): it is four lines from
  the other lane's `get_spell_time` edit, so it is left to avoid a rebase
  conflict.
- findpath `LowerDoor` 0x5f/0x5e are the moat gate hexes, but naming them
  through the table would add a load.
- adventuremapwindow's `@carcass` blocks are stale (their bodies now
  exist below), but the label tooling parses them.
- bottomviewsubwindow widget ids 0x7d1..0x7db and 0x836/0x837 have no
  enumerators; this is a header proposal.

Validation: after the last edit, an all-units game fast build gave
4757/4830 with no MAX change. The max-drops check gave "0 projected MAX
drop(s)" for the game, h3maped (6208) and h3ccmped (1596); the editor
images were not rebuilt in this batch (no editor edits).

## Batch 7

Read whole: drawing (from `updateMouseGrid` to the end), army, armygrp,
event_record, ai_combat, dxplay, wingraph, viewarmywindow, viewwrld and
seerhut. overview: the data block and `SetupDynamicStuff` to its town
arm were read; the rest had the domain pass with its diff reviewed.
spells: domain pass only, diff reviewed. philai: not reached (the
domain pass finds nothing in its exact functions).

Adopted (exact functions only; the skip list is CUR or MAX below 100):
- army: spell ids for `m_spellInfluence[...]`, `CancelIndividualSpell`
  and `GetHeroSpellBonus`; `creature_seqid` for `PlayAnimation` (walk and
  turn sequences); `TSpellEffectID` for `spellEffect` 74/80/1 (81 is
  enumerated `eSpellEffectPoof` although Complete's row 81 is AcidBreath,
  so it stays a number); `AI_ORDER_NONE/SHOOT` in `GoBerserk` (the
  `EAIOrder` comment names it as a witness); `ePriSkillAttack`;
  `CREATURE_PIKEMAN/HALBERDIER`; the screen copy in `SetupAnimation`.
- armygrp: split-window entry ids; creature flag bits and `eSchoolFire`
  in `get_spell_work_chance` (plus two fall-through markers);
  `CREATURE_NONE`; `TOWN_TYPE_COUNT` for the alignment loop.
- event_record: `NUM_PLAYERS`, `sizeof(count)`.
- ai_combat: `ePriSkillAttack/Defense/Power`; a fall-through marker.
- dxplay: the DirectPlay SDK flags (`DPOPEN_*`, `DPPLAYER_SERVERPLAYER`,
  `DPGROUP_STAGINGAREA`, `DPCONNECTION_*`, `DPSEND_GUARANTEED`,
  `DPRECEIVE_ALL`, `DPESC_TIMEDOUT`, `DPGETCAPS_GUARANTEED`,
  `DPMESSAGEQUEUE_*`, `DPENUMPLAYERS_SESSION`) and `sizeof(*comPortInfo)`.
- viewarmywindow, viewwrld, seerhut, overview, spells: the call-table
  domains (window flags, justification, icon styles, `NORMAL_DIALOG_*`,
  dialog pictures `RES_*`, all-widgets draw range, `DIALOG_RETURN_OK`);
  `widget::WIDGET_DIMMED`, `WIDGET_SET/CLEAR_STATUS` with
  `WIDGET_HIGHLIGHTED`; viewwrld's own widget ids; `WINDOW_SCREEN_*`;
  `GOLD` as the last resource index; `SEER`/`QUEST_GUARD` for
  `gQuickViewText`; `TSeerReward::getRewardType`'s picture kinds;
  viewwrld's TU-local click constant 13 replaced by
  `widget::WIDGET_DESELECT` (as viewarmywindow already spells it).
- Comments: stale descriptions corrected (`range_attack`'s "faithful
  artifacts" no longer match the `hasArmy` guard; `simple_move`/`attack_hex`
  clear the attack target, not a grid identity; `GetArmyMorale`;
  `DDSetFullScreenStatus`), `field_0`/`field_c`/`field_38` spellings
  replaced, an orphaned obscure_cell note moved to
  `type_record_hide_boat::undo`, four overview data notes moved back onto
  their globals, score chronology dropped where the function is exact,
  detached paragraphs joined.

Original bugs marked:

| Site | Bug |
| --- | --- |
| `army.cpp` `enchanterSpellHasTarget` | `targets` never advances: the side's first stack is tested n times |
| `ai_combat.cpp` `cast_mass_damage_spell` | the running `value` is not reset, so each stack also takes the previous stack's damage |
| `viewarmywindow.cpp` `convertID2HelpID` | `SPEED_LABEL_ID` maps to row 7 (remaining health); `SPEED_ID` is 8 |
| `seerhut.cpp` `TSeerReward::getValue` | the luck arm discards its value and falls into the resource arm |
| `viewwrld.cpp` `VWDrawGround` | quirk: the entry guard already returned off-map, so the border arm never runs (and tests srcX against `MAP_HEIGHT`) |
| `viewwrld.cpp` `TViewWorldWindow::update_radar` | quirk: the upper clamps assume two radar pixels per tile (72x72); the origin clamps absorb it |
| `drawing.cpp` `updateMouseGrid` | `offsetUsed[offset]` is read before the `offset < 19` bound |

Retail quirks seen, not marked: `event_record` `type_record_hide_hero::replay`
calls `restoreCell` twice for a non-garrison hero; `dxplay`
`CDPlay::Receive` re-tests `m_hRes` after `AllocSize` (dead test);
`armygrp` `get_luck_description` formats the devil penalty and the residual
with `g_moraleInfo[33]`/`[36]` (morale rows); `drawing`
`spellEffect(int, int hex, ...)` leaves x/y unset for an unknown
placement nibble; `DrawFrame` repeats its fortification test.

Not applied:

| Site | Finding | Reason |
| --- | --- | --- |
| `army.cpp` `do_attack(army*, int)` | `m_spellInfluence[59]` is `SPELL_BERSERK` | non-exact (99.96) |
| `viewarmywindow.cpp` battle constructor | `CAdvPopup(..., 0x12)`, justify 0 | non-exact (99.02) |
| `seerhut.cpp` `showSkillRequirementsDialog` | `0x1f + i` is `RES_PRIMARY_SKILL_ATTACK + i` | inlined into a lever body (`type_skill_quest::doProgressDialog`) |
| `ai_combat.cpp` `AI_auto_combat`, `AI_value_of_combat` | `attackerLuck`/`defenderLuck` hold combat modifiers | DC names (`attacker_luck`) |
| `wingraph.cpp`, `drawing.cpp` `DrawFrame` | 800/600 and 800/556 | window.h not visible in wingraph; 556 is the combat area, no name |
| `armygrp.cpp` | `m_flags & 0x1000`, `& 0x800` spell flags | no names |
| `event_record.cpp` | boat bit `0x40000` / `>> 18` | header proposal already made |

Header proposals (new this batch):
1. `armygrp.h`: `g_ctaUndead/SiegeWeapon/NoMorale/Alive` duplicate the
   `creature_flags.h` enumerators; ai_combat.cpp, ai_player.cpp and
   viewarmywindow.cpp each keep a TU-local `g_ctaShooter = 0x4`.
2. `dxplay.h`: `DPLAY_CONNECTION_CREATE_SESSION = 0x2` duplicates the SDK's
   `DPLCONNECTION_CREATESESSION` (TestLobbied spells the SDK name,
   Connect the alias).
3. `armygrp.h` `GetArmyMorale`: rename the `arg5` parameter to
   `groupAlignments` (the getMorale formal it forwards to).
4. `spelleffect_type.h`: row 81 is AcidBreath in Complete but the
   enumerator is `eSpellEffectPoof` (the comment there says a rename
   moves .bss); army.cpp's `spellEffect(81, ...)` stays a number.

Levers seen (untouched): seerhut `type_quest::load`, `loadFromMap`,
`type_skill_quest::doProgressDialog` (closing `HOMM3_RELEASE_VERIFY`),
`skillQuestTexts` with `type_skill_quest::setDefaultText`; philai
`GetTurnAIVars` (embedded numerator assignment). spells.cpp's "FOUR
LEVERS"/"THREE LEVERS" notes describe source-shape probes, not LEVER
commits. No `#pragma` was found in these files.

Deferred edits: reapplied after the rebase onto the other lane's landing
(cursor, hiscore, drawing; findpath's were already on main), as listed
under "Deferred" above, plus drawing's `getPrimarySkill(0)` and the
`updateMouseGrid` bug note.

Validation: after the last edit, an all-units game fast build gave
4757/4830 with no per-function MAX change; the max-drops check gave
"0 projected MAX drop(s)" for the game image; the cleanliness board shows
no count above its floor (casts to enum types 32). No file of this batch
is compiled by an editor image, so the editor images were not rebuilt.

Remaining for this lane: philai (read to line 400), spells (body not
read), overview (from the town arm of `SetupDynamicStuff` on), and the
item-4 comment list for non-exact bodies, which this batch covered only
where a file was read.

## Batch 8

Read whole: overview (from the town arm of `SetupDynamicStuff` to the
end), spells (whole body) and philai (from line 400 to the end). With
batches 6 and 7, all three files are now read in full. Non-exact bodies
(`TOverviewWindow::windowHandler`, `combatManager::CastSpell`,
`AI_value_of_event`, `get_skill_value`) and `game::Overview` (CUR 99.98)
received comments only; the `GetTurnAIVars` lever is untouched.

Adopted (exact functions only):
- overview: the row widget ids use the existing `EOverviewIconId` names
  (`row * OVERVIEW_ROW_STRIDE + OVERVIEW_ROW_FIRST_ID`, the per-row
  bands in `SetupDynamicStuff`, `ProcessIconSelect`, `DoRollover` and
  `UpdateBackpack`, the flaggable, mine, select and income-border
  controls in the constructor); `WINDOW_SCREEN_*` for the 800x600
  extent; `kNumArtifactSlots` (/ 2) for the equipped pages; two
  `static_cast<font::TColor>(7)` become `font::HEADING`;
  `SetupNewOverviewType`'s dim flag is `widget::WIDGET_DIMMED`; the
  constructor's dated census note is condensed.
- spells: the six two-click handlers end with `widget::WIDGET_END_DIALOG`
  and test `KEYCODE_ESCAPE`; `InitiateSpell`'s plain cast order is
  `AI_ORDER_CAST_SPELL`; `get_failure_reason`'s 0x70 is the three
  `ESpellTargetFlags` stack bits; `is_valid_teleport` reads
  `SPELL_TELEPORT` and the mastery names and returns bool literals (as
  `AbleToSummonElemental` does); `eSpellEffectChainLightningBolt`,
  `SPELL_HYPNOTIZE`, `creatureClone`/`creatureSummoned` for `AddArmy`'s
  attribute flags. `ShowMassSpell` asked the pow sprite for creature
  sequence `cs_walk`; it is sequence 0, as `armageddon` and `resurrect`
  spell it. Stale narration removed or condensed above
  `updateSpellTargetFromMouse`, `InitiateSpell`, `ValidSpellTarget`,
  `ShowMassSpell` (its "three levers" contradicted the current body) and
  `ShowSpellMessage`; `field_NN` and Hungarian spellings in comments
  replaced.
- philai: `wants_skill` uses `kNumSecSkillsPerHero`/`kNumSecSkills`; the
  `type_spellvalue` constructor reads `ePriSkillPower`;
  `value_of_pyramid`'s guardians are `CREATURE_GOLD_GOLEM`/
  `CREATURE_DIAMOND_GOLEM` (`armyGroup::Add`'s `armyType`) and its
  Wisdom test `eMasteryExpert`. `get_skill_value`'s dated probe chronicle
  (non-exact, comment only) is condensed to the current residual, the
  source facts the body keeps and the probes that did not help.

Original bugs marked:

| Site | Bug |
| --- | --- |
| `overview.cpp` `SetupDynamicStuff` | the backpack arrows are stored at `row * 3 + n` but cleared (here and in `game::Overview`) at `row * 2 + n`: row 3's two arrows are never removed or deleted |
| `overview.cpp` `TOverviewWindow::windowHandler` | page-down and end clamp the top row to `count - 4` with no lower bound, so with fewer than four heroes or towns it goes negative (checked against retail 0x5221a2..0x52220c) |
| `overview.cpp` `ProcessIconSelect`, `DoRollover` | quirk: the row guard uses `>` and admits one row past the last item (harmless, no widget there) |
| `spells.cpp` `DoBolt` | quirk: `drawsPerSegment` is never read; `drawsPerSeg` is always 1 |

Not applied:

| Site | Finding | Reason |
| --- | --- | --- |
| `overview.cpp` `SetupNewOverviewType` | `195 + (type != n)` as `OVERVIEW_SELECT_HEROES_ID + (...)` | lowers the function 100 -> 94.05% (enum + bool); reverted |
| `overview.cpp` `game::Overview`, `windowHandler` | `msg.m_codeY = 197/20+i/27`, `updateScreen(0, 0, 800, 600)` | CUR below 100 / non-exact |
| `spells.cpp` `cast_spell` | `NormalDialog(..., 1, ...)`, `get_spell_time(60)`, `spellEffect(1, ...)`, `WidgetSetStatus(0x7d8, 0x4008)`, `traits->m_flags & 4` | non-exact (99.98) |
| `spells.cpp` `ShowSpellCastFailure` | `GetText(145/144)` | inline expanded into the non-exact `cast_spell` |
| `spells.cpp` | `m_nextAction = 0`, `m_numArmies >= 20`, the 799/555 combat clamps, `m_flags & 0x20070/0x100/0x8` | no name for that value |
| `spells.cpp` `AbleToSummonElemental` | `m_summonedElemental[side] == -1` | `int` field; `CREATURE_NONE` not fixed by its type |
| `spells.cpp` `MirrorImage` | `m_facing == 0/1` | `EFacing`'s names (`FACING_ATTACKER = 0`) read the other way round from `SummonElemental`'s `m_facing = 1 - side`; left numeric |
| `philai.cpp` | hero visit bits `m_flags & 1/2/4/8/0x10/...`, bank bit `0x2000000`, the `-500000000` combat sentinel | no names (header proposal below) |
| `philai.cpp` `get_skill_value`, `AI_value_of_event` | `getPrimarySkill(0/2/3)`, the 2000/1000 gold prices | non-exact |

Header proposals (new this batch):
1. `overview.h`: rename the `*_SECOND_ROW_FIRST_ID` bands
   (`OVERVIEW_TOWN_GARRISON_ARMY_`, `_TOWN_VISITING_ARMY_`,
   `_TOWN_RECRUIT_`, `_HERO_ARMY_`): `SetupDynamicStuff` shows they are
   the count labels under the icons (ids 12..18 are the garrison troop
   counts, 33..46 the available counts), not a second row; for example
   `OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID`.
2. `overview.h`: three truncated comment fragments (lines 96, 99 and 126
   start mid-sentence: "this category;", "category, incremented ...",
   "count labels here; ...").
3. `hero.h`: names for the per-hero visit bits of `m_flags` that
   `AI_value_of_event` and philai's helpers test (1 well, 2 stables, 4 buoy,
   8 clover field, 0x10 and 0x2000000 idol, 0x20 and
   0x8000000/0x10000000/0x20000000 fountain of fortune, 0x40 watering hole,
   0x80 oasis, 0x100 and 0x4000000 temple, 0x2000 faerie ring, 0x4000
   fountain of youth, 0x8000 mermaid, 0x10000 rally flag), alongside the
   boat bit 0x40000.

Levers and pins seen: philai `GetTurnAIVars` (untouched, including its
comment). No `#pragma` in these three files.

Validation: see the hand-back of this batch (all-units game fast build,
max-drops, board). No file of this batch is compiled by an editor image.

Follow-ups after the rebase onto `5f06422a6`: `hero::HERO_FLAG_IN_BOAT`
replaces the literal boat bit in cursor, findpath, event_record and
viewwrld (all sites are in exact functions; event_record's
`(m_flags >> 18) & 1` stays a shift), and cursor.cpp's nine misaligned
continuation runs are realigned. No MAX change in those four units.

ai (read whole; `AICheckRetreat`, 98.49%, untouched): `m_nextAction`
6/7/10/12 use the `EAIOrder` names (0/2/3/8/9 have none);
`get_spell_time` slots 59/60/62/70/72 are `SPELL_BERSERK/HYPNOTIZE/BLIND/
STONE/BIND`; `get_best_spell_value(SPELL_VALUE_DAMAGE)`; the bool predicates
return `false`/`true`; `simulateCombat`'s offset-named locals are named
after their fields; stale `field_NN` and army.h notes fixed. Bug marked:
`mark_firewalls` and `markMoat` pass `m_lowestAttack` as both the attack
and the defence floor. Not applied: the `? 8 : 6` direction counts (8 has
no name, as in path.cpp), `m_wallLevel[5/13/14]`.

campaignbrief (read whole; constructor, `select`, `UpdateAllyEnemyFlags`
and `CampaignBriefHandler` non-exact): the call-table domains in the two
difficulty callbacks and `AddBonusIcons`; a leak note on `getCampaignName`
(the loaded header is never deleted); the constructor comment's stale
"Current residual (85.29%)" sentence removed. ai_player `end_turn`: one
`NORMAL_DIALOG_DEFAULT` from the same helper pass.
Not applied in campaignbrief: the bonus widget ids 226..241 have DC
names (`CHOICE_n_ID`, `CHOICE_n_HIGHLIGHT_ID`, `BONUS_TEXT_ID`,
`ROLLOVER_ID`, ...) whose roles do not fit Complete's layout (226..228
bitmaps, 229..231 sprites, 232..234 borders, 235..239 difficulty
buttons); `AddBonusIcons`' `static_cast<void>(sizeof(...))` statements
look like compiler steering (left; flagged for the coordinator); a
duplicated `VA(...)VA(...)` text inside the second `@carcass` block
(line ~1312; the label tooling parses those blocks); the handler's
`NormalDialog(..., 4, ...)` types and `235..239`/`243` bounds
(non-exact); `static_cast<font::TColor>(8)/(2)` in the constructor
(non-exact; `font::HEADING_HIGHLIGHT`/`PRIMARY_HIGHLIGHT`).

customcampaign (read whole; `getText`, both `load`s, `ScenarioStruct::read`,
`pruneCrossoverHeroes` and `initializeCrossoverHero` (CUR 96.16) keep their
tokens): `LOSS_CONDITION_LOSE_HERO` in `placeCrossoverHeroes`;
`CAMPAIGN_BONUS_RESOURCE_WOOD_AND_ORE` in the resource icon index;
`playScenarioEpilogue` passed the campaign constant `g_campaignOrdinal02` as
a scenario index (it is map 2) and now spells 2. Quirks marked: the bonus
reader's switch has no default (uninitialised pointer on an unknown type);
`placeCrossoverHeroes`' fallback uses the last-visited placeholder. The
per-video table note is moved onto its tables; the music-cell note now
names campaignmusic.cpp as the owner of 0x66c218.
Not applied: `completeCurrentMap`'s hero ids 155/27/102/148/96 and the 350
secret-score threshold (no game-side names; 155 equals
`g_crossoverPatrolHero`, but that constant names a different role);
`load()`'s unused `currentDirectory` (non-exact); the custom-name members
(the first lane renames them).

## Batch 9

ai_player read whole. The non-exact bodies (`calculate_demand`,
`can_trade_resources`, `purchase_building`, `AI_choose_destination`,
`AI_AttemptMove`, `value_of_hiring`) and the helpers inlined only into them
(`value_of_building` and its appraisers, `unblock_lith`, `mark_strategic_map`)
received comments only; the TU-local `g_ctaShooter` stays (header lead).

Adopted (exact functions only):
- `TOWN_DWELLING_SLOTS` for the 14-slot dwelling scans (`calculate_reserve`,
  `sum_player_dwellings`, `fill_prohibited_array`, `value_of_castle_upgrade`,
  `type_AI_creature_purchaser::set`), `TOWN_DWELLING_COUNT` for
  `value_of_dwelling_upgrade`'s base slot (as philai and town spell them);
  `ARMY_GROUP_SLOT_COUNT` in `split_armies`' free-slot count; `ePriSkill*`
  for `getPrimarySkill`; `ARTIFACT_NONE` for two artifact-id tests;
  `eArtifactSlotSpellbook` bounds the three equipped-slot scans (they stop
  at the spellbook); `hero::HERO_FLAG_IN_BOAT` in `attempt_step` and
  `attempt_teleport`. The `(m_flags >> 18) & 1` seeds stay shifts, as in
  event_record.
- `attempt_step` reads mapcell's `m_canBuildShip` bit instead of
  `m_cellFlags & 0x800` (byte-identical); its "first admitted reader"
  comment went.
- The second and third TU-local declarations of `AI_resource_cost` and
  `CanBuy` are removed (no score change).
- Comments: dated score chronicles condensed to their source facts and
  failed probes where the function is now exact (`buy_creatures`,
  `mark_destinations`, `find_all_destinations`, `check_holy_grail`,
  `calculate_improvement`, `initialize_artifact_effects`); the non-exact
  `AI_choose_destination` notes regrouped without the superseded budget
  trace and static-linkage state. The folded-helper note named the wrong
  caller for `check_holy_grail`; a garbled DC line reference, `field_02`,
  doubled backslashes and a "claimed @stub" queue note were fixed.
  83 misaligned signature continuation lines realigned (tokens checked
  identical).

Original bugs marked:

| Site | Bug |
| --- | --- |
| `calculate_reserve` | `creature >= creatures.size() - 2` is unsigned: a town with a single stack wraps the bound and reserves nothing |
| `split_armies` | `split_army`'s limit is `short` (DC signature): the strongest enemy stack value, and five times it, is truncated to 16 bits |
| `mark_destinations` | the remaining-distance test is the reverse of `AI_choose_destination`'s tail: a target beyond this turn's movement adds 0, a nearer one wraps the unsigned difference |
| `hire_heroes` | `secondValue` is read uninitialised when the second recruit slot is empty |
| `type_AI_initializer` | the one-use loop marks indices 0..36, not the listed object types (comment existed; now says so) |
| `remove_negative_artifacts`, `add_artifact`, `AI_swap_artifacts` | quirk: the scans stop at the spellbook, so Complete's fifth misc slot is never considered |

Retail quirks seen, not marked: `make_gift` repeats its `isHuman` early
return after the AI arm; `net_value_of_location`'s critical-target arm and its
fall-through return the same value; `calculate_demand` divides the
six-resource sum by five (already described there).

Not applied:

| Site | Finding | Reason |
| --- | --- | --- |
| `calculate_demand`, `value_of_hiring` | `dwelling < 14`, `short population[14]`, `averageResource < 6` | non-exact |
| `fill_prohibited_array` | `resource < 6` (non-gold resources) | no name for that bound |
| `buy_mage_guild` | `building >= 5` (past `MAGE_GUILD5_ID`) | no clearer name |
| `type_AI_creature_purchaser(long, generator*)` | `i < 4` over `generator::m_type[4]` | no name |
| `AI_equip_artifacts`, `AI_swap_artifacts` | source slot `19` with a null source hero | the value is never read; no domain |
| `AI_build_ship`, `AI_get_ship_cost` | boat price 10 wood / 1000 gold | no name |
| `type_shooter_bonus_artifact`, `type_elixir_of_life_artifact` | `m_armies[i] != -1` | `int` field (as before) |
| `purchase_building` | condensing its chronology | non-exact; left as the matching lane's notes |

Header lead (repeat): `g_ctaShooter` here, in ai_combat and viewarmywindow.

Validation: `homm3 build --fast ai_player` after each commit, 129/135 at
MAX 100, no MAX change; max-drops 0.

kb (read whole; `EarlySetup`, `oldmain` and the helpers inlined only into
them, such as `SetupCDRom`, `DoNewGame`, `DoLoadGame`, `LoadGameData`,
`InitVars`, keep their tokens):
- `WINDOW_SCREEN_WIDTH/HEIGHT` for the full-screen updates and
  `CalculateNormalDialogSize`'s centring; `font::` justification for
  `DrawBoundedString`; `widget::WIDGET_END_DIALOG` for the dialog-exit
  stores; `WINDOW_ALL_WIDGETS_LOW/HIGH`; `NET_MESSAGE_RECIPIENT_ALL`;
  `NORMAL_DIALOG_DEFAULT`; `RES_COLOR` and the luck/morale `RES_*` icons;
  `VICTORY_CONDITION_NONE`; `NUM_PLAYERS` for the seat walk; the
  `DoNormalDialog` window flags and `WIDGET_SET_PLAYER_PALETTE_COLORS`;
  `WaitHandler`'s lower bound is the file's `g_dialogReturnClose`.
- Comments: the startup-reader roster said its callees were unclaimed;
  `DoSinglePlayerWindow`'s header contradicted its goto body;
  `doCampaignWindow(bool, int)`, `DisplayVCWinLoss` and
  `CalculateNormalDialogSize` lose dated score chronicles (functions exact).
- Quirk marked: `CalculateNormalDialogSize` re-centres a box that ends one
  pixel short of the screen edge. Quirks not marked: `CongratsWait`'s
  `smk` is always NULL; `ShowCongrats` passes a creature name as the
  `sprintf` format; the second icon row's baseline is computed from row 0's
  label height.
- Not applied: `font::TColor(281/284)` (no names), `TNormalDialogInfo`'s
  literal 8 icons (header proposal), the `@carcass` blocks (tooling),
  `type_dialog_icon::set`'s probe note (kept; it records why the
  brace-less chains are needed).
- Header proposals: `kb.h:236` says `g_mapScoreDifficultyFactor`'s owning
  TU is not located (kb.cpp:67 owns it); `kb.h:248` calls
  `CalculateNormalDialogSize` unclaimed (0x4f5d80 is claimed); a count
  constant for `TNormalDialogInfo::m_icons[8]`.
- Validation: `homm3 build --fast kb`, 60/62 at MAX 100, no MAX change;
  `EarlySetup` and `oldmain` keep CUR.

## Batch 10 (advmgr, shared sources)

advmgr was reviewed by two workers. The first read it from the top to
`InsertSound` (three commits to `QuickInfo`, and an edit from the bottom
views to `InsertSound` that it left uncommitted). The second audited that
work against its base, re-read the bottom views to `InsertSound`, and read
`ShowRoute` to the end. `DoAdvCommand`, `SetRolloverText`, `UpdateRadar`
and `QuickInfo` are non-exact and received comments only.

Audit of the inherited work: every token change is a named constant in an
exact function whose callee parameter or written field fixes the domain.
Three comments were corrected (the `g_inViewWorld` note named the wrong
readers; the `InMapArea` bug note sat between the address lines and the
signature; the cached-graphics note). The uncommitted edit was reapplied
whole after checking each site.

Adopted (exact functions only):
- Dialog types `NORMAL_DIALOG_*` and `RES_COLOR` at the `NormalDialog`
  and `NormalDialogTimeOut` sites; `NET_MESSAGE_RECIPIENT_ALL`.
- `EAdvCommand` names for the `m_advCommand` stores in both hover
  handlers; `ProcessHover`'s body is re-indented (tokens unchanged).
- `HERO_VIEW_TILE_X/Y` for every view-origin offset (`ProcessRadarSelect`,
  `SetTownContext`, `SetHeroContext`, `ScreenScroll`,
  `SetInitialMapOrigin`), as advmgr.h's note on that enum describes.
- Widget and window names: `ELEVATION_TOGGLE_ID`, `NEXT_HERO_ID`,
  `ROLLOVER_TEXT_ID`, `widget::WIDGET_DIMMED`, `MESSAGE_WIDGET` with
  `widget::WIDGET_SET_TEXT`, `WINDOW_ALL_WIDGETS_LOW/HIGH`,
  `WINDOW_SCREEN_WIDTH/HEIGHT`. `SetHeroContext` and `MouseInScrollZone`
  spelled the screen extent `HOVER_SCREEN_*`; `CheckScreenScroll` now
  uses `HOVER_SCROLL_MARGIN/RIGHT/BOTTOM`, as `MouseInScrollZone` does.
- `CAdvPopup`: the exit message is `MESSAGE_WIDGET`,
  `widget::WIDGET_END_DIALOG`, `DIALOG_RETURN_CANCEL` (the fields are
  copied into `message::m_id`, `m_codeX` and `m_dialogReturn`).
- `hero::HERO_FLAG_IN_BOAT`; `TREE_OF_KNOWLEDGE`/`WITCH_HUT` and
  `TreeOfKnowledgeInfo`/`WitchHutInfo` as table indices; `GOLD`;
  `CREATURE_NONE` in `TownQuickView` (as `getArmyHelpText` spells it);
  `SINGLE_SELECTION_SAVE_GAME`; `NUM_PLAYERS` for the seat walk;
  `kNumTerrainTypes` for the walk-sample reload; `m_currTownId = -1`
  (the field is a signed char; the store was spelled `0xff`); `false`/
  `true` in the `bool` bottom-view updaters.
- `TrimLoopingSounds` bounded a sound id from below by
  `minotaur_generator_sound` (the enumerator that happens to be 0); it now
  reads `>= 0`. `ShowRoute`'s path limit `0xea5f` is spelled 59999 like
  `SeedTo`'s.
- The second TU-local declaration of `saveGame`, which followed its
  definition, is removed.
- Comments: dated score chronicles condensed to source facts and failed
  probes (`open`, `DoAdvCommand`, `SetRolloverText`, `DrawAdvObj`,
  `QuickInfo`); `SetRolloverText`'s note no longer says its four helper
  arms stay direct (they call the helpers); orphaned notes moved onto
  `gGameCommand`, `g_inViewWorld` and removed above `ScreenScroll`;
  stale claims fixed (`SetTownContext` caches the player; `SetHeroContext`
  has more than three callers; `CAdvPopup::windowHandler` gates on
  `gbRemoteOn`; `ViewPuzzle`).

Original bugs and quirks marked:

| Site | Bug |
| --- | --- |
| `InMapArea` | the right edge is `m_y + m_width` (the widget's origin is (8, 8), so the test holds) |
| `close`, `DoSystemOptions` | eleven walk samples are loaded, ten disposed: `cursorSamples[10]` (flying) leaks |
| `ProcessRadarSelect` | the drag clamps use `m_width` for y and `MAP_WIDTH` for the row (square maps) |
| `DrawGround` | the bottom border bounds `srcX` by `MAP_HEIGHT` |
| `InsertSound`, `SetEnvironmentOrigin` | `m_touchedSounds` is a 32-bit mask indexed by sound ids up to 69; ids 32 and up alias lower bits |
| `ComputeAdvNetControl` | the second seat walk advances before it tests: it skips the seat after the local one and tests the local seat last, so an enabled local human is always its result |
| `SetInitialMapOrigin` | quirk: the last arm re-tests `IsLocalHuman`, which is false there |
| `DoSystemOptions` | quirk: the remobilization is repeated |

Rejected probe: `TrimLoopingSounds` with `soundId > invalid_sound`
(`CheckLoadSample`'s spelling) scores 100 -> 95.59; reverted.

Not applied:

| Site | Finding | Reason |
| --- | --- | --- |
| `DoAdvCommand` | `build_path(..., 0xea5f)` | non-exact |
| `QuickInfo` | `NormalDialog(gText, 4, ...)`, the 600/552 clamps | non-exact |
| draw family (`DrawAdvObj` ... `DrawGround`) | the 600/544 view clip | no name (`ADVENTURE_SCREEN_WIDTH` is 608) |
| `ViewPuzzle` | the 8, 8, 592, 544 map rectangle | no name |
| `ShowRoute` | `+= 0x19` (the out-of-range arrow set), route marks 1 and `+ 2` | no names |
| `MonsterQuickView` | `m_extraInfo & 0xfff`, `<< 15 >> 27`, `& 0x20000` | the monster cell fields have no accessor names here |
| `InsertSound`, `SetEnvironmentOrigin` | priority sentinel `0x7f`, `memCindex = 3` | no names |
| `CheckScreenScroll` | the 70 ms scroll interval (four sites) | would need a new local |
| `getMineHelpText` | `gMineDescriptions[7]` (abandoned mine row) | no name |
| `ScreenScroll`, `ProcessRadarSelect` | upper clamps `MAP_WIDTH - 10`, `MAP_HEIGHT - 9` | no name |

Header proposals: `advmgr.h` `EHoverBounds::HOVER_SCREEN_WIDTH/HEIGHT`
duplicate `WINDOW_SCREEN_*` and have no user left in advmgr.cpp; a name
for the 600x544 clip of the draw family and for the 8, 8, 592, 544 map
rectangle; `kb.h` or `advmgr.h` should declare `saveGame` (kb.cpp and
advmgr.cpp each declare it locally).

Shared sources (compiled by all three images). Read whole: bitmap16,
bitmap24, bitmap816, csprite, lodfile, palette, font, gzinflatebuf.
sample and csequence are recorded as read by the first lane. Not read:
cspriteframe.
- csprite: `GetNumSeqs` returns `hs_max` for the hero sequence count.
- Comments and layout only elsewhere: bitmap816's destructor note is
  joined to the destructor; lodfile's two evidence comments move above
  their address lines (one ended in a comma); misaligned continuation
  lines in bitmap24, palette and font; font's `DrawBoundedString` note
  described a `for (;;)` backtrack and "three places" that the body does
  not have; gzinflatebuf names gzio.c's header flag bits and the link
  position of `TAllocationFailure`'s constructor.

| Site | Bug |
| --- | --- |
| `lodfile.cpp` `LODFile::clear` | latent: `dataBuffer` is freed but not cleared and `open()` does not reset it, so the first `pointAt()` on a reopened archive deletes it again |
| `csprite.cpp` `CSprite::CSprite(name, type, w, h)` | latent: `validSeqMask` is uninitialized for a type with no sequences; the destructor frees it |
| `font.cpp` `DrawBoundedString` | two of the three bearing adjustments index `fs.abc[]` with a signed char: a character of 0x80 or above reads before the table |
| `font.cpp` `LineWidth` | nothing steps over a newline: a text containing one never leaves the outer loop |
| `font.cpp` `fillLinesVector` | quirk: a character wider than the box makes no progress (empty lines without end) |
| `gzinflatebuf.cpp` `underflow` | quirk: the trailer's CRC and length are read and discarded; `m_crc` is never compared |
| `palette.cpp` `TPalette16::AdjustHSV` | quirk: adjusts saturation before value and lacks the bright, unsaturated arm of the 24-bit versions |

Not applied in the shared sources: bitmap816 `zBufferDraw`'s 800, 600,
1600 (window.h is not included); `Palette[256]` loop bounds and the first
adjustable palette index 10 (no names); `LODFile::open`'s `flags & 1`
(no name); csprite's 22 creature and 5 combat-hero sequence counts (no
count enumerators); the `@carcass` blocks in bitmap16 and palette whose
"not reconstructed" lines are stale (the label tooling parses them).
Seen and left: palette's function-local `max` macro in
`TPalette16::Gray`, bitmap16's two byte-offset macros, csprite's
`#ifdef __clang__` arm.

Validation (on `a25ea0121`): advmgr was built after each step with
`homm3 build --fast advmgr` (123/127 at MAX 100, no MAX change; the four
non-exact functions keep MAX and CUR). After the last edit, one all-units
fast build per image: game 4757/4830, h3maped 6212/6271, h3ccmped
1596/1606, each with no per-function MAX change; the max-drops check
prints 0 for all three. The cleanliness board is unchanged (casts to enum
types 32, reinterpret_casts 24, .cpp-local enums 48).

## Batch 11 (advmgr's remaining ranges, cspriteframe, game.cpp to game::Save)

advmgr: the three ranges the batch-10 audit had not read line by line
(330-600, 2640-3344, 3690-6992) are read; the whole file now has a
line-by-line read. Comments only:
- Bug mark: `handleNetMsg` answers `RS_RESET_VISIBILITY` with
  `SetVisibility` (retail, Dreamcast and Mac agree), so a remote Cover of
  Darkness uncovers its area for the visitor's team.
- Quirks noted in the non-exact bodies: `UpdateRadar`'s view-world marker
  for a large map is frame 10 at both the full and the far scale (frame 8
  is never selected); `QuickInfo` reads the four per-player visit masks
  (dead guy, lean-to, magic spring, mystical garden) from
  `g_currentPlayer` where `SetRolloverText` reads the local player's, and
  its lean-to line uses the rollover's format.
- `DrawHeroPart`: `HeroCellY`/`HeroCellX` are the Dreamcast names; Y holds
  the column and X the row.

cspriteframe (read whole; compiled by all three images). No static, local
static or declaration was added, removed, renamed or moved.
- Bug marks: the general-RLE delegations pass `sw` as the source x
  (`DrawAdvObjImpl` to `DrawCreature`, `DrawTile` to `Draw`);
  `DrawAdvObjWithFlagScaled25`'s flag run steps by 2 where every other
  quarter-size loop steps by 4; `DrawAdvObjShadowScaled25`'s partial runs
  do not advance the output cursor.
- Notes corrected: `DrawCreatureImpl`'s control runs keep three quarters
  or one half of the destination; `DrawSpellEffect`'s note named
  `pal.data`, a trailing 0 and a direct `DrawAdvObjWithFlagAlpha` call;
  `DrawTileShadow` walks rows. The score chronology in the
  `DrawCreatureImpl` and `DrawAdvObjShadowImpl` notes is reduced to the
  source facts and failed probes. The two flag-colour cases that fall
  into `default` are marked.
- One token change: `SetPixelFormat`'s local `bits` is the blue bit count,
  now `bBits` (CUR 100 in all three images after it).
- Seen, not marked (Dreamcast-only reconstructions with no retail body to
  check): `importCroppedPCXFile` and `Crop` index the source with offsets
  of -1 for a fully transparent image; `GetPixel`'s switch has no default.

game.cpp, from the top to line 3100 (data and constants, generator, the
pool loaders and savers, playerData, puzzle pieces, boats, the hero pickers, the
string, rumour and vector serializers, setup_shipyards, SavedGameHeader,
`game::Load`, `SGameSetupOptions`, up to the body of the `game::Save`
lever). The rest is not read. `LoadMap`, `RandomizeEvents`,
`readMapPlayerSlot`, `ValidateVictoryLossConditions` (non-exact) and
`TransmitSaveGame` (CUR 99.98) lie beyond that line; the `volatile` lever
in `SetupPuzzlePieces` is untouched.
- `g_monType` spells its twelve creatures (the compiled object carries the
  same twelve bytes); `generator::Grow` tests `CREATURE_NONE`;
  `playerData::add_garrison_hero` returns `false`/`true`.
- Bug marks: `SGameSetupOptions::save` writes `m_color` twice and never
  `m_handicap` (retail pushes `this` and 8 twice), and `load` mirrors it:
  the handicaps are not saved. `LoadSignPool`/`SaveSignPool` carry the
  sign count in a signed char, so more than 127 signs resize to a
  negative count on load.
  `setup_shipyards` bounds y by `MAP_WIDTH` and x by `MAP_HEIGHT`
  (square maps). Quirks: `playerData::NextTown` reads
  `g_currentPlayer`'s selected town; `SavedGameHeader::Save` writes its 32
  reserved bytes and the file-name buffer's tail uninitialised.
- Notes: `applySavedGameHeader`'s note had a sentence cut in the middle;
  the hourglass note described a second global that is not there;
  the stale "RandomizeEvents residual (87.01%)" block above the
  black-box constants is gone and its failed probes sit in that
  function's note; `calculate_production`, `playerData::save` and
  `GetNewHeroId` lose residual scores of functions that are exact now
  (`save`'s note names `writePackedBits`, which owns the statements it
  described).
- Not applied: the file constants that copy header values
  (`g_mapHeaderPlayerCount` 8, `g_productionArtifact*`,
  `g_artifactWizardsWellId`, the general-text rows 10/431/209/213/264/265)
  are constant names, lane A's; `m_townIds[0x48]` and the `0x48` loops in
  `playerData::load`/`save`, the four generator slots, the 64-boat cap and
  the save-version thresholds 25/28/37 at their non-hero uses have no
  names; `m_difficulty > 2` would need `>= g_gameDifficultyExpert`, a
  different compare; `UpdBottomView(1, 1, 1)` passes int literals for
  `bool` parameters at 43 sites tree-wide.

Proposals for lane A (headers, enum and constant names):
1. `advmgr.h` `ECursorTypeState` `CURSOR_TYPE_8`/`CURSOR_TYPE_34` are
   `BOAT` (8) and `HERO` (34) of `TAdventureObjectType`: `SetHeroContext`
   picks between them by `HERO_FLAG_IN_BOAT`, `DoEventBoat` stores 8 on
   boarding and `DoEventAnchor` 34 on landing, and `SeedTo` passes
   `m_cursorType == 8` as `SeedPosition`'s in-boat argument. The header
   note says no name covers the domain.
2. `advmgr.h` `ADVENTURE_ANIMATION_MAX_ELAPSED` (180) is the animation
   interval: `updateScreen` advances the timer by `max(180, elapsed)` and
   `open` sets the first deadline to `get() + 180`. It is a minimum step.
3. `advmgr.h`, the note on `EHeroViewTile`: the view is 608x544, 19 by 17
   tiles, and the draw loops run -1..`COMPLETE_DRAW_LAST_X/Y` (one margin
   cell on each side); (9, 8) is the centre tile. The note says
   `LAST + 1` by `LAST + 1`.
4. `mapcell.h` `CObjectType::m_suppressDraw` is the Dreamcast `IsUnderlay`
   member (the roster comment at mapcell.h:751 lists it; mapcell.cpp
   copies `getBUnderlay()` into it): `DrawUnderlay` draws exactly these
   objects and `DrawAdvObj`/`DrawAdvObjShadow` skip them.
5. `videogamestate.h`/`gamecontext.h`: `g_videoGameState` is the
   installed-product context (its backing int is `g_defaultGameContext`,
   3 in Complete). It indexes `g_gameContextFeatures` and
   `g_resourceArchiveContexts`, is sent as `CNetPlayerInfo::m_version`,
   rejects AB-format maps under value 2 (game.h), and in
   `game::GetNewHeroId` value 2 keeps Conflux heroes out of other towns'
   pools. `EVideoGameState` (1..3, named after two video uses) and
   `SINGLE_SELECTION_CONTEXT_1..3` are the same domain.

Validation (rebased onto `9a0a6142f`): single-unit fast builds after each
step (advmgr 123/127, game 289/294, cspriteframe 14/14, 23/23 and 3/3 at
MAX 100, no MAX change), then one all-units fast build per image: game
4757/4830, h3maped 6212/6271, h3ccmped 1596/1606, each with no
per-function MAX change. The max-drops check prints 0 for all three. The
cleanliness board is unchanged (casts to enum types 32, reinterpret_casts
24, .cpp-local enums 48).

Seen in game.cpp, not marked: `loadString` and `saveString` leak their
buffer on a short read or write; the rumour serializers test the
`m_rumourState` transfer against `sizeof(int)`; `getStartingHeroId` indexes
with `random(1, 0) - 1` when no hero is free; the black-market count is a
signed char like the sign count.

Remaining for this lane: game.cpp from `game::Save` (line 3101); the shared sources
resourcemanager, herodefs, artifact, objecttype (textresource, spelldefs
and creaturetype have a recorded read by the first lane); rmg* and
victor*; the final consistency pass.

## Batch 12 (the rest of game.cpp, the shared sources, the small RMG units, Victor)

Rule change for this batch: what blocks a token change is a current score
below the banked one. A non-exact function whose CUR equals its MAX may
take an existing enumerator for the same literal; nothing that could alter
its bytes is touched. The four game.cpp bodies edited that way keep their
scores to the last digit (below).

game.cpp, from `game::Save` (line 3101) to the end; the whole file is now
read. `game::Save` (lever) and `TransmitSaveGame` (CUR below MAX in the
previous batch's builds) received comments only.

- Bug marks:
  - `SetCannedRumour` takes the text by the roll (1..available), not by the
    slot it marks: row 0 is never told, a roll of 256 reads one past the
    256-row table, and the used marks do not follow the rumours shown. Its
    locals now carry Dreamcast's names (`numValidRumours`, `x`,
    `rumourIndex`), under which the bug reads as written.
  - `SetSpecialRumour`'s grail direction tests `m_ultimateArtifactX` in every
    arm and never reads y; only north-west, south-east and centre can be
    told (seerhut.cpp's monster direction chain is the intended shape).
  - `PerMonth` scans y by the width and x by the height, and its dwelling
    loop runs `j <= 14`, one past the fourteen slots (harmless: building id
    44 does not exist).
  - `RandomizeHolyGrail` bounds y by `MAP_WIDTH`; with no diggable cell it
    rolls `random(0, -1)` on a flipped level.
  - `get_new_hero` returns `HERO_COUNT` when no hero of the class is free;
    `set_weekly_recruits` tests for -1.
  - `CreateTownHeroes`: the campaign arm and the plain arm are the same call.
- Names in exact functions: `heroIdNone`, `ARTIFACT_NONE`,
  `VICTORY_CONDITION_NONE`, `hero::HERO_AVAILABILITY_TAVERN_POOL` (the 0x40
  and 64 stores into `m_heroAvailability`), `NET_MESSAGE_RECIPIENT_ALL`
  (`toWho = 0x7f`), `NUM_PLAYERS`, `WINDOW_SCREEN_WIDTH/HEIGHT`,
  `TOWN_DWELLING_COUNT`, `LITH_ONEWAY_EXIT`/`LITH_TWOWAY`/`WHIRLPOOL` for
  the three teleporter cell types, the `TAdventureMapWindow` button ids in
  `setComputerScreenWidgetsEnabled`, `1 << eTerrainWater` and
  `1 << eTerrainSubterranean` for two cartographer masks, `false`/`true`
  in `get_random_lith`.
- Names in non-exact bodies (CUR equal to MAX before and after):
  `RandomizeEvents` 93.691956 and `randomize_tomb`, which it expands (the
  artifact class bits, `ARTIFACT_NONE`, `CREATURE_TROGLODYTE`, `MB_OK`);
  `LoadMap` 99.98594 (`SPELL_FLAG_DISABLED_BY_DEFAULT`); `readMapPlayerSlot`
  96.58685 (`heroIdNone`); `ValidateVictoryLossConditions` 98.162964
  (`VICTORY_CONDITION_NONE`, four stores).
- Notes: stale field spellings (`f_1f698`, `field_1f644`) in `game::Save`
  and `GetRandomMonster`; `NewSMapHeader::Load`'s "Residual (98.41%)"
  sentence (the function is exact); evidence comments that sat between the
  address lines and the signature moved above them (`viewArmy`,
  `ComputeDailyGold`, `PerDay`, `TransmitSaveGame`); detached paragraphs
  joined to their functions.
- Not applied: `std::fill_n(m_playerDisabled, 8, false)` (an enumerator
  changes `fill_n`'s deduced count type); `m_legalAlignments &= 0xfeff`
  (`~(1 << TOWN_CONFLUX)` is a different constant type; a comment names the
  bit); `m_gameVersion` 0/1/2, the `< 13` campaign bound, the visibility
  radii 3/5/20, `m_ultimateRadius = 0x7f`, the 9/8 grail view offsets,
  `g_newTurn[0..7]`, the 256 rumours and the eight lith colours (no names);
  `m_heroId == -1` in the two condition records (`int` fields);
  `m_armies[i] = -1` in `SetRandomHeroArmies` (consistency pass).
- Seen, not marked: `nextPlayer` counts `humans` and never reads it;
  `readString` leaks its buffer on a short read; `GiveTimeEventReward`'s
  `j <= GOLD` is always true; `TransmitSaveGame`'s single-recipient abort
  returns without `delete[] data` and never destroys its main message;
  `ReceiveSaveGame`'s dropped-player return leaks both buffers and a failed
  open still writes; `GetRandomArtifactId`'s recursion has no floor;
  `ProcessOnMapTowns` converts a random town's cell twice.

Shared sources (compiled by the editor images). Read whole:
resourcemanager.cpp, artifact.cpp, objecttype.cpp and herodefs.cpp (its two
initial tables were rewritten by script and checked through the compiled
data, not row by row).

- herodefs: the hero table's `THeroClass(n)` casts and starting-spell
  numbers become enumerators, the class table's town types `TOWN_*`; the
  spreadsheet row guards read `kNumHeroClasses + 2` and `kNumSecSkills + 2`.
- artifact: `g_spellGivingArtifacts` lists its nine artifacts by name.
- objecttype: `sizeof` for the four mask reads; the trigger scan is bounded
  by `kMaxObjWidth`; the text reader's nine-bit masks are
  `bitset<kNumTerrainTypes - 1>` as the writer's are; the map writer's
  "wall (90.58)" note is reduced to its source facts (the function is exact).
- resourcemanager: `MB_OK`; bug mark in `GetSprite` (the compact frame arm
  passes `croppedHeader.m_encoding`, which that arm never read; the map
  editor's copy is exact); the Dreamcast note on `GetFromCache` moves back
  from above a library row; `reportMissingSample`'s 98.23% note is condensed
  (`loadSample` is exact).
- Not applied: `g_combinationArtifactTable` and `g_disabledArtifacts`
  (`TArtifact` names 103 of 144 ids; 138, 140..143 and several components
  have none); `TCacheMapKey`'s 12/13, the eight archive slots and
  `Open`'s notes (global and constructor positions are the layout lane's);
  herodefs' 156 (`game::HERO_COUNT` is not visible there);
  `InitializeArtifactTraitsTable`'s 146/3/9/12 (non-exact in all images).
- Candidate objects name their anonymous namespace per compile
  (`objecttype.cpp1...`, `...cpp2...`), so a unit's `.bss` order differs
  between two builds of the same source; compare initialised sections only.

RMG, small units. Read whole: rmg_support.cpp, rmg_river.cpp, rmg_road.cpp,
rmg_voronoi.cpp. One comment: `clearRmgLineRectangle` refreshes the right
column down to `height - 1` where the left column goes to `height`, so the
cell below the right column is skipped when the rectangle ends one row
above the bottom. Nothing else adoptable (the pattern-table definitions
are the layout lane's).

Victor (third-party C library): read whole, all seven units. Two comments:
the kernels' header named victor.cpp as their caller (it is
victor_loadpcx.cpp); `loadpcx`'s RGB arm falls into the indexed copy.
Seen and left: the status literals -1/-4/-12/-14/-16/-42 (Victor's public
error codes, no names here), `_llseek` origins 0 and 2, `biBitCount == 1`
beside `victorMonochrome` uses.

Proposals for lane A:
1. `PerMonth`'s local `numcreaturemonthcreatures` is Dreamcast's
   `NUM_CREATURE_MONTH_CREATURES` (CodeView local constant of
   `game::PerMonth`).
2. Hero id 45 has three names (`g_campaignArmyOverrideHero` in game.cpp,
   `hero::LEVEL_UP_OVERRIDE_HERO_ID`, `g_lossHero45` in
   victorylossconditions.cpp) and a literal `getHero(45)` in `newMap`;
   Dreamcast's `THeroID::eHeroSolmyr` is the id.
3. `g_savedHeroNone` (0xff) also tests the victory and loss type bytes in
   `NewSMapHeader::Read` and `load`: a "no condition" sentinel, not a hero.
4. There is no `LOSS_CONDITION_NONE` (-1): `ValidateVictoryLossConditions`
   (three stores), `NewSMapHeader::Save` and the record's constructor
   spell -1 beside `VICTORY_CONDITION_NONE`.
5. `MonsterInfo::m_unused27` (mapcell.h) is used: `PerWeek` keeps the
   sixteenths of the weekly growth in it (`count = (m_qty << 4) + it`).
6. `TArtifact` lacks 41 of 144 ids, among them 138 (game.cpp's
   `g_artifactWizardsWellId`), 140 and the disabled 141..143; with them
   artifact.cpp's combination and disabled tables can be spelled by name.
7. herodefs.cpp's 156 (four uses) is `game::HERO_COUNT`, which that file
   cannot see; `THeroClassTraits::m_foundInTownType[9]` is
   `TOWN_TYPE_COUNT`.
8. `g_mapHeaderPlayerCount` walks `m_players` in `nextPlayer`, and
   `g_monthCreatureRollMax` bounds the month-name roll in `PerMonth`: both
   constants are used outside the role their names give.

Remaining for this lane: rmg.cpp and rmg_terrain.cpp (not read); the final
consistency pass (item 4 of the lane brief), including the 43
`UpdBottomView(1, 1, 1)`-style sites, `ARTIFACT_RECANTERS_CLOAK` for the
two `= 0x53` copies, the hero visit bits in `SetRolloverText` and
`QuickInfo`, and `m_armies[...] != -1`.

Validation (rebased onto `4884411ff`): single-unit fast builds after each
step (game 289/294 at MAX 100; artifact, herodefs, objecttype and
resourcemanager in every image that compiles them; the two edited Victor
units in all three), then one all-units fast build per image: game
4757/4830, h3maped 6212/6271, h3ccmped 1596/1606, each with no per-function
MAX change. The max-drops check prints 0 for all three. The initialised
data sections of the game's four shared objects and of the map editor's
herodefs are byte-identical before and after. The cleanliness board is
unchanged (casts to enum types 32, reinterpret_casts 24, .cpp-local enums
48, C-style casts 0).

## Batch 13 (rmg_terrain, rmg, the herodefs tables, part of the consistency pass)

rmg_terrain.cpp, read whole (1-1902). paintPoint and repairTerrainPoint
(game), hasMatchingDiagonalNeighbour and setTile (h3maped, the latter with
CUR below MAX) keep their tokens.
- Names in exact functions: `RMG_NO_TERRAIN_FRAME`, `SHAPE_FILL`, the four
  diagonal shapes, `RMG_FIXED_TRANSITION_FRAME_COUNT` (it had no user),
  `RMG_FULL_BRUSH_STRENGTH`, `TILE_DIR_COUNT`.
- `selectTerrainTransition`'s forward declaration sat before its own
  definition and is removed.
- Comments: a concatenated data heading, the constructor note's byte counts
  and dangling fragment, one chronology sentence.

rmg.cpp, read whole (1-11845).

The main finding: about 145 `ERmg*` enumerators (and several in rmg.h) had
no C++ user. The matching rewrite of 2026-10-05 (`29ae0418d`) replaced the
named bodies with literals and kept the enums, which `tools/homm3-rmg`
reads. The file before that commit shows where each name applied; the
names are back at those sites. No enumerator was added, removed or renamed.

- Exact functions, five commits by range (1-2306, 2306-3780, 3780-6200,
  6200-8815, 8815-11845): sentinels (`RMG_NO_ZONE`, `RMG_NO_POSITION`,
  `RMG_NO_CATEGORY`, `RMG_TREASURE_NOT_OFFERED`,
  `RMG_BORDER_GUARD_NOT_PLACED`, `eTownNeutral`, `CREATURE_NONE`,
  `ARTIFACT_NONE`, `heroIdNone`), levels, directions, the path costs, the
  placement policies, the rmg.txt and rand_trn.txt columns, town placement
  slots, zone monster strengths, brush strength, noise corners, density
  areas, road and river types, quest scores, player, hero, creature and
  resource counts, map-version tests, object types (`BLACK_BOX`, `SEER`,
  `MONSTER`, `RANDOM_MONSTER`, `TERRAIN_HOLE`, ...).
- Tables: both object-limit tables name their 54 object types,
  `g_rmgTerrainTownChoices` its towns, `g_rmgDecorationTypes` its six
  expansion types; nine tables take their extent by name. The initialised
  data of rmg.obj is byte-identical before and after in both images.
- 22 non-exact bodies whose CUR equals MAX in every image, one commit:
  value-preserving enumerator uses only. Every low row of both images
  keeps its score to the last digit.
- Redundant forward declaration removed: `generateRmgIslandMask`.
- Comments: residual sentences of seven functions that are exact in both
  images (floodConnectionCosts, canConnect, floodWaterZoneDistances,
  traceBranchEnd, connectJunctionEntrance, tryPlaceMine,
  selectObjectPrototype); canConnect's note sat above initializeDistances;
  the decoration note said the six expansion types have no names;
  selectObjectPrototype's note named the wrong third argument.

Original bugs marked (all already recorded in
`docs/reference/rmg-undefined-behavior.md`; the sites had no comment):

| Site | Bug |
| --- | --- |
| `loadObjectPrototypes` | the monster sort wraps `size() - 1` on an empty list |
| `readRmgTemplateZones` | a row ending before the zone index is still read; RoE maps clear `m_allowedMonsters[TOWN_CONFLUX]`, which is Fortress's slot |
| `readRmgTemplateConnections` | the second zone's blank test reads the first zone's column again |
| `loadTemplates` | the short-row guard admits a row that ends at the minimum size |
| `placeBorderGuard` | a missing guard prototype returns 0, which is a colour |
| `createSubterraneanGate` | one guard value serves both entrances |
| `createRoads` | `size() - 1` wraps with no road target |
| `filterZonePositions` | quirk: the `> 0` test leaves a lone unused-level candidate at index zero in place |
| `initializeZones` | quirk: `m_mapVersion >= 0` is always true |

Rejected probe: `createGroundConnection`'s crossing count spelled
`(n + RMG_BORDER_CELLS_PER_CROSSING - 1) / RMG_BORDER_CELLS_PER_CROSSING`
lowers the game 99.03 -> 95.87 (one more tuple moves the early return's
destructor expansion); the 39 and 40 stay literals, noted at the function.

Not applied in rmg.cpp:
- Frozen: `fillTreasureGroup` (lever); `type_quest_creature_def::generate`
  (its `0x41` is `RANDOM_ARTIFACT`), `writeMapHeader` (version tests 1/2,
  eight-player extents, 128, 129, `bitset<70>`) with CUR below MAX in the
  game; `createMonolithConnection`, `createRiverToOutlet`,
  `filterZonePositions` with CUR below MAX in h3maped.
- No name: the 32000/-32000 empty bounds and "unlimited" object limits,
  the progress step counts, `/ 1296`, the six land terrains and three water
  kinds of two `rand()` draws, island margins, mine guard values, the step
  costs of the three distance floods, player `-1` (no owner) in the town
  placers, `m_townChoices != -1` (a random town, not `eTownNeutral`).
- Cartographer and creature-bank subtypes in `initializeObjectGenerators`:
  `advmgr.h` and `creature_bank.h` are not included.

herodefs.cpp: both initial tables read row by row (lines 16-202). Nothing
to change. Two rows carry `eSecSkillNone` with `eMasteryBasic` (lines 86
and 137, retail data).

Consistency pass, the part that is done (each in its own commit):
- `UpdBottomView`'s three `bool` arguments are `true`/`false` at the 21
  sites in this lane's six files.
- `CREATURE_NONE` for the empty army slot at four exact sites
  (adventuremapwindow twice, creature_bank, game).
- `hero::HERO_FLAG_*` for the 38 visit-bit tests in SetRolloverText,
  QuickInfo (advmgr) and AI_value_of_event, value_of_idol (philai); non-exact,
  scores unchanged.
- `SPELL_BERSERK` in army's do_attack; `TOWN_DWELLING_SLOTS` in ai_player's
  calculate_demand and value_of_hiring; non-exact, scores unchanged.
- The Recanter's Cloak copies in ai_combat.cpp and spells.cpp: lane A
  retired both file constants on main (the sites spell
  `ARTIFACT_RECANTERS_CLOAK`), so this lane's initializer edit was dropped
  in the rebase.
- campaignbrief's constructor passes `DIALOG_RETURN_OK`/`CANCEL` as its two
  button ids; non-exact, score unchanged.

Consistency pass, not done:
- The other "not applied: non-exact" items of batches 1-12 whose functions
  now have CUR equal to MAX: combatresultswindow's constructor (justify,
  window and icon flags, `CREATURE_NONE`), viewarmywindow's battle
  constructor, `cast_spell` in spells, overview's `windowHandler`,
  campaignbrief's handler, philai's `getPrimarySkill` arguments, advmgr's
  `DoAdvCommand` (`0xea5f`) and `QuickInfo` (`NormalDialog` type 4), kb's
  `EarlySetup`, the non-exact game.cpp and customcampaign bodies beyond
  batch 12's four.
- A site-by-site check of lane A's other names (`SPELL_FLAG_DAMAGE`,
  `VIDEO_ID_PAGE_TURN_*`, creature flags, recruit, hiscore and bottom-view
  ids, `NORMAL_DIALOG_ICON_COUNT`, `EGameContext`, `EMapDirection`,
  `KEYCODE_*`): only a scan for literal `0x7800..0x7802` was made (it found
  campaignbrief's two and one in command.cpp, the other lane's file).
- The last comment sweep over the files of batches 1-12.
- misc.cpp `ReadPrefsFromRegistry`'s 800/600 would be `WINDOW_SCREEN_*`,
  but `window.h` is not included there (tried: does not compile).

Proposals for lane A:
1. rmg.cpp and rmg.h enumerators that still have no C++ user because their
   helpers are gone: `RMG_PLAYER_LIMIT_*` (three),
   `RMG_PROTOTYPE_PASSABLE_CELLS`/`TRIGGER_CELLS`,
   `RMG_NEIGHBORHOOD_3X3`/`5X5`, `RMG_FULL_`/`HALF_LENGTH_DISPLACEMENT`,
   `RMG_GUARD_ROE_CREATURE_LIMIT`, `RMG_MAP_LEVEL_COUNT` (hotfix only),
   `RMG_BORDER_CELLS_PER_CROSSING` (rejected probe above),
   `RMG_AB_ARTIFACT_COUNT` (its site is the frozen `writeMapHeader`). The
   Rust crate may use them as `raw::NAME`; check there before retiring any.
2. rmg_terrain.cpp `ERmgNeighbourStep` (`RMG_STEP_*`) and rmg_terrain.h
   `ERmgTerrainGapAxis` have no user: their helpers were replaced by the
   Loki-form bodies in `29ae0418d`.
3. rmg_terrain.h `RMG_BRUSH_STRENGTH` and `RMG_FULL_BRUSH_STRENGTH`: the
   first is used only by rmg.cpp, the second only by rmg_terrain.cpp.
4. `m_townChoices` uses -1 for "random town" (rmg_request.h says so);
   `eTownNeutral` has the value and another meaning. `initializeZones` and
   `writeMapHeader` test the literal.
5. The town placers pass player `-1` for a neutral town
   (`tryPlacePrimaryTown(zone, alignment, -1, 1)`): no name.
6. `g_rmgArtifactVialOfDragonBlood` and `g_rmgQuestArtifactClass` are
   TU-local constants that copy `ARTIFACT_VIAL_OF_DRAGON_BLOOD` and
   `ArtifactClassTreasure`.
7. (Done by lane A on main: the TU-local `g_artifactRecantersCloak`
   copies in ai_combat.cpp and spells.cpp are retired.)
8. herodefs.cpp `akHeroClassTraits`'s extent is 18 where the table it binds
   is declared `[kNumHeroClasses]`.

Validation (still based on `4884411ff`, not rebased): every commit was
checked with single-unit fast builds of the units it touches, in the game
and, for rmg and rmg_terrain, in h3maped (rmg 244/264 and 309/338,
rmg_terrain 81/83 and 81/82 at MAX 100; no MAX change; low rows compared
to the last digit after each step). The max-drops check prints 0 for the
game, h3maped and h3ccmped on the final tip. Not run on the final tip:
all-units fast builds and the cleanliness board (a landing held the lock
when the lane was handed over). No file of this batch is compiled by
h3ccmped.

The all-units builds and the board on the rebased tip, and the "not done"
list above, are batch 14.

## Batch 14 (rebase, the rest of the consistency pass, closing)

Rebase onto `6e2d2e257` (lane A's enum merges on main): one conflict.
Lane A retired the Recanter's Cloak file constants in ai_combat.cpp and
spells.cpp, so this lane's initializer commit was dropped. On the rebased
tip, the all-units fast builds ran one image at a time: game 4757/4830,
h3maped 6212/6271, h3ccmped 1596/1606 exact, no per-function MAX change.
max-drops printed 0/0/0. The game board's counts equal a clean `6e2d2e257`.

Consistency pass, the rest (one commit per item; every non-exact function
kept CUR = MAX to the last digit):

| Site | Names | Function |
| --- | --- | --- |
| combatresultswindow constructor | `font::*_JUSTIFIED` (14), `WINDOW_FLAG_SHADOWED`, `iconWidget::ICON_STYLE_PLAIN` (3), `CREATURE_NONE` (3) | 99.860664 |
| viewarmywindow battle constructor | `WINDOW_FLAG_SAVE_BACKGROUND \| WINDOW_FLAG_SHADOWED` (as its siblings), `font::LEFT_JUSTIFIED`; its 97.20% note dated | 99.01849 |
| spells `cast_spell` | `NORMAL_DIALOG_DEFAULT`, `TCombatWindow::COMBAT_RIGHT_COMMAND_0_ID` with `WIDGET_DIMMED \| WIDGET_UPDATE`, `eSpellEffectLightningBolt`, `get_spell_time(SPELL_HYPNOTIZE)` | 99.98393 |
| overview `windowHandler` | `WINDOW_SCREEN_WIDTH/HEIGHT` (2) | 98.29183 |
| campaignbrief constructor, `CampaignBriefHandler` | `NORMAL_DIALOG_DEFAULT` (2), `font::HEADING_HIGHLIGHT`/`PRIMARY_HIGHLIGHT` for four `static_cast<font::TColor>`, justify (7), `WINDOW_SCREEN_*` (2); `NORMAL_DIALOG_POPUP` (3) | 99.81708, 91.02702 |
| philai `get_skill_value` | `ePriSkillAttack/Power/Knowledge` (13) | 99.94382 |
| advmgr `QuickInfo` | `NORMAL_DIALOG_POPUP` | 98.95628 |
| advmgr `SetRolloverText`, `QuickInfo` | the six idol, temple and fountain visit sums: `hero::HERO_FLAG_*` for twelve `0x...UL` terms | 98.86061, 98.95628 |
| button hotkeys (recruit, hiscore, puzzlewindow, armygrp, campaignbrief, viewwrld, overview, kb, adventuremapwindow) | `KEYCODE_ESCAPE/ENTER` and the letters with names (`C`, `S`, `V`, `P`, `T`, `A`) | exact, except the campaignbrief constructor |
| ai_combat `type_AI_combat_data` | `m_magicTerrain = MAGIC_TERRAIN_INVALID` | exact |

Lane A's names, checked site by site in this lane's files:
`DIALOG_RETURN_*` (no literal 0x7800..0x7802 left), `SPELL_FLAG_DAMAGE`
and `VIDEO_ID_PAGE_TURN_*` (spellbookwindow already uses them; no other
site), `creatureFlags` (no literal attribute test), `hero::EHeroFlags`
(the UL sums above were the last literal tests), recruit and hiscore ids
(no literal left), `NORMAL_DIALOG_ICON_COUNT` (kb only),
`ARTIFACT_RECANTERS_CLOAK` (lane A), `EGameContext` (smackmgr, game and
resourcemanager already spell it), `EMapDirection` (cursor, findpath and
ai_player already spell it), `KEYCODE_*` (above), `EMapDimension` (no
site), `EMagicTerrain` (above).

Comment sweep of the batch 1-12 files: every comment that gives a score
was matched against the function it sits on. Two present-tense residuals on
exact functions were reworded (philai `GetTurnAIVars`, game
`TransmitSaveGame`). The rest are probe records, lever notes or describe
functions still below 100, and stay. No comment names a constant or
enumerator that lane A retired.

Not applied (this batch):
- Hotkeys without an enumerator: R (campaignbrief restart), H (overview
  heroes), the digits 1/2/4 of viewwrld's magnify buttons, and eight of the
  adventure map's ten (K, U, Q, Z, M, O, H, E). combatresultswindow's
  `set_hotkey(28/1)` and viewarmywindow's 1/28/U/D: `inputmgr.h` is not
  reachable from those TUs (C2065; includes are lane C's).
- `cast_spell`'s `traits->m_flags & 4` and the 0x20070/0x100/0x8 spell
  flags (no `ESpellTraitFlags` names); `GetText(145/144)` in the inlined
  `ShowSpellCastFailure` (no `GENERAL_TEXT_*` names).
- campaignbrief's 235..239 and 243 widget bounds; `DoAdvCommand`'s
  `build_path` limit 0xea5f (59999 elsewhere); `QuickInfo`'s 600/552
  viewport clamps; philai's 2000/1000 gold prices: no names.
- kb `EarlySetup` and its single-call helpers (`LoadGameData`, `InitVars`):
  nothing to name. customcampaign's non-exact bodies: the retain flags
  1..16, campaign versions 4/5, music cue 0x25 and save versions 26/28/36
  have no names. game.cpp has no non-exact body beyond batch 12's four.
- TBottomViewTown's widget ids 0x7d1..0x7d9: the bottom-view enumerators
  name the hero banner's roles (`BOTTOM_VIEW_HERO_PORTRAIT_ID`, ...), not the
  town banner's, so they do not apply.
- event_record `m_previousBoat = (who->m_flags >> 18) & 1`: the shift
  form has no name, and `HERO_FLAG_IN_BOAT` would need another expression.

## What the lane leaves open

For lane A (headers, enums, constants):
1. The eight proposals of batch 13 (item 7 is done on main).
2. `EKeyCodes`: KEYCODE_R, H, K, U, Q, Z, M, O, E and the digits 1 and 4
   for the button hotkeys above (scan codes 0x13, 0x23, 0x25, 0x16, 0x10,
   0x2c, 0x32, 0x18, 0x12, 0x02, 0x05).
3. `ESpellTraitFlags`: bits 4, 8, 0x100, 0x800, 0x1000 and 0x20000 still
   read as literals in spells, army and armygrp.
4. `TBottomViewTown`'s widget ids (town portrait, size, fort, garrison
   border, silo icons, gold text, army slots) have no names.
5. The adventure map's 600x552 viewport (QuickInfo clamps, the draw
   family's 600/544 clip, `ViewPuzzle`'s 8, 8, 592, 544) and the path
   limit 59999.
6. Earlier batches' header proposals (top of this record, batch 9's kb.h
   notes) that main does not yet carry.

For lane C (includes and positions): `inputmgr.h` in combatresultswindow
and viewarmywindow, and `window.h` in misc (`ReadPrefsFromRegistry`'s
800/600), smackmgr (`NextSmackerFrame`, `VideoDrawRects`), mousemgr,
wingraph and bitmap816 (`zBufferDraw`), would let those sites take the
screen and key names.

Original bugs and quirks are marked at their sites; the tables of batches
1-13 list them. None was fixed.

Validation (rebased onto `14b810c9f`, after the last source edit): each
commit was checked with a single-unit game fast build of the units it
touches (none is compiled by h3maped or h3ccmped). Then all-units fast
builds ran one image at a time: game 4757/4830, h3maped 6212/6271 and
h3ccmped 1596/1606 exact, no per-function MAX change. max-drops printed
0/0/0. Every row below 100 in the three images has the same CUR and MAX
to the last digit as before batch 14's edits. The game board's counts
equal a clean `14b810c9f` (casts to enum types 31: the four
`static_cast<font::TColor>` removed in campaignbrief were not among the
counted casts).
