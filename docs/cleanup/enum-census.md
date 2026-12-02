# Enum census and reuse ledger

`homm3 enums` (`scripts/homm3/analysis/enum_census.py`) is HoMM3's
counterpart of `homm2 verify enum-reuse`. It lists every `enum` block of
`src/` and `include/`, where its members are used, which blocks look like
copies of one another and which Dreamcast CodeView enum each corresponds
to. `config/reviews/enum-reuse.tsv` holds one decision per block. Equal
values are leads, never proof: two blocks are one domain only when their
producers and consumers are the same quantity.

The module's docstring is the reference for the scan, the reports under
ignored `build/gen/enums/` and the ledger check. In short:

- A block's key is `file:Scope::Name`; an anonymous block is keyed by its
  first member.
- Use contexts are lexical (`switch:`, `cmp:`, `store:`, `mask:`, `arg:f#N`,
  `return:`, `index:`), named by the last identifier of the other operand.
  They do not resolve types: `m_flags` or `m_codeY` stand for every
  variable of that name. A context fed by more than six blocks is treated
  as a transport and does not pair blocks.
- `homm3 enums --resolve [--jobs N]` (`enum_contexts.py`) replaces those
  names by declarations: it parses every unit of the three images with
  libclang and records, for each enumerator, class- or file-scope integral
  constant and integer literal, the field, global, parameter, return value
  or array index domain it meets and how (`switch`, `cmp`, `limit`,
  `store`, `mask`, `arg`, `return`, `index`, `bound`, `extent`, `init`,
  `arith`). The facts are cached per unit in `build/gen/enums/resolved/`;
  with them present the context reports are built from declarations,
  `enum_const_copies.tsv` names the declarations a constant shares with a
  block holding its value, `enum_literals.tsv` lists literals that meet a
  block's declaration with a member's value, and
  `homm3 enums --context TEXT` prints every block, constant and literal
  meeting a declaration. The census warns when sources changed since the
  facts were parsed. The module's docstring defines the roles and what a
  local variable, a loop counter and a library function count as.
- A duplicate cluster joins blocks with an identical member set, blocks
  that share at least half of the smaller one's (value, role name)
  members, and blocks whose initializers alias at least half of each
  other. Ordinal placeholder names (`FOO_3 = 3`) and lone counts
  (`kNumStrings = 5` per struct) never join blocks.
- `homm3 enums --rewrite "KEY OLD=NEW ..."` (`enum_rewrite.py`) replaces one
  block's members at the references the census attributes to that block,
  qualifier included, and lists unattributed ones without touching them.
  `--blocked STATUS.json` (from `homm3 [--image K] status functions --json`
  after a fresh build) leaves alone the references in functions whose CUR is
  below their banked MAX: a changed token there would bank the lower score.
  Rewrite first, then remove the declaration. `homm3 enums --decide FILE`
  sets ledger rows from a decisions file and lowers the ceiling.
- The ledger check fails on a block without a row, a decided row whose
  members changed, a `reuse` row whose mapping is wrong, and on more
  pending rows than the `#pending-ceiling` line allows. It is not part of
  `homm3 build` or `homm3 land`.

## First census (2026-12-02)

| Quantity | Count |
| --- | --- |
| Enum blocks | 845 (7,006 members) |
| In game or shared headers / game `.cpp` / map editor / campaign editor | 402 / 49 / 334 / 60 |
| Anonymous / class-nested | 435 / 473 |
| Single-member blocks | 392, of which 175 counts or limits and 136 MFC `IDD` ids |
| Widget or control id sets (half or more members end in `ID`) | 52 (1,005 members) |
| Blocks no code refers to | 131 |
| Placeholder members whose name is their number | 148 in 30 blocks |
| Member references classified / left ambiguous | 32,331 / 677 |
| Duplicate clusters (strong links only) | 28, holding 61 blocks |
| Groups of blocks with identical member sets | 27 (108 blocks, mostly per-struct counts) |
| Role pairs (two or more shared value-and-role members) | 344: 32 game-game, 220 inside the map editor, 80 map editor to campaign editor |
| Pairs feeding one non-transport context | 544 |
| Contexts fed by two or more blocks / transports | 332 / 50 |
| Integral consts and `#define`s that copy an enumerator | 49 |
| Dreamcast enums / with a block carrying their members by name | 160 / 92 (a class-nested Dreamcast enum matches only blocks of that class) |

The strong clusters are small because most duplication here is not a
second copy of a whole enum. It is one window's or one file's own enum for
values that another domain already owns, which shows up as context pairs
and const copies rather than as identical lists. The 68 Dreamcast enums
with no block under their spellings (for example `TArtifact`, `THeroClass`,
`TRace`, `EResourceType`, several windows' `EWidgetIDs`) are the other
large item: the tree names those values differently from the original.

## Ledger

`config/reviews/enum-reuse.tsv` started with every block `pending` and a
ceiling of 845. Decisions and their evidence are also summarised in
[Enums and constants](enums-constants.md); decisions recorded there stand.
A `pending` row may carry a reason: the reuse is decided but its source
change is blocked (a use inside a function below 100, a header that the
user does not include) or the lead still needs reading.

### Phase 2, batch 1 (2026-12-02)

Ledger after the batch: 831 pending, 7 retain, 6 canonical, 1 reuse.

| Cluster | Decision | Evidence |
| --- | --- | --- |
| `CNetPlayerHandler::MAX_PLAYERS` / `EPlayerCount::NUM_PLAYERS` | merged | the class constant was initialised from `NUM_PLAYERS` and bounds the per-seat arrays; 32 uses take `NUM_PLAYERS` |
| `CHotSeatMan::MAX_PLAYERS` | pending, reuse decided | same eight seats; `remote.h` does not reach `game.h` |
| townmgr `EXIT/CANCEL/BUY_BUTTON_ID` (seven blocks) | pending, reuse of `DIALOG_RETURN_CLOSE/CANCEL/OK` decided | `m_dialogReturn = TTownScreenWindow::EXIT_BUTTON_ID` and `m_dialogReturn == TBuyBuildWindow::BUY_BUTTON_ID`: the button id is the reply. Three blocks are blocked by `townManager::main` and `buyBuild` (below 100); the other four wait for one batch |
| `EMapSize` / `EMapDimension` | pending, reuse decided | both case the map header's size field; `EMapSize`'s only uses are in the non-exact `TCampaignBrief::select` |
| `ECampaignStartOptionType` / editor `TScenarioOptionsType` | pending | one h3c field; the game's uses are in the non-exact `ScenarioStruct::read` |
| `ScholarAwards` / editor `TScholar::TRewardType` | retain | Dreamcast-proven game enum; the editor declares the same h3m field in its own spelling |
| `DIALOG_CLOSE_KEY`, `DIALOG_ACCEPT_KEY` (three windows) | pending, reuse of `EKeyCodes` decided | compared with `m_codeX` of `MESSAGE_KEY_DOWN`; the three sources do not reach `inputmgr.h` |
| per-window `NWIDGETS` | retain | Dreamcast-proven class constants; equal counts are each window's own |
| `ERmgSpellTraitFlags` / `ESpellTraitFlags` | retain the alias | `tools/homm3-rmg` imports the `ERmg*` enums |
| `EGameVersion`, `TCampaignVersion` | retain | recorded in enums-constants.md: different file fields |
| `ETileDirection` / `EMapDirection`, `EMagicTerrain` / `TMagicTerrain` | pending | leads written in the ledger; not decided |

### Phase 2, batch 2 (2026-12-02)

Ledger after the batch: 800 pending, 15 retain, 13 canonical, 20 reuse; 828
blocks (845 at the first census); 20 strong clusters holding 41 blocks (28
holding 61). The board's "casts to enum types" is 31, one below its floor.

What blocks a rename is a function whose CUR is below its banked MAX, not
a function below 100: a value-preserving rename leaves CUR where it is and
MAX is re-banked at the same number. Batch 1's held-back merges went in
under that rule.

| Cluster | Decision | Evidence |
| --- | --- | --- |
| townmgr `EXIT/CANCEL/BUY/OK_BUTTON_ID` (seven blocks, three members of larger sets) | merged into `EDialogReturnType` | `m_dialogReturn` is stored from and tested against them; 45 references. The garrison's and tavern's cancel was 0x7800 (`DIALOG_RETURN_CLOSE`), the blacksmith's, shipyard's and build dialog's 0x7801 (`DIALOG_RETURN_CANCEL`) |
| `EMapSize` | merged into `EMapDimension` | both switch `NewSMapHeader::m_size` for the size icon's frame |
| `ECampaignStartOptionType` / editor `TScenarioOptionsType` | one declaration in `campaignmap.h`, editor spelling | one h3c byte, read by both programs; neither spelling is native (no Loki campaign code, no RTTI for an enum); the editor's follows its RTTI-proven option classes |
| `TMagicTerrain` | merged into `EMagicTerrain` | `type_AI_combat_data::m_magicTerrain` was stored from both; `hero::getSpecialTerrain` returned either |
| `type_cell_adjuster`'s `MOBILE_HERO_CELL_X/Y` | merged into `advManager::EHeroViewTile` | both test a view cell against the hero's centre tile (9, 8) |
| `hero::kFacing*` | merged into `EMapDirection`, which moved to `struct.h` | `hero::m_facing` is stored from `m_cursorDirection` and from `startCursor`'s direction, which is switched over `MAP_DIRECTION_*` |
| `ETileDirection` / `EMapDirection` | retain apart | same compass order, two tables (`akAdjOffset`, `g_normalDirTable`), no value passes between the Tile.cpp family and the path finder |
| `DIALOG_CLOSE_KEY`, `DIALOG_ACCEPT_KEY` (three windows) | merged into `EKeyCodes` | cases on `m_codeX` of `MESSAGE_KEY_DOWN`; the three window headers include `inputmgr.h` |
| `advManager::ECursorTypeState` | merged into `TAdventureObjectType` | `m_cursorType` is `BOAT` or `HERO` by `HERO_FLAG_IN_BOAT` (lane B's finding) |
| `EVideoGameState`, `ESingleSelectionGameContext` | one `EGameContext` in `videogamestate.h` | one global, `g_videoGameState`, compared against both; rows named from the feature masks (lane B's finding) |
| `g_artifactRecantersCloak` (three file constants) | merged into `ARTIFACT_RECANTERS_CLOAK` | all four are the argument of `isWieldingArtifact` for the level-3 spell ban |
| file constants `g_mapFormatSod/Roe/Ab` (newgame), `g_aiDayOfWeekSunday` (ai_player), `g_heroXeron` (hero), `g_mapHeaderPlayerCount` (game), `g_gamePlayerCount` (kb) | merged into `EMapFormatVersion`, `DAY_OF_WEEK_SUNDAY`, `heroIdXeron`, `NUM_PLAYERS` | each compared the field its enum owns: `m_mapHeader.m_version`, `game::m_day`, `hero::m_id`, the per-seat loops |
| `ERmgMapVersion` / `EGameVersion` | retain apart | the map editor converts with an identity switch in two places; the lobby's request version now spells `RMG_MAP_*` without a cast |
| `ECampaignSets` / `EGameVersion` | retain apart | a page index passed as a literal; the set window's own ids run the other way |
| `EFacing`, `ELastAliveSide`, `ECombatWinner`, `ESwapSelectSide` | retain apart | a stack's orientation, `1 - winner`, the combat verdict, the trade screen's source hero |
| `EFileError` / `ERandomMapResult` | retain apart | two readers' results; only ok and open-failed coincide |
| `CHotSeatMan::MAX_PLAYERS` | pending | `remote.h` does not reach `game.h`; five of its includers do not either |
| editor-internal clusters | pending or untouched | per-class aliases already initialised from their owner (`IDD`, `_s_kNumCreatureStacks`, `s_kNumNumTeamsRadios`) need no merge; the map name limits and the two artifact dialogs' slot constants are leads |

Open after the batch, in the order they pay:

- Type-resolved contexts (libclang declaration identities) for the context
  pairs; until then `m_flags` or `m_codeY` of one class stands for every
  variable of that name.
- `ESpellValueClass` (ai_spellvalue.h) and ai_combat.cpp's six
  `g_aiSpell*` masks are bits of `TSpellTraits::m_flags`, the field
  armygrp.h's `ESpellTraitFlags` owns; ai_combat.cpp does not reach
  ai_spellvalue.h, so the merge belongs at armygrp.h.
- Known hole in the cleanliness board: `H3_ENUM_DECODE(E, value)` expands
  to `(E)(value)` under VC6 and is used at 51 sites (mapcell.cpp 16,
  ai_player 13, rmg 7, mapcell.h 5, philai 4, spells 2, and one each in
  ai_combat, findpath, game and singleselectionwindow). The board's "casts
  to enum types" ratchet counts `static_cast<E>` only, so its 31
  understates the casts into enum types by those 51. The board is not
  changed in this lane.
- The remaining file constants of `enum_const_copies.tsv`
  (`g_lossCampaign*`, `g_campaignOrdinal18`, `g_productionArtifact*`,
  `g_artifactWizardsWellId`, the general-text rows in game.cpp).
- `g_videoGameState` and `m_commonGameVersion` are named after other things
  than the `EGameContext` they hold; the global carries a `DATA` claim.
- 68 Dreamcast enums without a block under their spellings; the widget-id
  families and placeholder members; the blocks no code refers to.

## Resolved contexts (2026-12-02)

| Quantity | Lexical names | Declarations |
| --- | --- | --- |
| Pairs of blocks feeding one context | 544 | 266 |
| Contexts fed by two or more blocks | 332 | 208 |
| Transports (more than six blocks) | 50 | 15 |
| Constants sharing a declaration with a block that holds their value | (49 by name) | 117 |
| Literal sites meeting a block's declaration with a member's value | not measured | 14,594 |

387 units parse in about a minute with six jobs. clang reports 383 errors
in 20 units (VC6 for-scope leaks, an ambiguous `min`, inline assembly; 144
of them in `rmg.cpp`); such a statement contributes nothing, the rest of
the unit does. The lexical scan skipped enumerators inside a `switch`
condition (`switch (flags & CLASS_MASK)`); that is repaired, and the
rewriter now sees them.

Decided from the declaration pairs without a source change:

| Pair | Decision | Evidence |
| --- | --- | --- |
| `EGameResourceCount` / `EGameResource` | retain the count beside the canonical Dreamcast enum | `NUM_RESOURCES` is the extent and loop bound of the 22 arrays the resource columns index; the complete Dreamcast `EGameResource` has no count member |
| `creature_seqid`, `hero_seqid`, `CombatHeroSequence` | three canonical vocabularies, kept apart | `CSprite::GetSequenceName` and `GetSequenceID` switch on the sprite's resource type first; the shared `num` parameter is generic. The combat-hero strings are `chs_*`: a respelling candidate |

Families the declaration reports show next (the first three are prepared
as patches by the seventh worker, not verified by all-units builds; see
`build/cleanup-game/notes-w7.txt` in that worktree):

- `ESpellValueClass`, `ESpellTargetFlags` and ai_combat's `g_aiSpell*`
  all meet `TSpellTraits::m_flags`: one `ESpellTraitFlags`.
- `EAdvmgrRetailObjectType` is the upper range of `TAdventureObjectType`
  (15 shared declarations, interleaved values).
- `army::EArmyCreatureId` copies 24 `TCreatureType` ids
  (`army::m_creatureType`, `akCreatureTypeTraits[]`).
- `SCampaign::m_currentCampaign` is fed by `ECampaignOrdinal`,
  `EGameCampaignOrdinal`, two hero.h enums, `SCampaign`'s own and 31 file
  constants; `m_currentMap` by `EGameScenarioOrdinal` and 22 constants.
- game.cpp's `g_productionArtifact*` and `g_artifactWizardsWellId` name
  artifact ids `TArtifact` lacks (43 of 144; Dreamcast names 0..126,
  NH3API the rest).
- `TOWN_BUILDING_SLOTS` is a second name of `MAX_BUILDING_TYPE` (two of
  its seven uses sit in `initializeGameData`, below its MAX).

### Phase 2, batch 3 (2026-12-02)

Each family was rewritten, then verified by one all-units fast build in
every image that compiles the changed headers (no per-function MAX
change, max-drops 0), and committed with its ledger rows.

| Family | Decision | Evidence |
| --- | --- | --- |
| `ESpellTargetFlags`, `ESpellValueClass`, ai_combat's `g_aiSpell*` | merged into `ESpellTraitFlags` (armygrp.h) | all mask or switch `TSpellTraits::m_flags`; the AI class bits are `SPELL_FLAG_AI_*`, isMindSpell's 0x400 is `SPELL_FLAG_MIND`. Open: `SPELL_TARGET_MARK_AREA` (0x280) contains `SPELL_FLAG_DAMAGE` (0x200) |
| `EAdvmgrRetailObjectType` | merged into `TAdventureObjectType` | 15 shared declarations (`NewmapCell::m_type`, the object records' type, `akAdvObjectTypeTraits[]`, the editor's tables); the two value ranges interleave. `retailobjecttype.h` is now only an include of `adventureobjecttype.h` |
| `army::EArmyCreatureId` | merged into `TCreatureType` | `army::m_creatureType`, `akCreatureTypeTraits[]`, `getArmyName`; each value is the `TCreatureType` member of the same name |
| `TOWN_TYPE_COUNT`, `TOWN_BUILDING_SLOTS` | second names of `kNumTownTypes` and `MAX_BUILDING_TYPE` | the extents and bounds of the same per-town-type and per-building arrays; `TOWN_TYPE_COUNT` stays as an alias for `tools/homm3-rmg-data`'s export; `THeroClassTraits::m_foundInTownType` takes `kNumTownTypes` |
| hero.cpp's `g_keyCode*Shift` | merged into `EKeyCodes` | `message::m_codeX` of a key message |
| game.cpp's general-text rows | merged into `EGeneralTextIndex` | `g_generalText->GetText`'s index; 431 was a copy, 10, 209, 213, 264, 265 new rows |
| `TArtifact` | completed (43 ids), canonical | game.cpp's `g_productionArtifact*` and `g_artifactWizardsWellId` retire; artifact.cpp's combination and disabled tables spell names |
| campaign ordinals | one `ECampaignOrdinal` in customcampaign.h | `SCampaign::m_currentCampaign` is the index of `g_campaignFileNames`; 20 is the custom campaign, 21 none. Five enums and the number-named constants retire; role-named constants take the enumerator; kb.cpp's three stay at their uses in `oldmain` (CUR below MAX) |

Ledger after the batch: 783 pending, 17 retain, 23 canonical, 26 reuse. Not reached in this batch, in order: the hero-id family (hero
45's three names and literal; `HeroId` against the Dreamcast `THeroID` the
editors hold, a mangled-name change), lane B's remaining batch 12 to 14
proposals (the condition-type sentinel, `NUM_CREATURE_MONTH_CREATURES`,
`MonsterInfo::m_unused27`, the month-name roll bound, the
`EKeyCodes` hotkey letters, the unnamed spell-trait bits, the
`TBottomViewTown` widget ids, the viewport and path-limit constants, the
RMG leftovers), the widget-id families and placeholders, the unused
blocks, and the list of Dreamcast enums still spelled differently.
