# Game source code review (round 2)

Round 2 of the cleanup (2026-11-29) mirrors the HoMM2 general code review
for the game sources (`src/*.cpp`, `include/*.h`). Editor sources are the
editors lane's. Every change is behaviour- and score-neutral: each touched
unit was rebuilt with `homm3 build --fast UNIT` in every image that
compiles it, and no function's MAX moved. Constant and enum decisions are
recorded in [Enums and constants](enums-constants.md#round-2-game-lane).

## Method

Files were read whole, in this order: game-only units that are fully
exact, then a few small sources shared with the editor images, then the
round-1 leads in `game.cpp` and `rmg.cpp`. Bodies of non-exact functions
were not edited. Functions known to carry a lever were not edited either.

Several literal domains recur in almost every window file. They were
applied per reviewed file, by call identity, never by a global
search-and-replace. A disposable helper (`build/cleanup-game/names.py`,
ignored) rewrote a literal only when the callee's parameter fixes its
domain and the enclosing function is exact:

| Call site | Parameter | Names |
| --- | --- | --- |
| `heroWindow`, `TDialogBox`, `CAdvPopup`, `CHeroWindowEx`, `CSingleSelPopup` constructors | `winType` | `EWindowFlags` (`0x12` = `WINDOW_FLAG_SAVE_BACKGROUND \| WINDOW_FLAG_SHADOWED`) |
| `new textWidget(...)` | `justify` | `font::EJustify` |
| `new iconWidget(...)` | `style` | `iconWidget::EIconStyle` |
| `normalDialog`, `normalDialogTimeOut` | `mbType` | `EMBType` (the five DC names only; the `ORDINAL_n` placeholders are not used) |
| `new button(...)` | `id` `0x7801`/`0x7802` | `DIALOG_RETURN_CANCEL`/`DIALOG_RETURN_OK` |
| `drawWindow`/`draw(update, low, high)` | `0xffff0001, 0xffff` | `WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH` |
| `transmitRemoteData` | recipient `0x7f` | `NET_MESSAGE_RECIPIENT_ALL` |

Other reuses were made by hand where the field or callee proves the domain:
`WINDOW_SCREEN_WIDTH/HEIGHT` for the 800x600 desktop extent,
`MESSAGE_MODIFIER_RIGHT`/`MESSAGE_MODIFIER_MASK`, `widget::WIDGET_*`
status and command values, `baseManager::STATUS_ACTIVE/SUSPENDED`,
`DIALOG_RETURN_TIMEOUT`, `creature_seqid` for `army::playAnimation` and
`m_currFrameType`, `ECombatDirection`/`EFacing` in `path.cpp`,
`SPELL_BIND` for `getSpellTime`, `ETileDirection` in `computeAdjacentDirs`,
`BINKNOSKIP`, the FeelitAPI stiffness and clip masks, and window-local ids
that already existed in the owning header.

## Files fully reviewed

basemgr, hexcell, tiles, gzfile, u2dvers, seerhuttext, quickinfowindow,
subwindow, monframeinfo, resourcedisplay, netmsg, questlogwindow,
adventureoptionswindow, diff, winfile, quickherowindow, gametypewindow,
dialogbox, textscroller, strip, quicktownwindow, campaign, widget, exec,
towngatewindow, dimensiondoorwindow, initialize, textwdgt, mainmenu
(lever function excluded), fly, forcefeedback, levelupwindow, newgame,
customcampaignwindow, binkmanager, path, inputmgr, campaignwindow, border,
iconwdgt, university_window, kbwin, button, combatwindow, textntry,
singleselectionpopups, combatoptionswindow, systemoptionswindow; shared
sources log, error, resource, gamecontext, sample, csequence, objnames.

Domain pass applied and diff reviewed, body only partly read: advspells,
hillfortwindow, combatcontrolsubwindow, scenarioinfo.

## Adopted changes

- Named constants as tabled above; 46 sources and one header changed.
- Parameter names: `TImmMouseEffect`/`t_enclosure`'s placeholder formals
  `a..e` become the IFC `CImmEnclosure::Initialize` roles they feed
  (`wallStiffness`, `wallWidth`, `wallSaturation`, `innerWalls`,
  `outerWalls`); `include/imm_mouse.h` changes with them.
- A misleading base: `systemoptionswindow` mapped hero speed through
  `MUSIC_TYPE_MIDI_ID`, an unrelated button one id below
  `HERO_SPEED_WALK_ID`; it now spells `HERO_SPEED_WALK_ID - 1`.
- Latent defect: `CSequence(int)` passed `sizeof(m_f[0])` (no such member)
  to `MEMSET_LOCAL`, which discards that operand; now `sizeof(f[0])`.
- `sizeof` instead of copied extents: `resource::Name`, `g_commandLine`.
- Header ownership: `iconwdgt.cpp` includes `misc.h` instead of a TU-local
  `random` declaration.
- Comments: two intentional `WndProc` fall-throughs marked; detached or
  orphaned global comments moved to their definitions (`g_noCdRom`,
  `g_dialogDeadline`, the three mainmenu globals, `g_randomTavernText`) or
  removed (game.cpp's calendar-table note, button's carcass note); stale
  score narration removed where the function is now exact
  (`campaignwindow` constructor, `CTeamAlignmentDlg::createWin`,
  `createRequirementMasks`, a stale `/Ob2` note); duplicated DC line
  comments, a truncated comment, stale `field_NN` spellings and wrong
  link-order counts corrected. Failed-probe notes were kept.

## Original bugs marked (not fixed)

| Site | Bug |
| --- | --- |
| `diff.cpp` `CDiffMaker::countSameBytes` | compares before the bounds checks: reads one byte past either buffer |
| `newgame.cpp` `getVictoryConditionText` | the north (0) and south (4) tests repeat x conditions; monsters top/bottom middle are described as centre |
| `campaignwindow.cpp` `~TCampaignWindow` | closes only preview rows 0..5; rows 6..19 keep their Bink handles |
| `customcampaignwindow.cpp` `updateList` | both colour arms highlight the map count (comment only: may be intended) |

## Findings not applied

| Site | Finding | Reason |
| --- | --- | --- |
| `kbwin.cpp:85`, `:277` | C-style casts `(HBRUSH)(COLOR_WINDOW + 1)`, `(DLGPROC)appAbout` | the only spelling is `reinterpret_cast`, which the cleanliness ratchet forbids; the board does not count these two |
| `combatwindow.cpp:421`/`:459` | `combatMessage` dereferences `m_controlSubWindow` before its later null test | retail behaviour |
| `customcampaignwindow.cpp:200` | loop bound `size() + m_firstVisible` should read `- m_firstVisible`; harmless because the slider caps the origin | retail behaviour |
| `textntry.cpp:479` | `setupDisplayString` copies into `char shown[300]` where `draw` uses 600 | retail behaviour; overflow only past 299 characters |
| `exec.cpp:71` | `doDialog` saves at most 20 managers without a bound check | retail behaviour |
| `combatoptionswindow.cpp:330` | `msg.m_id != MESSAGE_KEY_DOWN &&` is redundant before `== MESSAGE_WIDGET` | not tested; compare spelling can change VC6 output |
| `systemoptionswindow.cpp:461` | AI speed maps through `HERO_SPEED_GALLOP_ID` as base, as the header's `AI_SPEED_BLACKOUT_VALUE` does | needs a header-owned base name; batch with the header |
| `systemoptionswindow.cpp:296` | `id - 195` (= `MUSIC_VOLUME_0_ID - 6`) | no clearer spelling without a new constant |
| `quickherowindow.cpp:126` | `118` is the RoE `kNumCreatureTypes` (DC `eCreatureCatapult`) | needs a game-level name in `armygrp.h`; `rmg.h` and an editor file have private copies (`RMG_ROE_CREATURE_TYPE_COUNT`, `kNumRoECreatures`) |
| `questlogwindow.cpp:164`, `:211`; `strip.cpp` | visible-row count 16, slider id 17, strip widget-id families 100..147 | need new header enumerators; `.cpp`-local enums are ratcheted |
| `include/resourcedisplay.h:51` | `m_resourceWidgets[7]` is `NUM_RESOURCES` | header edit not batched this round |
| `mainmenu.cpp` `g_lastDiskSpaceCheck` | is the lobby-launch timestamp (comment added) | renaming a `DATA` global in the lever TU deferred |
| `widget.cpp` `widget::main` returns 1/2 | equal to `MESSAGE_DISPATCH_*` | same values; domain not proven |
| widget style 8, `bitmapBorder` style `0x800`, `textEntryWidget` style `0x100` | no name exists | needs evidence for a new domain |

## Levers and pins seen

- `mainmenu.cpp` `mainMenuHandler` (`LEVER:` eec66f3a9, "FLAGGED FOR
  CLEANUP"): untouched, including its literal `normalDialog` types 1/2/4.
  Its long comment still says the reference form "lives on the levers
  branch"; it is in this branch now.
- `seerhut.cpp`, `game.cpp` (`game::save`), `rmg.cpp`
  (`fillTreasureGroup`), `philai.cpp` (`getTurnAIVars`),
  `singleselectionwindow.cpp`, `townmgr.cpp`: lever commits; not reviewed.
- No `#pragma inline_depth`/`auto_inline` was found in the reviewed files.

## Not reached

The other ~95 game units, including every unit with open matching work
(`advmgr`, `ai`, `ai_player`, `army`, `artifact`, `castle`,
`customcampaign`, `game`, `hero`, `kb`, `misc`, `overview`, `philai`,
`puzzlewindow`, `resourcemanager`, `rmg*`, `search`, `smackmgr`, `spells`,
`townmgr`, `tradpost`, `viewarmywindow`, `viewwrld`, ...), the large exact
units (`events`, `mapcell`, `cmbtmgr`, `ai_tactical`, `remote`,
`command`, `seerhut`, `swapmgr`, `sacrifice_window`, `drawing`, `town`,
`multiplayerwindow`, ...), most shared sources (bitmap*, csprite*,
lodfile, palette, resourcemanager, victor*, rmg*) and every top-level
header beyond `imm_mouse.h`. The table-driven pass above still finds 1,319
domain literals in exact functions of unreviewed files (townmgr 418,
events 206, hero 139, tradpost 108, singleselectionwindow 88, ...).
