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
| `NormalDialog`, `NormalDialogTimeOut` | `mbType` | `EMBType` (the five DC names only; the `ORDINAL_n` placeholders are not used) |
| `new button(...)` | `id` `0x7801`/`0x7802` | `DIALOG_RETURN_CANCEL`/`DIALOG_RETURN_OK` |
| `DrawWindow`/`draw(update, low, high)` | `0xffff0001, 0xffff` | `WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH` |
| `TransmitRemoteData` | recipient `0x7f` | `NET_MESSAGE_RECIPIENT_ALL` |

Other reuses were made by hand where the field or callee proves the domain:
`WINDOW_SCREEN_WIDTH/HEIGHT` for the 800x600 desktop extent,
`MESSAGE_MODIFIER_RIGHT`/`MESSAGE_MODIFIER_MASK`, `widget::WIDGET_*`
status and command values, `baseManager::STATUS_ACTIVE/SUSPENDED`,
`DIALOG_RETURN_TIMEOUT`, `creature_seqid` for `army::PlayAnimation` and
`m_currFrameType`, `ECombatDirection`/`EFacing` in `path.cpp`,
`SPELL_BIND` for `get_spell_time`, `ETileDirection` in `computeAdjacentDirs`,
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
  `outerWalls`); `include/Game/imm_mouse.h` changes with them.
- A misleading base: `systemoptionswindow` mapped hero speed through
  `MUSIC_TYPE_MIDI_ID`, an unrelated button one id below
  `HERO_SPEED_WALK_ID`; it now spells `HERO_SPEED_WALK_ID - 1`.
- Latent defect: `CSequence(int)` passed `sizeof(m_f[0])` (no such member)
  to `MEMSET_LOCAL`, which discards that operand; now `sizeof(f[0])`.
- `sizeof` instead of copied extents: `resource::Name`, `gcCommandLine`.
- Header ownership: `iconwdgt.cpp` includes `misc.h` instead of a TU-local
  `random` declaration.
- Comments: two intentional `WndProc` fall-throughs marked; detached or
  orphaned global comments moved to their definitions (`gbNoCDRom`,
  `giDialogTimeout`, the three mainmenu globals, `g_randomTavernText`) or
  removed (game.cpp's calendar-table note, button's carcass note); stale
  score narration removed where the function is now exact
  (`campaignwindow` constructor, `CTeamAlignmentDlg::CreateWin`,
  `create_requirement_masks`, a stale `/Ob2` note); duplicated DC line
  comments, a truncated comment, stale `field_NN` spellings and wrong
  link-order counts corrected. Failed-probe notes were kept.

## Original bugs marked (not fixed)

| Site | Bug |
| --- | --- |
| `diff.cpp` `CDiffMaker::CountSameBytes` | compares before the bounds checks: reads one byte past either buffer |
| `newgame.cpp` `GetVictoryConditionText` | the north (0) and south (4) tests repeat x conditions; monsters top/bottom middle are described as centre |
| `campaignwindow.cpp` `~TCampaignWindow` | closes only preview rows 0..5; rows 6..19 keep their Bink handles |
| `customcampaignwindow.cpp` `updateList` | both colour arms highlight the map count (comment only: may be intended) |

## Findings not applied

| Site | Finding | Reason |
| --- | --- | --- |
| `kbwin.cpp:85`, `:277` | C-style casts `(HBRUSH)(COLOR_WINDOW + 1)`, `(DLGPROC)appAbout` | the only spelling is `reinterpret_cast`, which the cleanliness ratchet forbids; the board does not count these two |
| `combatwindow.cpp:421`/`:459` | `CombatMessage` dereferences `m_controlSubWindow` before its later null test | retail behaviour |
| `customcampaignwindow.cpp:200` | loop bound `size() + m_firstVisible` should read `- m_firstVisible`; harmless because the slider caps the origin | retail behaviour |
| `textntry.cpp:479` | `SetupDisplayString` copies into `char shown[300]` where `draw` uses 600 | retail behaviour; overflow only past 299 characters |
| `exec.cpp:71` | `DoDialog` saves at most 20 managers without a bound check | retail behaviour |
| `combatoptionswindow.cpp:330` | `msg.m_id != MESSAGE_KEY_DOWN &&` is redundant before `== MESSAGE_WIDGET` | not tested; compare spelling can change VC6 output |
| `systemoptionswindow.cpp:461` | AI speed maps through `HERO_SPEED_GALLOP_ID` as base, as the header's `AI_SPEED_BLACKOUT_VALUE` does | needs a header-owned base name; batch with the header |
| `systemoptionswindow.cpp:296` | `id - 195` (= `MUSIC_VOLUME_0_ID - 6`) | no clearer spelling without a new constant |
| `quickherowindow.cpp:126` | `118` is the RoE `kNumCreatureTypes` (DC `eCreatureCatapult`) | needs a game-level name in `armygrp.h`; `rmg.h` and an editor file have private copies (`RMG_ROE_CREATURE_TYPE_COUNT`, `kNumRoECreatures`) |
| `questlogwindow.cpp:164`, `:211`; `strip.cpp` | visible-row count 16, slider id 17, strip widget-id families 100..147 | need new header enumerators; `.cpp`-local enums are ratcheted |
| `include/Game/resourcedisplay.h:51` | `m_resourceWidgets[7]` is `NUM_RESOURCES` | header edit not batched this round |
| `mainmenu.cpp` `g_lastDiskSpaceCheck` | is the lobby-launch timestamp (comment added) | renaming a `DATA` global in the lever TU deferred |
| `widget.cpp` `widget::Main` returns 1/2 | equal to `MESSAGE_DISPATCH_*` | same values; domain not proven |
| widget style 8, `bitmapBorder` style `0x800`, `textEntryWidget` style `0x100` | no name exists | needs evidence for a new domain |

## Levers and pins seen

- `mainmenu.cpp` `MainMenuHandler` (`LEVER:` eec66f3a9, "FLAGGED FOR
  CLEANUP"): untouched, including its literal `NormalDialog` types 1/2/4.
  Its long comment still says the reference form "lives on the levers
  branch"; it is in this branch now.
- `seerhut.cpp`, `game.cpp` (`game::Save`), `rmg.cpp`
  (`fillTreasureGroup`), `philai.cpp` (`GetTurnAIVars`),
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

## Batch 2 (same round)

### Header changes

| Header | Change |
| --- | --- |
| `systemoptionswindow.h` | New `EWalkSpeedBases` (`HERO_SPEED_BASE_ID`, `AI_SPEED_BASE_ID`) for the configuration's walk-speed ordinals; `AI_SPEED_BLACKOUT_VALUE` derives from the AI base instead of `HERO_SPEED_GALLOP_ID`. |
| `strip.h` | New `EStripWidgetIds` for the two widget-id families the strip comment documents; strip.cpp uses them. |
| `questlogwindow.h` | `QUEST_LOG_VISIBLE_ROWS` (16) and `QUEST_LOG_SLIDER_ID` (17). |
| `resourcedisplay.h` | `m_resourceWidgets`/`m_resourceIconWidgets` sized by `NUM_RESOURCES` (header now includes `armygrp.h`, the owner). |
| `spelldefs.h` | New `ESpellTraitFlags::SPELL_FLAG_DISABLED_BY_DEFAULT = 0x2000` (editors-lane proposal 4) at the spell-traits owner; the editors reuse it. game.cpp's uses are in the non-exact `LoadMap`; rmg.cpp keeps its local `RMG_SPELL_DISABLED_BY_DEFAULT` because it does not include spelldefs.h. |

### Source changes

- Call-site domain pass (helper as before; non-exact and lever functions
  skipped, the lever skip covering the function before and after every
  `LEVER`/`FLAGGED FOR CLEANUP` marker) over events, cmbtmgr, remote,
  command, swapmgr, sacrifice_window, multiplayerwindow, tradpost,
  singleselectionwindow, hero and townmgr. New domain this batch:
  `NormalDialog`'s resource-icon types (`resType1/2/3`) as `EGameResource`
  (`RES_ARTIFACT`, `RES_SPELL`, `RES_GOOD_MORALE`, ...). mapcell, town and
  ai_tactical had no such site.
- hillfortwindow: four loops over resources were bounded by
  `ARMY_GROUP_SLOT_COUNT` (also 7); they now use `NUM_RESOURCES`, and the
  gold slot is `GOLD`. The resource-icon clear messages passed the command
  `WIDGET_CLEAR_STATUS` (6) as the status mask; the value is
  `WIDGET_ACTIVE | WIDGET_DRAWN` and is now spelled so. A stale comment
  about an `id` loop variable is removed.
- combatcontrolsubwindow: every bar button id uses `TCombatWindow`'s own
  enumerators; the round-1 `DIALOG_RETURN_OK` substitution for the
  placement button was reverted (the file records that the dialog-return
  domain is unproven there) in favour of `COMBAT_PLACEMENT_COMMAND_1_ID`.
- spelldefs: school bits by `TSpellSchool` name, mastery limits by
  `TSkillMastery` name. creaturetype: the upgraded-dwelling offset is
  `TOWN_DWELLING_COUNT`. cursor: the default stand sequence is `hs_stand_e`.
- Removed redundant TU-local redeclarations whose owner header is already
  included: `MemError` (hiscore), `RemoteCleanup` (multiplayerwindow),
  `CheckEndGame` (town, with its stale "must not widen its include
  closure" comment; town.cpp includes kb.h).
- mainmenu: the lever comment now names the lever instead of saying it
  lives on a levers branch (comment only).
- Owner declarations (editors-lane proposal 3) were tried and reverted;
  see below. kb.cpp keeps all its local declarations: most of their
  headers carry them only as CODEVIEW comments, as kb.cpp says.

### Findings not applied (batch 2)

| Site | Finding | Reason |
| --- | --- | --- |
| `include/Game/hero.h` | `hero::HERO_FLAG_IN_BOAT = 0x40000` for the documented boat bit of `m_flags` (44 raw sites) | reverted: the new enumerator alone lowers exact `game::TransmitSaveGame` (100 -> 99.98%) and `advManager::ReceiveHeroTownData`; renaming to dodge that would be steering |
| `include/Game/artifact_type.h` | `ARTIFACT_VIAL_OF_DRAGON_BLOOD = 0x7f` (editors-lane proposal 1; NH3API name) | reverted: lowers exact `heroWindowManager::DoDialog`/`DoDialogDraw`/`DoQuickView` (99.96..99.97%); `hero.cpp`/`rmg.cpp` keep their file constants |
| `include/Game/artifact.h`, `include/Game/creaturetype.h`, `include/Game/campaignmovie.h` | owner declarations of `InitializeArtifactTraitsTable`, `InitializeCreatureTypeTraitsTable`, `InitializeCampaignMovieTraitsTable` (editors-lane proposal 3) | reverted: the artifact.h one lowers exact `executive::CallManager` (100 -> 99.96%), the creaturetype.h and campaignmovie.h ones lower exact `std::basic_string::_Copy` (adventuremapwindow, 99.95%) and `advManager::ReceiveHeroTownData` (99.98%); kb.cpp and the editors keep their local declarations |
| `include/Game/campaignmovie.h`, `include/Game/campaignmusic.h` | `CAMPAIGN_MOVIE_COUNT_AB = 57`, `CAMPAIGN_MUSIC_DEFAULT_CUE = 0x22` (editors-lane proposal 4) | reverted with the same campaign headers: same two exact dips; the values have no game consumer, only campaign-editor ones |
| `include/Game/armygrp.h` | `kNumRoECreatureTypes = 118` (DC `kNumCreatureTypes`) for `quickherowindow.cpp:126` and `rmg.h`'s `RMG_ROE_CREATURE_TYPE_COUNT`/`RMG_CREATURE_TYPE_COUNT` | reverted: one new identifier in `armygrp.h`, as its own enum or inside `TCreatureType`, lowers exact CUR in `executive::CallManager` (100 -> 99.96%, reported as a MAX drop) and `heroWindowManager::DoDialog`/`DoDialogDraw`/`DoQuickView` (99.96..99.97%), with smaller dips in command, events and adventuremapwindow |
| `include/{remote,netmsg}.h` `DestroyMsg`; `{advmgr,kb}.h` `GetMapExtra`; `{forcefeedback,game}.h` `initImmMouse`/`playImmEffect`; `{misc,mapcell}.h` `random`; `{remote,adventuremapwindow}.h` `SendChat`; `{armygrp,spelldefs}.h` `SpellTargetsASingleArmy`; `{advmgr,smackmgr}.h` `VideoPause/Resume` | the same free function declared in two headers | the comments at several of them record include-set sensitivity; merging needs per-header include changes measured in all images |
| `include/Game/army.h:869/873/969` (`resetPath`, `validRange`, `doHydraAttack`), `game.h:2143` (`TCheatCode::getCode`), `spellbookwindow.h:148` (`getPage`), `campaignbrief.h:482` | declared, never defined or called | no DC procedure matches; removing declarations is known to shift C1 handles (`seerhut.h`'s note), so left for a measured pass |
| `events.cpp:757/1081/3619`, `dxplay.cpp:27..31`, `philai.cpp`, `kb.cpp`, `singleselectionwindow.cpp`, `advmgr.cpp` | TU-local redeclarations of header functions | dxplay's are needed (the header only has friend declarations); the rest are in non-exact or lever TUs or carry a documented reason |
| `bitmap816.cpp:293` | `800, 600, 1600` screen extent and pitch | shared library unit without `window.h`; adding the include is an include-set change |
| `hero.cpp:3707` | `m_field64 = m_widgets.back()` on the still-empty vector reads before its storage | retail behaviour (the header already documents the read) |
| `textresource.cpp` | `TTextResource::getSize` adds the string count, not bytes; the quote-unescape `memcpy` overlaps | retail behaviour |
| `scenarioinfo.cpp` | widget ids 338..387 and hotspot ids stay numeric | they belong to `TSingleSelectionWindow`'s DC id enum, not yet mapped |

### Coverage after batch 2

- Read in full this batch: advspells, hillfortwindow, combatcontrolsubwindow,
  cursor, textresource, spelldefs, creaturetype (code; data tables
  skimmed). scenarioinfo remains partly read.
- Call-site pass only (diffs reviewed, bodies not read in full): events,
  cmbtmgr, remote, command, swapmgr, sacrifice_window, multiplayerwindow,
  tradpost, singleselectionwindow, hero, townmgr, game, town, hiscore,
  ai_tactical, findpath, drawing. mapcell, town and ai_tactical had almost
  no such site.
- Header pass: duplicate declarations across headers and dead declarations
  inventoried (table above); five headers changed. Several other headers
  could not take a single new identifier without moving exact functions in
  other TUs (armygrp.h, hero.h, artifact_type.h, artifact.h, creaturetype.h,
  campaignmovie.h, campaignmusic.h); this include-set sensitivity is the
  main constraint on further header cleanup.
- Not reached: the remaining shared sources (bitmap*, csprite*, lodfile,
  palette, resourcemanager, herodefs, artifact, objecttype, rmg*,
  victor*), full reads of the large units above, and headers beyond the
  inventory.

## Batch 3 (same round)

### Header-noise decisions reversed (226aaba2a)

Batch 2 reverted four header additions because each moved exact
functions in other TUs to 99.9x CUR. Under the round's header-noise rule
(an unchanged-source CUR dip is noise when no MAX drops) they are
adopted after all, together with one home per duplicated declaration:

| Header | Change |
| --- | --- |
| `hero.h` | `hero::EHeroFlags::HERO_FLAG_IN_BOAT = 0x40000` (the documented boat bit of `m_flags`); `IsFlying`/`CanWalkOnWater` and the exact sites in advspells, cmbtmgr, events and hero use it. cursor, findpath, event_record and viewwrld (second lane) and advmgr/ai_player (non-exact or not yet reviewed sites) still spell 0x40000. |
| `artifact_type.h` | `ARTIFACT_VIAL_OF_DRAGON_BLOOD = 0x7f` (NH3API); hero.cpp's and rmg.cpp's file constants take it as initializer. |
| `creaturetype.h`, `campaignmovie.h` | owner declarations of `InitializeCreatureTypeTraitsTable` and `InitializeCampaignMovieTraitsTable`; kb.cpp's copy of the first goes. |
| `campaignmovie.h`, `campaignmusic.h` | `CAMPAIGN_MOVIE_COUNT_AB = 57`, `CAMPAIGN_MUSIC_DEFAULT_CUE = 0x22` for the campaign editor. |
| `remote.h`/`netmsg.h`, `kb.h`/`advmgr.h`, `remote.h`/`adventuremapwindow.h`, `armygrp.h`/`spelldefs.h`, `smackmgr.h`/`advmgr.h` | one declaration each for `DestroyMsg`, `GetMapExtra`, `SendChat`, `SpellTargetsASingleArmy`, `VideoPause`/`VideoResume` (the first header named keeps it). |
| `game.h` | keeps the Immersion hooks (forcefeedback.h would drag the IFC SDK into five callers), with a corrected comment; `random` keeps both declarations (mapcell.h's `__fastcall` copy is what non-/Gr consumers need). |

Still out: `kNumRoECreatureTypes` in `armygrp.h` and the `artifact.h`
declaration of `InitializeArtifactTraitsTable` (both moved
`executive::CallManager` while its own source was changing; not retried).

Unchanged-source CUR dips these headers cause, remeasured on the rebased
tip (game, all-units fast build, MAX kept): `basic_string::_Copy`
(adventuremapwindow) 99.9495, `advManager::ReceiveHeroTownData` 99.9825,
`game::TransmitSaveGame` 99.9778, `heroWindowManager::DoDialog` 99.9737,
`DoDialogDraw` 99.9745, `DoQuickView` 99.9621,
`executive::CallManager` 99.9635. The CallManager row is a dip, not a
drop: exec.cpp is identical to main and the max-drops check prints 0.

`TransmitSaveGame`: 226aaba2a restored its retry dialog to the text main
had when it was written; main has since landed `NORMAL_DIALOG_YESNO`
there, so after the rebase the restored text reset its MAX (100 -> 99.98,
CHANGED-CUR). 3da36e2ba takes main's text again; the function is
identical to main and keeps MAX 100.

### Formatting of the call-site pass (88dd50dd0)

080552fb0 re-wrapped calls in 18 files, and continuation lines came out
mixed (first argument on the opening line, the rest at +4, the last line
paren-aligned) or over 80 columns. Every statement that commit touched
was re-packed to the surrounding style: the pre-commit layout where it
still fits, otherwise paren-aligned or broken after the paren, keeping
NormalDialog's type/extra pairs together when possible. Tokens are
unchanged in all nine changed files (checked per statement and per
file). tradpost, sacrifice_window, town, cmbtmgr and ai_tactical needed
nothing; cursor's one call is the second lane's.

### Full reads

events, cmbtmgr, remote, command (commits 8a82e8ed8, 7b1789755,
4381876f7, 374d41a48; details in the messages). New header names:
`ADV_EVENT_TEXT_PRISON_RESCUE/HERO_LIMIT/EMPTY` in events.h.

### Original bugs marked (batch 3)

| Site | Bug |
| --- | --- |
| `remote.cpp` `CChatManager::SetMaxLines` | never stores its argument; the arrays are sized from the current `m_maxLines` |
| `remote.cpp` `LobbyLaunchConnect` | `m_networkDefaultName[21] = 0` writes one past the `char[21]` field |
| `remote.cpp` `CNetMsgHandler::CheckHandleNet` | the abort-popup arm stores through `msgReceived` without the null test the other stores have |

### Findings not applied (batch 3)

| Site | Finding | Reason |
| --- | --- | --- |
| `events.cpp` (many visitors) | `hero::m_flags` visit bits: 1 well, 2 stables, 4 buoy, 8 clover field, 0x10/0x2000000 idol luck/morale, 0x20 cursed fountain, 0x40 watering hole, 0x80 oasis, 0x100/0x4000000 temple, 0x1000 robbed pyramid, 0x2000 faerie ring, 0x4000 fountain of youth, 0x8000 mermaid, 0x10000 rally flag, 0x100000 sirens, 0x200000 warrior's tomb, 0x8000000..0x20000000 fountain +1..+3, 0x1000000 the movement-rewrite gate | candidates for `hero::EHeroFlags`; a header batch of its own (hero.h noise must be measured in all images) |
| `events.cpp` `DispatchEvent` | undead-lair masks 0x200/0x400/0x800 belong to the same flag domain; random sign count 25 | CUR 99.997: comments only |
| `events.cpp` `GiveBlackBoxReward` | mana cap 999 | no game-side name (the editor has `TBlackBox::TContents::s_kMaxManaBonus`) |
| `events.cpp` `DoEventShrine` | `result.c_str();` statement with no effect | retail shape, kept |
| `events.cpp` `CreatureBankEvent` | `j <= 6` loops over resources | `< NUM_RESOURCES` changes the compare; `<= GOLD` is possible but not clearer |
| `events.cpp` | a third `do_monster_join_dialog(hero*, TCreatureType, int)` declaration before CreatureBankEvent repeats the one at the monsters family | declaration removal not measured this batch |
| `cmbtmgr.cpp` `CombineGroups` (DC only, no retail RVA) | the inner loop has no break: one source stack is added to every empty destination slot (later adds pass the dismissed CREATURE_NONE) | DC behaviour; reported |
| `cmbtmgr.cpp` `KeepAttack` | `archerIndex` uninitialised for a hex other than the three towers | retail; the comment there says so |
| `cmbtmgr.cpp` | combat menu ids 0xb798.. (`APP_MENU_COMBAT_ORDINAL_*` placeholders), manager id 0x200, grid extents 11 rows | placeholders or no name |
| `remote.cpp` `CChatManager` | 20 hard-coded beside the configurable `m_maxLines` (AddChat, ResumeTimeOuts, ClearChat, lineCounts) | retail |
| `remote.cpp` | `GetRemoteData(bool, bool*)` ignores its second argument; `CAnimatedDlg::DrawWindow` draws the base window twice; `CWaitForRemoteBattleDlg::Wait` neither reseeds nor skips the devils, unlike its two siblings; the transfer video 0x3f has no `EVideoId` name | retail |
| `command.cpp` `automate_first_aid_tent` | the wight/wraith arm and the else arm are identical | retail shape |
| `command.cpp` `GetControl`, `AddArmy`, `SetCombatDirections`, `checkSetMouseDirection` | `int zero` spelling with raw widget ids and status masks; bare loop blocks; FLAGGED volatile | lever code, untouched |
| `command.cpp` | `m_winner = -1` is `COMBAT_WINNER_NONE` | the enum lives in events.h, not visible here |

### Coverage after batch 3

- Read in full: events (the `@carcass` block excepted), cmbtmgr, remote,
  command.
- Not reached from the read list: swapmgr, sacrifice_window,
  multiplayerwindow, tradpost, singleselectionwindow, town, ai_tactical,
  mapcell, hero, townmgr; advmgr, ai, ai_player, customcampaign, game,
  kb, campaignbrief; the shared sources and the header pass.

## Batch 4 (same round)

Full reads of swapmgr, sacrifice_window, multiplayerwindow, tradpost,
singleselectionwindow and town (commits efd708573, 05b9a2afe, c2533f648,
bb168db1a, 491e91de1, 480389241; details in the messages). Each touched
unit and every other includer of a changed header was rebuilt in the game
image; none of these files or headers reaches the editor images.

### Names corrected

| Header | Was | Now | Evidence |
| --- | --- | --- | --- |
| `swapmgr.h` | `kSwapRefreshLeft/Right` (0x67/0x68), "a second full-refresh id" | `kSwapSplitLeft/Right` | tsbtns.def split buttons; OnWidgetDeselect sets split mode |
| `swapmgr.h` | rollover ordinals `Text0/9/22/27`, `ArmyMove`, `Stat115..118` | `QuestLog`, `Experience`, `SpellPoints`, `Specialty`, `Split`, `PrimaryIcon0..3` | the TSwapWindow constructor's widget at each id |
| `swapmgr.h` | unused `kSwapRolloverCreatureLast = 0x96` | `kSwapLeftArtifactUnderlay0` | update_slot fills the icons created beneath the paper-doll slots |
| `tradpost.h` | `MARKET_LEFT_PANEL_ID` (5), `MARKET_RIGHT_PANEL_ID` (7), `MARKET_LEFT_COUNT/LEFT_LABEL/RIGHT_LABEL/BUY_RIGHT_LABEL/TITLE_ID` (16..20) | `MARKET_DEAL_ID`, `MARKET_MAX_ID`, `MARKET_TAB_TRADE/GIVE/BUY_ARTIFACT/SELL_ARTIFACT/SELL_CREATURE_ID` | constructors (TPMrkB/TPMrkBu6/TPMrkBu1..5); handlers return id - 16 as the EMarketWindow |
| `tradpost.h` | `EMarketWidgetCommand` 12/13/14 (13 called "activate") | removed; `widget::WIDGET_SELECT/DESELECT/RIGHT_SELECT` | duplicate domain of widget.h |
| `singleselectionwindow.h` | `SSW_FILTER_PLAYERS/HUMANS/TEAMS/VERSION/CATEGORY/DURATION_*`, `SSW_FILTER_MAP_*`, `SSW_FILTER_OPTIONS`, `SSW_RANDOM_MAPS` | `SSW_RANDOM_MAP_HUMANS/HUMAN_TEAMS/COMPUTERS/COMPUTER_TEAMS/WATER/MONSTERS_*`, `SSW_RANDOM_MAP_SIZE_*`, `SSW_RANDOM_MAP_UNDERGROUND`, `SSW_RANDOM_MAP_OPTIONS`, `SSW_SHOW_RANDOM_MAPS` | the m_randomMapOptions field each arm writes; createRandomMapOptionWidgets |
| `singleselectionwindow.cpp` | SetupAdvancedOptions' thirteen widget pointers (playerName, townButton, heroIcon, ...) | the roles of their ids (typeText, flagButton, bonusPrev, ...) | constructor; DC records only i, nextColor, strNbr |

`TTradeResourceWindow::Update` (non-exact, CUR = MAX 99.7801) changed only
by the renamed enumerators; its CUR held.

### Other adopted changes

- Widget commands, status masks and id bases by name across the six files
  (exact functions only); a second `WIDGET_CLEAR_STATUS`-as-status-mask case
  (singleselectionwindow `UpdateAllyEnemyFlags`) spelled
  `WIDGET_ACTIVE | WIDGET_DRAWN`.
- DirectPlay SDK names (dplay.h) for session flags, enumeration masks and
  the two HRESULTs in multiplayerwindow and singleselectionwindow.
- singleselectionwindow: nine TU-local redeclarations whose owner headers
  are included were removed (random/SRand twice, ShowProgressBar,
  UnloadProgressBar, WritePrefs, ShutDown, PollSound, RemoteCleanup,
  SaveValid); this also returned `CEnterNameEdit::OnKillFocus` to CUR 100
  (MAX was already 100). town: the file-local `extended_dialog` prototype.
- Comments: orphaned declaration notes, stale "@stub"/"carcass" and
  field_NN references, truncated sentences, and the selection-window
  constructor's percentage log condensed to its source facts.

### Original bugs marked (batch 4)

| Site | Bug |
| --- | --- |
| `multiplayerwindow.cpp` `GetIPAddress` | failure returns leave the socket open and WinSock started; `gethostbyname` used unchecked |
| `tradpost.cpp` `TSellArtifactWindow::ComputeTradeRatios` | backpack index ignores `g_backpackStart` (the sale and the widgets apply it): a scrolled backpack is priced from the unscrolled row |
| `singleselectionwindow.cpp` `generateRandomMap` | clamps computer teams to the human count instead of `computerPlayerCount` |

### Findings not applied (batch 4)

| Site | Finding | Reason |
| --- | --- | --- |
| `swapmgr` | `int hero` loop/parameters shadow the class `hero`; status-bar ids 0x7a/0x7b; manager id 0x100 | header formals; no names |
| `sacrifice_window` `update_all_slots` | `>= 2 ? 19 : 18` | its `MAC_ABSTRACTION_FROM` line pins the current token hash |
| `sacrifice_window` `g_deathCreature[145]` | Complete creature count has no game-wide name | rmg.h's `RMG_CREATURE_TYPE_COUNT` became Dreamcast `kNumCreatureTypes` (armygrp.h) in round 18: a lead for this extent |
| `tradpost` give/sell-creature `update` | one `int widgetOff = 6` serves as the WIDGET_CLEAR_STATUS command and as the ACTIVE\|DRAWN mask | a single local in exact code; renaming or splitting is codegen-relevant |
| `tradpost` `TSellCreatureWindow::Update` | the `resource` loop indexes army slots on its first side | retail (NUM_RESOURCES == ARMY_GROUP_SLOT_COUNT) |
| `singleselectionwindow` | `GENERAL_TEXT_SETUP_RANDOM` (523) also captions random towns and bonuses: the row is likely plain "Random" | textresource.h rename reaches every image; not measured |
| `singleselectionwindow` | `GetDisplayFace` reads the custom portrait it has just found to be -1 (GetHeroInPos reads the hero id); random-town draw uses the random-hero bitmap's size; `BeginSavedGame` repeats a two-line block; `OnNameClick` null-tests then dereferences; `OnBadVersionMsg` passes 20000 as the dialog x | retail; noted at the first site only |
| `singleselectionwindow` `SetNewPlayerSlot`, `getCommonGameContext` | bare `{ for ... }` blocks | lever-like; untouched |
| `town` | hero `m_flags & 2` (stables visit); cell flags 0x100/0x1000; the 9/14 cost-table extents | EHeroFlags header batch; no names |

### Coverage after batch 4

- Read in full this batch: swapmgr, sacrifice_window, multiplayerwindow,
  tradpost (constructor widget tables skimmed), singleselectionwindow, town.
- Not reached from the read list: ai_tactical, mapcell, hero, townmgr; then
  advmgr, game, kb (ai, ai_player, customcampaign and campaignbrief moved to
  the second lane); the shared sources; the header proposals of item 2
  (researched in notes, not applied) and the header pass.

## Batch 5 (same round)

Full reads of ai_tactical, mapcell and hero; townmgr read from the top
through the garrison dialogs (about half of the file). Every changed unit
is game-only; hero.h and text.h changed and were rebuilt in all three
images (all-units fast builds).

### Names corrected

| Header | Was | Now | Evidence |
| --- | --- | --- | --- |
| `hero.h` `EHeroScreenWidgetId` | `HERO_NAME_ID` (0x81) | `DISMISS_ID` | its deselect asks `GENERAL_TEXT_DISMISS_HERO_PROMPT`; button `hsbtns2.def`, hotkey D; the dismiss dialogReturn is this id |
| `hero.h` | `FORMATION_ID` (0x7e), `HERO_FORMATION_GROUPED` (2) | `TACTICS_ID`, `HERO_FORMATION_TACTICS` | SetupHeroView enables the button only for a hero with Battle Tactics and highlights it from `m_formation & 2` |
| `hero.h` | `WIDGET_7A_ID`/`WIDGET_7C_ID` | `FORMATION_LOOSE_ID`/`FORMATION_TIGHT_ID` | clear/set `HERO_FORMATION_TIGHT`; hotkeys L/T |
| `hero.h` | `WIDGET_80_ID`, `MIXED_ARMY_ID`, `WIDGET_7800_ID` | `QUEST_LOG_ID`, `SPLIT_ID`, `EXIT_ID` | DoQuestLog (hotkey Q); the split latch; the exit button |
| `hero.h` | `WIDGET_6B/76/8B`, `6C/70/77`, `6D/71/78` | `SPECIALTY_LABEL/ICON/TEXT_ID`, `EXPERIENCE_LABEL/TEXT/ICON_ID`, `MANA_LABEL/TEXT/ICON_ID` | what SetupHeroView writes into each and the WindowHandler arm each triplet shares |

`THeroScreenWindow::WindowHandler` (non-exact, CUR = MAX 98.3244) changed
only by these enumerator renames; its CUR held.

### Other adopted changes

- Comments: stale field_NN, DC-era global spellings and wrong roles
  (ai_tactical check_simulation's flag bits, cast_spell, teleport and
  resurrect notes; mapcell's hero, shipyard, placement and event notes;
  hero's skill-award and class-name notes); score narration removed from
  functions that are now exact (mapcell readBlackBox, readObject; hero
  initialize, canEquipArtifactInEmptySlot; townmgr mage-guild handler),
  keeping their source facts and failed probes; orphaned comments moved
  to their declarations (hero.cpp's file constants and gbInNewGameSetup,
  townmgr's townObject tables, horde, crest and build-cheat notes, and
  the text-cell slot roles, now at `cTownCommand`/`cTavernInfo` in
  text.h); a false `#pragma inline_depth(0)` claim at hero's STL pairings.
- Names: header enumerators instead of redundant file constants in hero
  (`SPELL_FIRE_WALL`, `SPELL_MAGIC_ARROW`, `SPELL_HASTE`,
  `SPELL_SCUTTLE_BOAT`, `creatureDragon`, `creatureSiegeWeapon`);
  `eSpellFirstCombatSpell`, `COMBAT_DIRECTION_COUNT`,
  `AI_ORDER_CAST_SPELL`, school bits, equipped-slot, backpack, game
  version, primary-skill, widget command/status and dialog-type names
  where the callee or array fixes the domain; `DIALOG_RETURN_OK` for the
  hero screen's exit return (was `DIALOG_RETURN_SPLIT_ACCEPT`, same value);
  townmgr's blacksmith machines by creature name.
- `sizeof` for serialized field widths (mapcell TTownEvent, saveObjectType)
  and for townmgr's z-buffer clear; `CObjectType::_getBitPos(x, 0)` for
  resolveRandomDwellings' bottom-row index.

### Original bugs marked (batch 5)

| Site | Bug |
| --- | --- |
| `hero.cpp` `hero::GetMobility` | the AI hard-difficulty movement bonus tests `m_owner < 6`, so players 6 and 7 never get it (marked "likely") |
| `townmgr.cpp` THallWindow constructor | only Castle's hall labels sit at slotX; the other eight towns place them one pixel left (cosmetic) |
| `townmgr.cpp` `type_monster_join_window` | with no occupied slot the title reads one past both army arrays (comment extended) |

### Findings not applied (batch 5)

| Site | Finding | Reason |
| --- | --- | --- |
| `hero.h`/`game.h` | `hero::m_hasCustomName`/`m_customName` and `HeroExtra::m_customName`/`m_name` are the custom BIOGRAPHY flag and text (getBiography returns them; readHeroData reads them from the h3m biography slot); `HeroExtra::m_hasCustomName`/`m_nameBuffer` are the name | rename touches customcampaign.cpp (second lane); proposal |
| `hero.cpp` (many) | `m_flags` bits: 0x20000 retreat/tavern hold, 0x400000/0x800000 luck/morale cheats, 0x1000000 infinite movement, 2 stables, and the visit bits ApplyBattleWinTemps clears | EHeroFlags header batch (item 2) |
| `hero.cpp` | `fill_n(m_backpack, 64, ...)` keeps 64 | `fill_n` deduces the enum type of `HERO_BACKPACK_CAPACITY` and VC6 rejects `--` on it |
| `hero.cpp` `GiveArtifact` | raw NormalDialog type 2/8, `m_owner < 8` beside `< NUM_PLAYERS` | FLAGGED lever, untouched |
| `hero.cpp` handle_artifact_click/handle_backpack_click | `getGameVersion() >= 2` | inlined into the non-exact WindowHandler |
| `hero.cpp` | `GiveResource`'s `gpGame->isHuman(m_owner);` and CheckLevel's `gpCurPlayer->isLocalHuman();` discard their results | retail shape |
| `mapcell.cpp` `TTimedEvent::Save/Load` | literal widths 1/2 | Load's `MAC_ABSTRACTION_FROM` pins its token hash; the pair stays symmetric |
| `mapcell.cpp` | `is_diggable` `m_flags0011 & 0x40` is `m_passable`; `get_special_terrain` `m_cellFlags & 0x1000` is `m_isTrigger` read as a word | the masked spellings are the retail shape (header note) |
| `mapcell.cpp` | treasure/black-box index packing into `m_extraInfo` is hand-coded bit arithmetic (caps 4000/400); event extra-info masks; lighthouse mine type 100 (also hero's `MineTypesOwned(owner, 100)`) | no named view or constant |
| `ai_tactical.cpp` | `m_flags & 0x200` (damage spells), `& 1`, `& 0x4000`, `& 0x70` (= the three spelldefs.h target flags) | spelldefs.h is not included; see the header proposal for `SPELL_FLAG_DAMAGE` |
| `ai_tactical.cpp` `get_disease_value` | prices resistance with `SPELL_WEAKNESS`; `get_backlash_value` copies an army it never uses | retail |
| `townmgr.cpp` SetCommandAndText | assignment inside the panorama condition; case labels inside if/else arms of the hall/castle icon cases | exact; control-flow change not attempted |

### Coverage after batch 5

- Read in full: ai_tactical, mapcell (VA_COMPGEN tail skimmed), hero
  (constructor widget table skimmed; WindowHandler comments only).
- townmgr read through `do_monster_join_dialog` (line ~4110 of 8468);
  widget-table constructors skimmed; the rest (blacksmith onwards,
  including the non-exact main, BuyBuild, SetupThievesGuild and the
  TCastleWindow lever) remains.
- Not reached: advmgr, game, kb; the shared sources; the item 2 header
  proposals; the header pass.

## Batch 6 (same round)

- townmgr read to the end (21a5ea6ca): misplaced function notes moved to
  their functions, the fort page's text-cell roles moved to `cCastleInfo`,
  gold/divide/building/version/dialog names in exact bodies. Correction to
  batch 5: the mage guild lays out thirty cells per run; its two handlers
  test only the first twenty-six.
- `HeroExtra::m_customName`/`m_name` (+0x306/+0x308) renamed
  `m_hasCustomBiography`/`m_biography`: they hold the map's custom
  biography (readHeroData, readMapHeroSetups), hero::initialize copies them
  into the hero's biography pair, and the Dreamcast HeroExtra has neither
  (DC `bCustomName`/`Name` are the real name, our `m_hasCustomName`/
  `m_nameBuffer`). `hero::m_hasCustomName`/`m_customName` (+0x3d9/+0x3da)
  are the same biography pair but keep their names with a header note:
  their uses include customcampaign's `initializeCrossoverHero` (CUR
  96.16, MAX 100), where a token change would reset MAX.
- `ARTIFACT_RECANTERS_CLOAK = 0x53` (DC `eArtifactRecantersCloak`) in
  artifact_type.h; ai_tactical uses it directly and ai_spellvalue.h's
  `g_artifactRecantersCloak` (read by philai.cpp) aliases it. ai_combat.cpp
  and spells.cpp keep their file constants (second lane).
- overview.h: four truncated member comments completed. The
  `*_SECOND_ROW_FIRST_ID` -> `*_COUNT_FIRST_ID` rename needs 74 overview.cpp
  case labels (second lane; its WindowHandler is non-exact) and is left to
  that lane.
- Not done: the EHeroFlags batch, the item 2 list (recruit, winmgr,
  smackmgr, spelldefs, hiscore, bottomviewsubwindow, armygrp, dxplay,
  spelleffect_type), campaignbrief.h bonus ids, game.cpp, the shared
  sources and the header pass.

## Batch 7 (same round)

The researched header names of batches 3 to 6, applied. Each addition
was measured by all-units fast builds of all three images; the gate is
the build's MAX report and the max-drops check (CUR of unchanged
functions is not a gate, per the brief).

### Header names

| Header | Change | Evidence |
| --- | --- | --- |
| `hero.h` | `hero::EHeroFlags` covers the whole flag word: the visit marks (`HERO_FLAG_VISITED_*`, `_EMPTY_*`, the idol, temple and fountain variants), `HERO_FLAG_FLED_TO_TAVERN`, the three cheats | the event handler that sets each bit, `ApplyBattleWinTemps`, the morale and luck descriptions, the cheat handler, `deallocate`, `PerDay`/`PerWeek`/`nextPlayer`; no native enumerator exists |
| `winmgr.h` | `DIALOG_RETURN_CLOSE = 0x7800`; `DIALOG_RETURN_SPLIT_ACCEPT` and armygrp_split.h's `TSplitDialogReturn` retire into `DIALOG_RETURN_CLOSE/CANCEL/OK` | the split dialog's names had spread as the generic OK id of four other windows |
| `recruit.h` | `ERecruitWidgetId` names every constructor id | constructor, `open`, `update`, quick view |
| `smackmgr.h` | `VIDEO_ID_PAGE_TURN_LEFT/RIGHT`, `VIDEO_ID_PROGRESS_BAR` | rows 36, 37 and 63 of `g_videoDescriptors` |
| `armygrp.h`, `spelldefs.h` | `ESpellTargetFlags`/`ESpellTraitFlags` move beside `TSpellTraits`; new `SPELL_FLAG_DAMAGE = 0x200` | most readers of `akSpellTraits` include armygrp.h only; the spell book prints damage for such a spell |
| `armygrp.h` | `g_ctaUndead/SiegeWeapon/NoMorale/Alive` removed | duplicates of `creature_flags.h`, which armygrp.h includes; the TU-local `g_ctaShooter/Flying/NoMeleePenalty/DoubleRangedValue` copies go too |
| `hiscore.h` | `CHSInputDlg::BACKGROUND_ID`, `STANDARD_CREATURE_1_ID`, `CAMPAIGN_CREATURE_1_ID` | Dreamcast enumerators for 500, 1004 and 1015 |
| `bottomviewsubwindow.h` | hero-banner ids and the resource message's two ids | the hero banner copies `TQuickHeroWindow`'s Dreamcast roster (2001..2011) |
| `campaignbrief.h` | note: Complete renumbers the bonus row after `CHOICE_3_ID`; `AddBonusIcons` uses `CHOICE_1..3_ID` | ids 229..242 hold other widgets than the Dreamcast names say, so they stay numeric |
| `dxplay.h` | `EDPlayConnectionFlags` removed | duplicate of dplobby.h's `DPLCONNECTION_CREATESESSION` |
| `armygrp.h` | `GetArmyMorale`'s `arg5` is `groupAlignments` | forwarded to `getMorale`'s parameter of that name |
| `kb.h` | `TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT` | array bound and kb.cpp's four loops |
| `overview.h` | `*_SECOND_ROW_FIRST_ID` become `*_COUNT_FIRST_ID` | `SetupDynamicStuff` creates the quantity labels there |
| `spelleffect_type.h` | `eSpellEffectAcidBreath = 81`; `eSpellEffectPoof` moves to 82 | Complete's effect table rows; the header's earlier note that an added enumerator reschedules `DoCombat` no longer holds (`DoCombat` stays 100) |

`TCombatResultsWindow`'s constructor (non-exact, CUR = MAX 99.8607)
changed only by the renamed `DIALOG_RETURN_OK` enumerator; its CUR held.

### Findings not applied (batch 7)

| Site | Finding | Reason |
| --- | --- | --- |
| `events.cpp` `DispatchEvent` | the three undead-lair masks 0x800/0x400/0x200 are `HERO_FLAG_EMPTY_DERELICT_SHIP/SEPULCHER/SHIPWRECK` | CUR 99.997 (MAX 100): comments only |
| `philai.cpp` `value_of_idol`, `value_of_move_source`, `AI_value_of_event` | hero visit bits | non-exact, or helpers inlined only into it |
| `advmgr.cpp` `SetRolloverText`, `QuickInfo` | hero visit bits (`visited = currHero->m_flags & ...`) | non-exact; second lane's file |
| `bottomviewsubwindow.cpp` `TBottomViewTown` constructor | ids 0x7d1..0x7d9 follow `TQuickTownWindow` (portrait, name, hall level, castle level, gold per day, resource bonus, garrison hero, first army) | non-exact (98.76): no enumerators added without a user |
| `campaignbrief.cpp` | ids 229..242 | the Dreamcast names do not fit (header note) |
| `game.cpp` `LoadMap` | `m_flags & 0x2000` is `SPELL_FLAG_DISABLED_BY_DEFAULT` | non-exact |
| `rmg.cpp` | `ERmgSpellTraitFlags` looked unused | tools/homm3-rmg reads every `ERmg*` enum through bindgen; it stays, now aliasing the header flag, and the three generators use it |
| `ai_combat.cpp`, `spells.cpp` | `g_artifactRecantersCloak` file constants | not part of this batch; `ARTIFACT_RECANTERS_CLOAK` exists |
| `swapmgr.h`, `townmgr.h` | `kSwapTradeRequestDone`, class-scoped `EXIT_BUTTON_ID`/`CANCEL_BUTTON_ID` (0x7800) | window-local names of the same id; left |
| editors | five literal `m_flags & 0x2000` spell tests | editors lane; `SPELL_FLAG_DISABLED_BY_DEFAULT` is now visible through armygrp.h |

### Validation and coverage after batch 7

- All-units fast builds of game, h3maped and h3ccmped after the last
  source edit: no per-function MAX change; max-drops 0 in each (4757,
  6212, 1596 exact). Cleanliness board unchanged (C-style 0,
  reinterpret 24, casts to enum 32, .cpp-local enums 48).
- CUR movements seen on unchanged source (not a gate): rmg
  `type_quest_creature_def::generate` 99.73 and
  `CEnterNameEdit::OnKeyPress`/`OnKillFocus` 99.89/99.87, all MAX 100;
  `game::TransmitSaveGame` is back at 100.
- Still to do in this lane: the game.cpp read (lines 1..330 were read
  for leads only), the shared sources (resourcemanager, herodefs,
  artifact, objecttype), rmg* and victor*, and the header pass.

