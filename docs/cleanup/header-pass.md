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

## Adopted

Comment-only commits (token streams unchanged), one or two headers each:

- Old placeholder member names in comments replaced by the current members
  (`game::m_day`, `hero::m_order`, `town::m_builtThisTurn`,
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
  memError/g_totalHighMem, `army.h` yModify/iDrawPriority).
- Wrong facts corrected: `kb.h`'s font-run cell order; "no DC layout exists
  for combatManager"; "the 0x4d9b30 prompt" attached to heroScreenUpdate.
- Orphans removed: comments whose declaration moved to another header
  (colour names, direction table, CheckLevel names, ARRAYTXT runs) and two
  trailing lists of Dreamcast source-line markers in `armygrp.h`/`army.h`
  already carried by the definitions.
- Truncated comments completed (`SetupAdjacentMons`, `OnSameTeam`,
  `VisitedArena`, the mine padding byte, the MonPix note).
- Editor follow-ups: `SPELL_FLAG_DISABLED_BY_DEFAULT` replaces `0x2000` at
  five sites in four map-editor dialogs; `CampaignEditor.cpp`'s local
  declaration of `initializeCampaignMovieTraitsTable` removed
  (campaignmovie.h is in its closure).

- Rename (pure, one commit): `hero::m_hasCustomName`/`m_customName` ->
  `m_hasCustomBiography`/`m_biography`; the pair holds the biography and
  now shares HeroExtra's names. Accepted MAX reset under the rename rule:
  `TCampaignBrief::ScenarioStruct::initializeCrossoverHero` 100 -> 96.16
  (CUR was already 96.16; HIST keeps the peak).

## Retained

- `src/editor/MapEditor.cpp`'s and `src/campaign_editor/CampaignEditor.cpp`'s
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
- Member renames of normalized Dreamcast spellings (the "Before
  normalization (Dreamcast): X" notes, 49 sites) are a policy decision for
  the coordinator; none was renamed here.
