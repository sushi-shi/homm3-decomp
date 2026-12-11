# Header pass (lane D, round 2)

A reviewer's read of the top-level headers `include/*.h`, after every `.cpp`
had been read by the earlier lanes. Scope: comments, parameter and member
names, duplicate or dead declarations, and plain layout defects. Enums and
named constants belong to lane A; global names, `extern` lines, `#include`
lines and definition positions to lane C.

## Method

- Central headers read in full: `game.h`, `hero.h`, `advmgr.h`, `kb.h`.
- Read by stale-marker triage plus the surrounding context (the patterns
  below, then each hit in context): `armygrp.h`, `army.h`, `mapcell.h`,
  `town.h`, `townmgr.h`, `cmbtmgr.h`, `winmgr.h`, `window.h`, `widget.h`,
  `button.h`, `textresource.h`, `ai_tactical.h`, `netmsg.h`, `events.h`,
  `quest.h`, `textntry.h`, `soundmgr.h`, `herospec.h`,
  `singleselectionwindow.h`.
- Stale markers: include-set "gate"/"GATED" notes (no header is gated any
  more), "not reconstructed"/"not claimed"/"DECLARED only"/"owner TU
  unlocated" notes on symbols that now have definitions, dated
  "sliced/retyped/NAMED 2026-..." narration, "ordinal placeholder" claims
  on members that carry role or Dreamcast names, and comments that still
  name members by their old `field_XX`/`pad_XX` placeholders.
- Every comment edit is checked with `tokdiff.py` (token stream identical).
  No source in the tree uses `__LINE__`, so a token-identical edit cannot
  change object code; the all-units builds confirm it.

## Second worker (2026-12-02)

- Read in full (every line): the 79 headers of 45 lines or fewer that
  were not reached (videogamestate, magicterrain, ownership, ai, ...,
  dxplay_records; the list is in the hand-back), plus hero.h's class body
  again for the pilot.
- Comment-block review (every comment with the code line after it, not
  every declaration): slider, gzinflatebuf, textwdgt, viewwrld,
  combatwindow, creaturetype, kbwin, creature_bank, prefs, pcx, lodfile,
  retailobjecttype, message, puzzlewindow, resourceptr, misc, rmg_request,
  resourcemanager_archive, terrainplacement, philai, castle, bitmap24,
  binkmanager, resourcedisplay, bitset_iterator, forcefeedback, timer,
  mainmenu, exceptions, customcampaignwindow, campaign, towngatewindow,
  textscroller, autoarrayptr, message_record, subwindow, quicktownwindow,
  levelupwindow, quickherowindow, gametypewindow, campaignmap, objnames,
  dxplay_com, dialogbox, armygrp_split, scenarioinfo,
  resourcemanager_sprite_headers, questlogwindow, UniqueSet,
  campaignmusic, adventureoptionswindow, strip, codewarrior_prefix,
  seerhuttext, packed_bits, combatresultswindow, university_window,
  herotraits, resrce, border, combatoptionswindow, includes,
  spelleffect_type, resourcemanager, winfile, overview, inputmgr,
  campaignwindow.
- Pattern triage over every header: stale markers (stale.sh), ownership
  phrases (no DATA / declaration only / owner unlocated), truncated
  comments (a comment opening mid-sentence right after code: nine found,
  most left by an earlier sweep that dropped "Before normalization: X."
  first lines), '--- globals ---' markers over functions.
- Not reached beyond triage: viewarmywindow, victor, text, customcampaign_
  legacy, Point, abstractfile, victorylossconditions, bottomviewsubwindow,
  array, hiscore, va, combatcontrolsubwindow, artifact, hillfortwindow,
  smackmgr (read), spellbookwindow, multiplayerwindow, singleselection
  popups, recruit, seerhut, remotedlg, struct, rmg_terrain, objecttype,
  ai_combat, swapmgr, cspriteframe, event_record, domains, lineplacement,
  findpath, sacrifice_window, csprite, campaignbrief, customcampaign,
  dxplay, rmg, platform, systemoptionswindow (triage hits only).
- Member pass (tree-wide): data members take their exact Dreamcast
  CodeView spellings, one pure commit per class; the census
  docs/reference/original-member-names.tsv marks each renamed row.
  Batch 1: hero (65 members), message (7), advManager (44); batch 2:
  heroWindow (14), widget (14), combatManager (61); batch 3: army (60),
  game (26), type_point (3), town (20), playerData (21), heroWindowManager
  (10), townManager (24), after playerData::isHuman became IsHuman (DC);
  batch 4: 18 classes (TSingleSelectionWindow ... TSubWindow, 263 members).
  Parameters
  and locals the new spellings would shadow are renamed (the Dreamcast
  spelling where one exists, e.g. getLevel's iExperience); a parameter
  or local whose spelling Dreamcast proves is kept when the function never
  uses the member. The static combatManager::sElevationOverlay (a
  compared DATA symbol) is its own commit with its config/retail rows.

## Adopted

Comment-only commits (token streams unchanged), one or two headers each:

- Old placeholder member names in comments replaced by the current members
  (`game::m_day`, `hero::m_mapIdentifier`, `town::m_builtThisTurn`,
  `combatManager::m_nextAction`/`m_nextActionExtra`/`m_nextActionGridIndex`,
  `m_magicTerrain`, `m_moatOn`, `m_debugNoSpellLimit`, `m_artifactCast`,
  `m_spellsCast`, `m_sideRetreated`, `m_winner`, `army::m_onNativeTerrain`,
  `heroWindow::m_sleepCount`, `widget` `sleepCount@0x2c`,
  `button::m_highlightedFrame`, `heroWindowManager::m_bmpFizzleSource`,
  `textEntryWidget::m_type`/`m_attributes`/`m_cursorFlashOn`,
  `sample::memSample.memCindex`, `advManager::m_lastTerrain`,
  `type_quest` limit, `type_spell_choice::m_secondTargetHex`,
  `type_AI_spellcaster::m_winLikely`, `game::m_gameVersion`).
- Comments displaced from the declaration they describe put back
  (game.h's extern block, advmgr.h's extern block, the hero-screen globals,
  `hero` method notes, `cmbtmgr.h` per-side pairs and globals, `kb.h`
  MemError/giTotalHighMem, `army.h` yModify/iDrawPriority).
- Wrong facts corrected: `kb.h`'s font-run cell order; "no DC layout exists
  for combatManager"; "the 0x4d9b30 prompt" attached to HeroScreenUpdate.
- Orphans removed: comments whose declaration moved to another header
  (colour names, direction table, CheckLevel names, ARRAYTXT runs) and two
  trailing lists of Dreamcast source-line markers in `armygrp.h`/`army.h`
  already carried by the definitions.
- Truncated comments completed (`SetupAdjacentMons`, `OnSameTeam`,
  `VisitedArena`, the mine padding byte, the MonPix note).
- Editor follow-ups: `SPELL_FLAG_DISABLED_BY_DEFAULT` replaces `0x2000` at
  five sites in four map-editor dialogs; `CampaignEditor.cpp`'s local
  declaration of `InitializeCampaignMovieTraitsTable` removed
  (campaignmovie.h is in its closure).

- Rename (pure, one commit): `hero::m_hasCustomName`/`m_customName` ->
  `m_hasCustomBiography`/`m_biography`; the pair holds the biography and
  now shares HeroExtra's names. Accepted MAX reset under the rename rule:
  `TCampaignBrief::ScenarioStruct::initializeCrossoverHero` 100 -> 96.16
  (CUR was already 96.16; HIST keeps the peak).

## Retained

- `src/Editor/MapEditor.cpp`'s and `src/CampaignEditor/CampaignEditor.cpp`'s
  local `InitializeCreatureTypeTraitsTable` declarations: creaturetype.h is
  not in either file's include closure (removing them fails to compile). `InitializeArtifactTraitsTable` has no
  header declaration at all.
- Failed-probe and include-set measurements (recruitUnit::Update 90.84 ->
  88.24, command.obj's GetCommand, `char pad_34[4]`) are kept as evidence.
- Honest placeholders with no reader: `THeroScreenWindow::m_field64`,
  `THallWindow::m_field60`, `TBlacksmithWindow::m_field68` (constructor
  clear only), `SBolt::m_field1c` (no use), `MonsterInfo::m_unused27`
  (the cleared bit gap).

## Rejected probes

None with a score effect: every adopted change is token-identical or a
named constant/declaration change verified by the builds.

## Proposals for other lanes

See the hand-back report of this round; the running list is in the
worktree's ignored `build/headers/notes.md`.

## What remains

- The remaining ~200 headers have not been read; the stale-marker triage
  over all of `include/*.h` lists the next candidates (`textresource.h`,
  `ai_tactical.h`, `netmsg.h`, `singleselectionwindow.h`, `quest.h`,
  `events.h`, `textntry.h`, `soundmgr.h`, `herospec.h`, `mousemgr.h`,
  `hexcell.h`, `tradpost.h`, `rmg.h`, `remote.h`, `font.h`, ...).
- Member renames to Dreamcast spellings: batches 1-4 (hero, message,
  advManager, heroWindow, widget, combatManager, army, game, type_point,
  town, playerData, heroWindowManager, townManager) done; the remaining candidate rows of the census (1165
  members in 159 classes before batch 1) are listed in docs/reference/original-member-names.tsv (25,479
  uses in 147 files, 36 members with a collision to resolve first). The
  automatic pairing covers only same-name-modulo-normalization members and
  the 39 documented notes; 555 Dreamcast members have no normalized
  counterpart and need offset alignment class by class.
- After the rebase onto main: header notes that name another .cpp as the
  owner of a global now in src/Game/global.cpp (game.h, kb.h, town.h,
  wingraph.h; list in build/headers/notes.md).
