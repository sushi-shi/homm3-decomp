# Enum census and reuse ledger

`homm3 enums` (`scripts/homm3/analysis/enum_census.py`) is HoMM3's
counterpart of `homm2 verify enum-reuse`. It covers the enumerations in
`src/`, `include/` and the reconstructed library in `vendor/victor-4.11/`.
It lists their uses, possible duplicates and Dreamcast CodeView counterparts. `config/reviews/enum-reuse.tsv` holds one decision per block. Equal
values are leads, never proof: two blocks are one domain only when their
producers and consumers are the same quantity.

## Find names and literals by integer value

Refresh the game and both editor profiles once, then query the same facts
for any integer. The value report supplements the block census. It leaves
the sources and review ledger alone.

```sh
homm3 enums --resolve --by-value --summary
homm3 enums --duplicates --summary
homm3 enums --value 5
homm3 enums --cross-file --value 5
homm3 enums --cross-file --summary
homm3 enums --min-files 5 --mixed
homm3 enums --value 2 --value -1
homm3 enums --value 0x800 --json
```

`--by-value` groups enum members, integral constants (including locals)
and integer object macros. `--duplicates` selects values named in more
than one domain. Each enum is a domain. Constants and macros are grouped
by file, scope and kind. Two aliases inside one enum count once.
`--value` and `--duplicates` imply `--by-value` and can be combined.
For a selected integer, the text output lists every resolved reference
under its declaration, starting with the names used in the most files.
It then shows the bare tokens, including those in definitions and those
with no known name. Each site has a path, line, byte column and source
line. A final list gives the first site on each side of a collision.

Use `--cross-file` to start with shared code. It groups one integer at a
time by image and destination, such as a particular field or function
argument. A group must span at least two source files and contain a
literal or names from different domains. This includes repeated raw
arguments even when nobody has named the value yet. A header included
by forty units counts as one file. General-purpose arguments marked
`transport` come last. Within each section, the most files come first.

To find a name that some callers already use and others could adopt, run
`homm3 enums --min-files 5 --mixed`. This selects destinations where at
least five files use the same integer, with at least one named use and
one bare literal among them. Add `--value 5` to look at the integer five.
Either filter implies `--cross-file`. The minimum file count is two.

The filters affect stdout. Each run writes the full reports under
`build/gen/enums/`.

- `constant_values.tsv` gives each name's value, declaration, units and
  use contexts, file count and reference count. A header may have
  different values in different builds.
  `inventory-only` marks a lexical value without a resolved declaration,
  for example in inactive code. Such entries contribute no use sites.
- `enum_value_collisions.tsv` shows where different domains supply the
  same value to the same declaration in one image (`shared_named`), or
  where a bare literal meets a name with that value (`shared_literal`).
  Check the listed references and literals together. The `transport` flag
  marks a context fed by more than six domains, such as a general dialog
  argument. A field used with one member of an enum gives no evidence
  here for any other member.
- `constant_sites.tsv` lists individual occurrences. A named use joins
  to its declaration. Its roles can include an enum initializer (`alias`)
  or a use in arithmetic. A macro argument points to its own token.
  For example, `MAKEINTRESOURCE(MENU_COMBAT)` records the column of
  `MENU_COMBAT`. A token from the macro body points to the invocation.
  An object macro gets the value of its whole integer expression.
  For instance, `#define BIT (1 << 2)` contributes 4. A constructor
  such as `Point(-1, -1, -1)` supplies no integer value for the macro.
  Bare tokens come from the source, including inactive code and numbers
  already reviewed in `literals.tsv`. An empty roles column means there is
  no resolved context for that token.
- `constant_cross_file.tsv` contains the ranked groups and their locations.
  An array declared as `slots[7]` in a header can meet a loop bounded
  by `SLOT_COUNT` in a source file when the loop indexes `slots`.
  The report shows the declaration as `extent` and the loop as `bound`.
  Each subscript has its own key. In `Armies[side][slot]`, the side
  belongs to `Armies[]` and the slot to `Armies[][]`. A zero in the
  second subscript selects the first stack on either side. The report
  also follows a row pointer assigned from `Armies[side]` or
  `&Armies[side][0]`. Review pointer arithmetic and custom indexing
  operators separately.
- `constant_values.json` groups `members` and their `references`, `literals`
  and `collisions` by integer. Use `--value 5 --json` to extract just one
  group or `--cross-file --value 5 --json` for the ranked destinations.

A matching number can still have different meanings. An argument for a
lower bound may receive a resource ID in one call and a day of the week
in another. Check the producer and consumer before adopting a name.
The raw scan skips strings, comments and matching annotations. It
recognizes signed literals and preserves the spelling of the digits,
including hex, octal and suffixes. It does not evaluate expressions.
Clang resolves named uses in the active code of the selected profiles.
Only resolved contexts contribute to the comparison. The map refuses
stale or missing unit facts. Clang errors mark a partial report and give
a nonzero exit status.

Repeated lookups reuse the reports when the source files, unit facts,
analysis code and report contents still match. Use `--no-cache` to
rebuild the reports from the saved facts. Use `--resolve` after changing
the source to refresh the affected units.

## Review enum blocks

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

## Native declarations recovered with the shared resource headers

Dreamcast gives the first secondary skill and bank aliases, the original
eight-town creature boundary, the thunderbolt spell, the sprite sequence
count and the two palette sizes. It also names the shadow offsets, the
widget kinds and all seven pairs of quick-town army controls. Complete
still indexes its first fourteen army controls from the first sprite ID.

The lobby inserts controls into the Dreamcast numbering. The constructor
and command handlers locate each restored ID. Dreamcast loads the three
difficulty and rating captions at `0x13148e`, `0x13157a` and `0x131618`
with IDs 129–131. Complete uses 132–134 for the corresponding captions.
The inherited names reflect the earlier interface, including `MAP_SIZE_ID`
on what now reads as map difficulty. The save-name entry moves from 157
to 160 and the human or computer labels from 195–202 to 199–206.
Dreamcast passes `NWIDGETS` to `Widgets.reserve` at `0x130e78`. Complete
reserves 111 entries there, so the count changes with the window.

The two version queries at Chinese SoD `0x676870` and `0x6768b0` serve
only the selector. Their inline definitions are together before
`SetupAdvancedOptions`, their first caller. Keeping them in the shared
header changes register allocation in the campaign briefing constructor.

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
| `CHotSeatMan::MAX_PLAYERS` | merged | the hot-seat array and its edit widgets use the shared `kNumPlayers` from `playercount.h` |
| townmgr `EXIT/CANCEL/BUY_BUTTON_ID` (seven blocks) | pending, reuse of `DIALOG_RETURN_CLOSE/CANCEL/OK` decided | `m_dialogReturn = TTownScreenWindow::EXIT_BUTTON_ID` and `m_dialogReturn == TBuyBuildWindow::BUY_BUTTON_ID`: the button id is the reply. Three blocks are blocked by `townManager::Main` and `BuyBuild` (below 100); the other four wait for one batch |
| `EMapSize` / `EMapDimension` | pending, reuse decided | both case the map header's size field; `EMapSize`'s only uses are in the non-exact `TCampaignBrief::Select` |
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
| `TMagicTerrain` | merged into `EMagicTerrain` | `type_AI_combat_data::m_magicTerrain` was stored from both; `hero::get_special_terrain` returned either |
| `type_cell_adjuster`'s `MOBILE_HERO_CELL_X/Y` | merged into `advManager::EHeroViewTile` | both test a view cell against the hero's centre tile (9, 8) |
| `hero::kFacing*` | merged into `EMapDirection`, which moved to `struct.h` | `hero::m_facing` is stored from `m_cursorDirection` and from `StartCursor`'s direction, which is switched over `MAP_DIRECTION_*` |
| `ETileDirection` / `EMapDirection` | retain apart | same compass order, two tables (`akAdjOffset`, `normalDirTable`), no value passes between the Tile.cpp family and the path finder |
| `DIALOG_CLOSE_KEY`, `DIALOG_ACCEPT_KEY` (three windows) | merged into `EKeyCodes` | cases on `m_codeX` of `MESSAGE_KEY_DOWN`; the three window headers include `inputmgr.h` |
| `advManager::ECursorTypeState` | merged into `TAdventureObjectType` | `m_cursorType` is `BOAT` or `HERO` by `HERO_FLAG_IN_BOAT` (lane B's finding) |
| `EVideoGameState`, `ESingleSelectionGameContext` | one `EGameContext` in `videogamestate.h` | one global, `g_installedGameContext`, compared against both; rows named from the feature masks (lane B's finding) |
| `g_artifactRecantersCloak` (three file constants) | merged into `ARTIFACT_RECANTERS_CLOAK` | all four are the argument of `IsWieldingArtifact` for the level-3 spell ban |
| file constants `g_mapFormatSod/Roe/Ab` (newgame), `g_aiDayOfWeekSunday` (ai_player), `g_heroXeron` (hero), `g_mapHeaderPlayerCount` (game), `g_gamePlayerCount` (kb) | merged into `EMapFormatVersion`, `DAY_OF_WEEK_SUNDAY`, `heroIdXeron`, `NUM_PLAYERS` | each compared the field its enum owns: `m_mapHeader.m_version`, `game::m_day`, `hero::m_id`, the per-seat loops |
| `type_release_version` / `EGameVersion` | retain apart | the map editor converts with an identity switch in two places; the lobby's request version now spells `RMG_MAP_*` without a cast |
| `ECampaignSets` / `EGameVersion` | retain apart | a page index passed as a literal; the set window's own ids run the other way |
| `EFacing`, `ELosingSide`, `ECombatWinner`, `ESwapSelectSide` | retain apart | a stack's orientation, `1 - winner`, the combat verdict, the trade screen's source hero |
| `EFileError` / `type_map_generator_error` | retain apart | two readers' results; only ok and open-failed coincide |
| `CHotSeatMan::MAX_PLAYERS` | merged | the common seat count is available to all users of `remote.h` from `playercount.h` |
| editor-internal clusters | pending or untouched | per-class aliases already initialised from their owner (`IDD`, `_s_kNumCreatureStacks`, `s_kNumNumTeamsRadios`) need no merge; the map name limits and the two artifact dialogs' slot constants are leads |

Open after the batch, in the order they pay:

- Type-resolved contexts (libclang declaration identities) for the context
  pairs; until then `m_flags` or `m_codeY` of one class stands for every
  variable of that name.
- `ESpellValueClass` (ai_spellvalue.h) and ai_combat.cpp's six
  `g_aiSpell*` masks are bits of `TSpellTraits::m_flags`, the field
  armygrp.h's `ESpellTraitFlags` owns; ai_combat.cpp does not reach
  ai_spellvalue.h, so the merge belongs at armygrp.h.
- The old enum conversion macro hid casts from the board. The Complete
  review found 63 calls, removed three redundant conversions and made
  the remaining 60 ordinary C++ casts. They occur at file and bit-field
  boundaries, typed function arguments and arithmetic on enum indices.
  The reviewed expressions and reasons are in
  [debt.tsv](../../config/reviews/debt.tsv).
- The remaining file constants of `enum_const_copies.tsv`
  (`g_lossCampaign*`, `g_campaignOrdinal18`, `g_productionArtifact*`,
  `g_artifactWizardsWellId`, the general-text rows in game.cpp).
- 68 Dreamcast enums without a block under their spellings; the widget-id
  families and placeholder members; the blocks no code refers to.

The context reference and the lobby field now use their recovered roles,
`g_installedGameContext` and `m_commonGameContext`.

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
  its seven uses sit in `initialize_game_data`, below its MAX).

### Phase 2, batch 3 (2026-12-02)

Each family was rewritten, then verified by one all-units fast build in
every image that compiles the changed headers (no per-function MAX
change, max-drops 0), and committed with its ledger rows.

| Family | Decision | Evidence |
| --- | --- | --- |
| `ESpellTargetFlags`, `ESpellValueClass`, ai_combat's `g_aiSpell*` | merged into `ESpellTraitFlags` (armygrp.h) | all mask or switch `TSpellTraits::m_flags`; the AI class bits are `SPELL_FLAG_AI_*`, IsMindSpell's 0x400 is `SPELL_FLAG_MIND`. Open: `SPELL_TARGET_MARK_AREA` (0x280) contains `SPELL_FLAG_DAMAGE` (0x200) |
| `EAdvmgrRetailObjectType` | merged into `TAdventureObjectType` | 15 shared declarations (`NewmapCell::m_type`, the object records' type, `akAdvObjectTypeTraits[]`, the editor's tables); the two value ranges interleave. `retailobjecttype.h` is now only an include of `adventureobjecttype.h` |
| `army::EArmyCreatureId` | merged into `TCreatureType` | `army::m_creatureType`, `akCreatureTypeTraits[]`, `GetArmyName`; each value is the `TCreatureType` member of the same name |
| `TOWN_TYPE_COUNT`, `TOWN_BUILDING_SLOTS` | second names of `kNumTownTypes` and `MAX_BUILDING_TYPE` | The generator and the hero class table use `kNumTownTypes` directly. For pre-Conflux maps, the first excluded town is `eTownConflux`. |
| hero.cpp's `g_keyCode*Shift` | merged into `EKeyCodes` | `message::m_codeX` of a key message |
| game.cpp's general-text rows | merged into `EGeneralTextIndex` | `GameText->GetText`'s index; 431 was a copy, 10, 209, 213, 264, 265 new rows |
| `TArtifact` | completed (43 ids), canonical | game.cpp's `g_productionArtifact*` and `g_artifactWizardsWellId` retire; artifact.cpp's combination and disabled tables spell names |
| campaign ordinals | one `ECampaignOrdinal` in customcampaign.h | `SCampaign::m_currentCampaign` is the index of `campaignMapNames`; 20 is the custom campaign, 21 none. Five enums and the number-named constants retire; role-named constants take the enumerator; kb.cpp's three stay at their uses in `oldmain` (CUR below MAX) |

Ledger after the batch: 783 pending, 17 retain, 23 canonical, 26 reuse. Not reached in this batch, in order: the hero-id family (hero
45's three names and literal; `HeroId` against the Dreamcast `THeroID` the
editors hold, a mangled-name change), lane B's remaining batch 12 to 14
proposals (the condition-type sentinel, `NUM_CREATURE_MONTH_CREATURES`,
`MonsterInfo::m_unused27`, the month-name roll bound, the
`EKeyCodes` hotkey letters, the unnamed spell-trait bits, the
`TBottomViewTown` widget ids, the viewport and path-limit constants, the
RMG leftovers), the widget-id families and placeholders, the unused
blocks, and the list of Dreamcast enums still spelled differently.

### Phase 2, batch 4 (2026-12-02)

| Family | Decision | Evidence |
| --- | --- | --- |
| `HeroId` (hero.h) / editor `THeroID` | one `THeroID` in a new `heroid.h`, included by `hero.h` and `Editor/Hero.h` | both type `hero::m_id`, the `akHeroTraits` index and the per-hero tables. Dreamcast CodeView enum 0x1d96 and Loki h3maped's `7THeroID` prove the type name. Complete's 128..155 take NH3API's names in the roster's style; `heroid.h` lists the 21 ids at which the Dreamcast roster order is not Complete's. Mangled names change `W4HeroId@@` -> `W4THeroID@@` (seven game functions, `playerHeroFaces`): six game units delinked |
| hero 45 and the campaign heroes | named by `THeroID` | `g_campaignArmyOverrideHero`, `hero::LEVEL_UP_OVERRIDE_HERO_ID`, `g_lossHero45` and `getHero(45)` all gate on `CAMPAIGN_YOG`, whose Yog has id 45 (`eHeroSolmyr`) and the army of row 96 (`eHeroYog`). victorylossconditions' seventeen `g_lossHeroN` and `g_lossPortrait146` (`m_portrait` indexes `akHeroTraits`), `hero::DEALLOCATE_KEPT_HERO_ID` (150) |
| `game::HERO_COUNT`, `g_mapHeaderHeroCount`, herodefs' 156 | `kNumHeroes` | the extent of every per-hero array and the bound of the per-hero loops. `RMG_HERO_COUNT` followed in round 18 (Rust reads `raw::kNumHeroes`) |
| kb.cpp's `g_campaignOrdinal03/18/Last` | `ECampaignOrdinal` | batch 3 left them in `oldmain` (CUR below MAX); a pure rename is no longer blocked |
| victory and loss condition types | moved to `victorylossconditions.h`; `LOSS_CONDITION_NONE` and `g_savedConditionNone` new | the records' `m_type`; `g_savedHeroNone` had served the condition-type bytes |
| PerMonth | `NUM_CREATURE_MONTH_CREATURES` (Dreamcast local), `gMonthNames` array bound | the month-name roll indexes `gMonthNames[10]`, not the creature-month roll |
| `MonsterInfo::m_unused27`, `TSingleSelectionWindow::m_commonGameVersion` | `m_growthRemainder`, `m_commonGameContext` | PerWeek's sixteenths; an `EGameContext` |
| button hotkeys | `EKeyCodes` (Q W E R U O H K Z M added) | `button::set_hotkey` stores a key message's `m_codeX`; 51 literal sites in 15 game sources (hiscore, puzzlewindow and viewwrld were named on main by lane B); `button.h` includes `inputmgr.h` |
| `TSpellTraits::m_flags` | six bits named, `SPELL_TARGET_MARK_AREA` = `SPELL_TARGET_AREA \| SPELL_FLAG_DAMAGE` | each bit from the spell table's rows and its one reader (see `armygrp.h`); bits 0x1/0x2 are Dreamcast's `TSpellbookWindow::eCombatContextMask`/`eAdventureContextMask` (a lead) |
| `TQuickHeroWindow::EWidgetIDs` | type renamed `EOtherWidgetIDs` | Dreamcast CodeView type name; no signature spells it |

## Dreamcast enumerator respellings (not applied)

Enumerators whose Dreamcast CodeView spelling differs from the tree's.
Respelling them does not change the executable's layout and is not
decided; this is the list to decide from. "Uses" counts code tokens of the
tree's spellings in `src/` and `include/` (declarations excluded), "files"
the files holding them. Since 2026-12-02 a pure rename is never blocked by
a function whose CUR is below its MAX (such a MAX falls to CUR; HIST keeps
the peak), so "blockers" lists only real obstacles. Counted with
`build/cleanup-game/w9/respell.py` from `homm3 constants` and the census.

| Family (Dreamcast enum) | Tree spelling | Dreamcast spelling | Pairs | Uses | Files | Blockers and notes |
| --- | --- | --- | --- | --- | --- | --- |
| `TArtifact` | `ARTIFACT_*` | `eArtifact*` | 122 by name (0..126) | 594 | 52 | 7 Dreamcast names have no tree counterpart by name (Centaur's Axe, Helm of the Chaos, Hips of Legion, two Inexhaustable carts, Pendant of Agitation: NH3API spellings differ) and `kNumArtifacts` = 127 (RoE). Complete's 127..143 have no Dreamcast names. The editors already spell some ids by their own constants |
| `TCreatureType` | `CREATURE_*` | `eCreature*` | 98 by name | 1,462 | 45 | 26 Dreamcast names have no counterpart by name (beta names: `eCreatureApprenticeGremlin`, `eCreatureBlackLord`, `eCreatureCaliph` ...); 5 name-matched members have different values (the RoE war machines 118..). Values above 117 are not Dreamcast's |
| `THeroClass` | `classKnight` | `eClassKnight` | 16 | 220 | 7 | none; `kNumHeroClasses` already native |
| `TWallTargetId` | `WALL_TARGET_0..7`, `WALL_TARGET_COUNT` | `eTargetUpperTower` .. `eTargetMainBuilding`, `kNumWallTargets`; `const_first_wall_target`, `const_no_wall_target` = -1 | 10 | 80 | 9 | number-named placeholders today: the Dreamcast names carry the roles |
| `type_creature_bank_type` | `CREATURE_BANK_*` | `const_*_bank`, `const_first_creature_bank`, `const_creature_bank_types` | 13 | 24 | 4 | none |
| `type_event_record_type` | `RECORD_*` | `const_record_*` (+ `const_record_none` = 0) | 11 | 12 | 2 | none |
| `TCarryOverPoolNumber` | `ePool1/2/Choice/Both` | `e_pool_1/2/choice/both` | 4 | 0 | 1 | declared, no user |
| `EResourceType` | `RESOURCE_TYPE_*` | `RType_*` | 27 | 218 | 13 | none |
| `hexcell::TAttributes` | `obstacleOrigin`, `blocked`, ... | `IS_OBSTACLE_ORIGIN`, `IS_BLOCKED`, ..., `IS_MAGIC_OBSTACLE`, `IS_OBSTACLIZED` | 8 | 72 | 10 | `blocked` is also a common local name: rename by resolved reference |
| `advManager::EBottomViewType` | `BOTTOM_VIEW_DEFAULT`, `BOTTOM_VIEW_1..8` | `BVTYPE_NONE`, `BVTYPE_NEW_TURN`, `BVTYPE_KINGDOM`, `BVTYPE_HERO`, `BVTYPE_TOWN`, `BVTYPE_ENEMY_TURN`, `BVTYPE_RESOURCE_MESSAGE`, `BVTYPE_MESSAGE`, `BVTYPE_HOLD` | 9 | 66 | 5 | number-named placeholders today |
| `heroWindow::TAttribute` (type name too) | `EWindowFlags`: `WINDOW_FLAG_FIXED_LAYER` 1, `SAVE_BACKGROUND` 2, `SHADOWED` 16 | `BACKDROP`, `SAVEBACK`, `DROP_SHADOW` (+ `NORMAL` 0, `DIALOG` 4, `NOSAVEBACK` 8) | 3 | 98 | 32 | the Dreamcast enum is nested in `heroWindow` (the type of `heroWindow::m_type`); unqualified uses outside the class need `heroWindow::` |
| `heroWindow::TStatus` | none (`heroWindow::m_status` literals) | `NO_STATUS`, `VISIBLE`, `CORRUPT` | - | - | - | would be a new enum; literal sites not counted |
| `hero::Formation` | `THeroScreenWindow`'s `HERO_FORMATION_TIGHT` 1, `HERO_FORMATION_TACTICS` 2 | `hero::GroupedFormation` 1, `PlacementFormation` 2 | 2 | (hero screen) | - | moves the bits of `hero::m_formation` into `hero`; the Dreamcast pairing (grouped = tight, placement = tactics) is by value only |
| `button::TButtonStates`, `combatManager::TDoorStatus`, `widget::ETypes`, `widget::EQualifiers` | none | `eButtonNormal/Selected/Disabled/Highlighted`; `DOOR_BROKEN/DOWN/DOWN_1/UP`; the widget type bits; `WIDGET_SINGLE/DOUBLE_CLICK` | - | - | - | no tree enum; Complete's widget has no type field. New enums if the literal sites are found |
| `combatManager::__unnamed` (33), `game::__unnamed`, `mouseManager::__unnamed`, `army::__unnamed`, `TSpellbookWindow::__unnamed` | various | `DP_*` draw passes, grid indices, `MAX_POINTERS`, `OFFSET_X/Y`, `NWIDGETS` ... | - | - | - | anonymous Dreamcast constants; to be matched one by one |
| `TCombatResultsWindow::EOtherWidgetIDs` | `ATTACKER_NAME`, `ATTACKER_LOSS_1..7` ... | `ATTACKER_NAME_ID`, `ATTACKER_LOSSES_0_ID..6_ID` ... | 21 | 11 | 2 | ids agree by value |
| `TCombatOptionsWindow::EOtherWidgetIDs` | `COMBAT_SPEED_0..2_ID`, `SHOW_GRID_ID`, `MOUSE_SHADOW_ID`, `CREATURE_INFO_VERBOSE/COMPACT_ID` | `ANIMATION_SPEED_0..2_ID`, `VIEW_HEX_ID`, `SHADOW_CURSOR_ID`, `CREATURE_INFO_STATS/SPELLS_ID` | 7 | 28 | 2 | ids agree by value |
| `TResourceDisplay::EWidgetIDs` | `RESOURCE_TEXT_0..7_ID`, `RESOURCE_BORDER_0..6_ID` | `WOOD_ID` .. `GOLD_ID`, `DAY_ID`, `WOOD_ICON_ID` .. `GOLD_ICON_ID` (+ `BACKGROUND_ID` 1000) | 15 | 38 | 3 | number-named placeholders today |
| `TCampaignWindow::EOtherWidgetIDs` | `PREVIEW_FIRST/LAST_ID`, `CAMPAIGN_FIRST_ID` ranges | `CAMP1..6_TEXT_ID`, `SECRET_TEXT_ID`, `CAMPAIGN1..6_ID`, `CAMPAIGN_SECRET_ID`, `FIRST..LAST_CHECK_ID` | 3 (+18 Dreamcast-only) | 29 | 2 | Complete has 20 campaigns where Dreamcast had 7: only the range ends carry over |
| `TQuickHeroWindow::EOtherWidgetIDs` (type name too: tree `EWidgetIDs`) | `PRIMARY_SKILL_1_ID`, `MANA_ID` | `ATTACK_ID`, `SPELL_POINTS_ID` (+17 Dreamcast-only army slots) | 2 | 5 | 4 | |
| `TAdventureOptionsWindow::EOtherWidgetIDs` (tree members in `EWidgetIDs`) | `ADVENTURE_OPTION_BACKGROUND_ID`, `ADVENTURE_OPTION_ROLLOVER_ID` | `BACKGROUND_ID`, `ROLLOVER_ID` | 2 | 2 | 2 | |
| `TSingleSelectionWindow::EOtherWidgetIDs` (246) | adopted (lane M, 2026-12-04): the tree's `SSW_*` ids moved into the class under Dreamcast's names | `EASY_ID`, `SCENARIO_NAME_1_ID`, `HANDICAP1_ID`, `FACE_ID_1` ... | role by role | - | - | Complete re-laid the window out: each Dreamcast name sits 2..62 above its Dreamcast value; the random-map pane and the version sort keep `SSW_*` (no Dreamcast name) |
| `TAdvMenu::EWidgetIDs`, `TTownMenu::EWidgetIDs` | `TAdventureMapWindow::EWidgetIDs`, `TTownScreenWindow::EWidgetIDs` | - | 0 | - | - | the tree's adventure-map ids already match Dreamcast's own `TAdventureMapWindow::EWidgetIDs` (41 of 41; `TAdvMenu` is an older Dreamcast menu with other values); the town screen's carry `TTownMenu`'s spellings (64 of 65; Dreamcast's `BACKGROUND_ID` 0 has no tree member) |
| `CHotSeatDlg`, `CMPInputDlg`, `CHSInputDlg`, `TCastleWindow`, `type_garrison_base_window`, `TGameTypeWindow`, `THighScoreWindow`, `TQuickTownWindow` | mostly Dreamcast spellings already | per-slot ids (`CHECK_0..7`, `EDIT_1..7`, army slot ids, `ROLLOVER_BACK_ID` ...) | 0..2 | - | - | the Dreamcast-only members are per-slot ids the tree spells as a first id plus an offset |
| `CombatHeroSequence` | `combatHeroStand` .. `combatHeroCast` | none (Dreamcast has no such enum; the strings are `chs_*`) | - | - | - | not a respelling |

Enum TYPE names that differ from a proven Dreamcast type name, after
`THeroID`: `heroWindow::TAttribute` (tree `EWindowFlags`, global),
`TQuickHeroWindow::EOtherWidgetIDs` (tree `EWidgetIDs`),
`TSeerReward::TPrimarySkillType` (a nested copy of `TPrimarySkill`),
`type_week_type` (tree `WeekType`: lane C's, it types `giWeekType`), and
the map editor's `TRewardType` (game `TSeerRewardType`, same h3m field;
whether the editor's spelling is Loki-native is not checked). Dreamcast
`TRace` and `TSex` have no tree enum (`THeroTraits::m_race`, `m_sex` are
int).

### Respellings applied (2026-12-02)

The user approved the table above ("proper naming always beats fake
ones"); each family is one pure-rename commit. A function whose CUR was
already below its MAX resets to that CUR (HIST keeps the peak); each
commit lists those functions.

| Family | Commit | Notes |
| --- | --- | --- |
| `TArtifact` | `ARTIFACT_*` -> `eArtifact*` | Dreamcast names for -1..126 by value; NH3API names in the same style for 127..143; `ARTIFACT_COUNT` (144) kept (Rust import; Dreamcast's `kNumArtifacts` is RoE's 127). 37 accepted resets in the game |
| `THeroClass` | `classKnight` -> `eClassKnight` | the two Conflux classes in the same style. 3 game and 1 h3maped accepted resets |
| `EResourceType` | `RESOURCE_TYPE_*` -> `RType_*` | by value; the initial census omitted the aliases `RType_misc` and `RType_bitmap8` and named the reserved 74..78. The current declaration follows Dreamcast 0x1774 including its aliases and gap. No new reset |
| `TWallTargetId` | `WALL_TARGET_n` -> `eTarget*`, `kNumWallTargets` | roles checked against the ballistics and DamageWall arms. 3 new game resets |
| `advManager::EBottomViewType` | `BOTTOM_VIEW_*` -> `BVTYPE_*` | roles checked against OverrideBottomView's timeouts. 12 new game resets |
| `type_creature_bank_type` | `CREATURE_BANK_*` -> `const_*_bank`, `const_creature_bank_types` | 2 new game resets (QuickInfo, SetRolloverText) |
| `type_event_record_type` | `RECORD_*` -> `const_record_*` | no new reset |
| `hexcell::TAttributes` | `obstacleOrigin` .. `stoneWall`, `obstacleMask`, `magicObstacleMask` -> `IS_OBSTACLE_ORIGIN` .. `IS_STONEWALL`, `IS_OBSTACLIZED`, `IS_MAGIC_OBSTACLE` | only `hexcell::`-qualified references (locals named `blocked` are not the bit). 5 new game resets |
| `TCarryOverPoolNumber` | `ePool1/2/Choice/Both` -> `e_pool_1/2/choice/both` | declared only; no reset |
| `TCreatureType` | `CREATURE_X` -> `eCreatureX` | `eCreatureNone` and the 92 town creatures 0..117 whose Dreamcast name and value agree; the 25 Dreamcast beta-name ids, `CREATURE_ZOMBIE` (59; Dreamcast's `eCreatureZombie` is 58) and Complete's ids from 118 keep NH3API spellings. No Rust import affected. 30 new game resets |
| `TCombatResultsWindow::EOtherWidgetIDs` | `ATTACKER_NAME` .. `RESULTS` -> `..._ID`; `ATTACKER/DEFENDER_LOSS_1..7` -> `ATTACKER/DEFENDER_LOSSES_0..6_ID` | by value; no new reset |
| `TCombatOptionsWindow::EOtherWidgetIDs` | `COMBAT_SPEED_n_ID`, `CREATURE_INFO_VERBOSE/COMPACT_ID`, `SHOW_GRID_ID`, `MOUSE_SHADOW_ID` -> `ANIMATION_SPEED_n_ID`, `CREATURE_INFO_STATS/SPELLS_ID`, `VIEW_HEX_ID`, `SHADOW_CURSOR_ID` | by value. 2 new game resets |
| `TResourceDisplay::EWidgetIDs` | `RESOURCE_TEXT_0..7_ID`, `RESOURCE_BORDER_0..6_ID` -> `WOOD_ID` .. `GOLD_ID`, `DAY_ID`, `WOOD_ICON_ID` .. `GOLD_ICON_ID` | Dreamcast's `BACKGROUND_ID` (1000) not added. 1 new game reset |
| `TQuickHeroWindow::EOtherWidgetIDs` | `PRIMARY_SKILL_1_ID`, `MANA_ID` -> `ATTACK_ID`, `SPELL_POINTS_ID` | scoped to the window (hero.h's own `PRIMARY_SKILL_1_ID` stays); no new reset |
| `TAdventureOptionsWindow::EWidgetIDs` | `ADVENTURE_OPTION_BACKGROUND/ROLLOVER_ID` -> `BACKGROUND_ID`, `ROLLOVER_ID` | Dreamcast's separate `EOtherWidgetIDs` type not split out; no reset |
| `TCreatureType` (rest) | the 54 remaining `CREATURE_X` -> `eCreatureX` | the coordinator's decision: NH3API's names in Dreamcast's style, Complete's identity deciding (58 `eCreatureWalkingDead`, 59 `eCreatureZombie`); `armygrp.h` lists Dreamcast's 25 beta spellings. 10 new game resets |
| `TAdventureOptionsWindow::EOtherWidgetIDs` | `BACKGROUND_ID`, `ROLLOVER_ID` split out of `EWidgetIDs` | as Dreamcast declares them; no reset |
| `ESystemOptionsCommand`, `ENewGameDialogCommand` | `SYSOPT_COMMAND_n`, `SYSOPT_QUIT` (107), `NEWGAME_COMMAND_QUIT`, `NEWGAME_CAMPAIGN_BRIEF_EXIT` -> `SYSOPT_NEW_GAME` .. `SYSOPT_MAIN_MENU`, `SYSOPT_RESTART`, `SYSOPT_CAMPAIGN_BRIEF_RESTART`, `NEWGAME_COMMAND_RESTART`, `NEWGAME_CAMPAIGN_BRIEF_RESTART` | copies of Dreamcast's `TMainMenu::EGameCommandIDs` (`gGameCommand`) and `TCampaignBrief::RESTART_ID`; 107 is Restart (our misnaming). 3 new game resets. Lane RF (2026-12-04) merged both copies into the qualified Dreamcast names (`TMainMenu::*_ID`, `TCampaignBrief::RESTART_ID`); advmgr and newgame objects identical |
| `TAdventureMapWindow` ids | `ROLLOVER_TEXT_ID` -> `EOtherWidgetIDs::ROLLOVER_ID`; `HELP_WIDGET_1001..1015_ID` -> `TResourceDisplay::WOOD_ID` .. `GOLD_ICON_ID` in convertID2HelpID | 1 new game reset. Lane RF (2026-12-04): ProcessHover's range check spells `TResourceDisplay::WOOD_ID`/`GOLD_ICON_ID` and `EHelpWidgetIDs` retires (object identical) |

### Creature identifiers and displayed names (2026-12-18)

The December 2 pass used the displayed labels for 26 creatures whose
internal identifiers differed. Two native records resolve these spellings.
Dreamcast CodeView `TCreatureType` (0x1bac) names all 26 at the same
numeric ids used in Complete. `type_building_id` (0x1c8d) independently
names the corresponding dwellings with the same stems, such as
`const_caliph_generator` and `const_zombie_lord_generator`. The Complete
map editor's base and upgrade pairs place each in its expected dwelling.
The spelling follows those declarations. The player sees text loaded by
`InitializeCreatureTypeTraitsTable` (0x47b290) from `CRTRAITS.TXT`.

| ID | Internal identifier | US Platinum label | Map editor generator |
| --- | --- | --- | --- |
| 2, 3 | `eCreatureLightCrossbowman`, `eCreatureHeavyCrossbowman` | Archer, Marksman | Castle 2, 0x5a6150 |
| 15 | `eCreatureEliteCentaur` | Centaur Captain | Rampart 1, 0x5a5218 |
| 22, 23 | `eCreatureTreefolk`, `eCreatureBriarTreefolk` | Dendroid Guard, Dendroid Soldier | Rampart 5, 0x5a6a28 |
| 28 | `eCreatureApprenticeGremlin` | Gremlin | Tower 1, 0x5a6510 |
| 37 | `eCreatureCaliph` | Master Genie | Tower 5, 0x5a6530 |
| 39 | `eCreatureNagaGuardian` | Naga Queen | Tower 6, 0x5a6800 |
| 40, 41 | `eCreatureLesserTitan`, `eCreatureGreaterTitan` | Giant, Titan | Tower 7, 0x5a5628 |
| 48, 49 | `eCreatureSingleHornedDemon`, `eCreatureDualHornedDemon` | Demon, Horned Demon | Inferno 4, 0x5a5a50 |
| 51 | `eCreaturePitFoe` | Pit Lord | Inferno 5, 0x5a5a40 |
| 52 | `eCreatureEfreet` | Efreeti | Inferno 6, 0x5a5840 |
| 58, 59 | `eCreatureZombie`, `eCreatureZombieLord` | Walking Dead, Zombie | Necropolis 2, 0x5a64b0 |
| 63 | `eCreatureNosferatu` | Vampire Lord | Necropolis 4, 0x5a67d8 |
| 67 | `eCreatureBlackLord` | Dread Knight | Necropolis 6, 0x5a6120 |
| 86, 87 | `eCreatureGoblinWolfRider`, `eCreatureHobgoblinWolfRider` | Wolf Rider, Wolf Raider | Stronghold 2, 0x5a5ab0 |
| 95 | `eCreatureCyclopsLord` | Cyclops King | Stronghold 6, 0x5a6490 |
| 96 | `eCreatureYoungBehemoth` | Behemoth | Stronghold 7, 0x5a6420 |
| 100, 101 | `eCreaturePrimitiveLizardman`, `eCreatureAdvancedLizardman` | Lizardman, Lizard Warrior | Fortress 2, 0x5a6450 |
| 102, 103 | `eCreatureCopperGorgon`, `eCreatureBronzeGorgon` | Gorgon, Mighty Gorgon | Fortress 5, 0x5a5f00 |

The distinctions matter in callers. Basic necromancy raises creature 58
(0x4e3c60), while the disease effect belongs to creature 59 (0x440500).
The Tower's upgraded genie casts through `army::cast_caliph_spell`
(Complete caller 0x448260, Dreamcast 0x4c3ac, Android HD Thumb symbol
0xc6031). Android also retains `get_caliph_value`, `is_valid_caliph_spell`
and `get_valid_caliph_spells`. Loki's map editor assertions use
`eCreatureNone` and `kNumCreatureTypes`. None of the examined Windows,
Loki, Mac or HD binaries yielded a conflicting spelling for these ids.

The numeric agreement ends at 117. Complete inserts additional creatures
at 118 through 144 and moves the Catapult to 145. The generator choices
-2 through -15 and the later creatures keep their separate Windows
evidence.

### Spell identifiers and displayed names (2026-12-18)

The December 2 pass used the displayed spell names for 21 ids. Dreamcast
CodeView `SpellID` (0x1b61) supplies the following 20 internal identifiers.
The sample and effect at each of these ids agree with Windows. The
labels come from US Platinum `SPTRAITS.TXT`, loaded in groups of 10,
60 and 11 by `InitializeSpellTraitsTable` (0x59e090).

| ID | Internal identifier | US Platinum label | Shared sample |
| --- | --- | --- | --- |
| 1 | `eSpellSkuttleBoat` | Scuttle Boat | `ScutBoat.wav` |
| 2 | `eSpellIdentify` | Visions | `Visions.wav` |
| 6 | `eSpellFlight` | Fly | `FlySpell.wav` |
| 8 | `eSpellDimensionWalk` | Dimension Door | `Telptout.wav` |
| 9 | `eSpellPortal` | Town Portal | `Telptout.wav` |
| 12 | `eSpellStoneWall` | Force Field | `Forcefld.wav` |
| 15 | `eSpellMagicBolt` | Magic Arrow | `MagicBlt.wav` |
| 16 | `eSpellIceRay` | Ice Bolt | `IceRay.wav` |
| 18 | `eSpellDecay` | Implosion | `Decay.wav` |
| 21 | `eSpellSpontaneousCombustion` | Fireball | `Spontcomb.wav` |
| 22 | `eSpellFireblast` | Inferno | `Fireblst.wav` |
| 25 | `eSpellSacredBreath` | Destroy Undead | `Sacbreth.wav` |
| 26 | `eSpellFirestorm` | Armageddon | `Firestrm.wav` |
| 36 | `eSpellBacklash` | Magic Mirror | `Backlash.wav` |
| 46 | `eSpellToughSkin` | Stone Skin | `Tuffskin.wav` |
| 47 | `eSpellDisruptiveRay` | Disrupting Ray | `Disruptr.wav` |
| 53 | `eSpellTailWind` | Haste | `Tailwind.wav` |
| 54 | `eSpellMuckAndMire` | Slow | `Muckmire.wav` |
| 58 | `eSpellCounterstroke` | Counterstrike | `Cntrstrk.wav` |
| 70 | `eSpellStoneGaze` | Stone Gaze | `Paralyze.wav` |

Dreamcast's `akSpellTraits` at 0x1d27e8 points to 80 records at
0x1cfea8, each 132 bytes. The sample name and effect ordinal at +4 and
+8 agree with Complete's 136-byte records at 0x685450 in 79 cases.
The same Windows pairs occur in Armageddon's Blade 2.2 (0x682388),
English SoD 3.1 (0x686498), Chinese SoD 3.1 (0x812e38), English SoD 3.2
(0x6854a0) and US Platinum (0x685450). These comparisons establish the
record identities. The enum spellings themselves come from Dreamcast.

Android HD keeps `SkuttleBoat`, `Identify`, `Flight` and the AI methods
`get_backlash_value`, `get_tough_skin_value` (0xbf179),
`get_disruptive_ray_value`, `get_muck_and_mire_value` and
`get_counterstroke_value`. A handler can have a different name from
its spell even within one build. For example, Dreamcast and Android
both call the handler for 53 `get_haste_value`. The two teleport spells
share a sample. The dispatch in `advManager::CastSpell` (0x41c490)
distinguishes 8 (`DimensionDoor`) from 9 (`TownGate`).

Two Windows identifiers remain inferred. At 57 Dreamcast had
`eSpellFear`, `Fear.wav` and the Fear effect. Windows uses `LightBlt.wav`
and lightning dust for Titan's Lightning Bolt, granted by Titan's
Thunder. At 80 Windows adds the Rust Dragon's Acid Breath. The
`check_special_attack` arm at 0x440500 requires positive defense before
scheduling this effect.

### Phase 2, batch 5 (2026-12-03)

Ledger after the batch: 429 pending, 266 retain, 118 canonical, 48 reuse
(751 pending before it).

Ledger-only decisions:

| Rows | Decision | Evidence |
| --- | --- | --- |
| 143 MFC `enum { IDD = IDD_... }` blocks | retain | ClassWizard's per-class template id, initialised from resource.h's define |
| 90 editor.txt `kNumStrings` | retain | one section's string count, the extent of its `akStringImp` |
| 11 `NWIDGETS` blocks | retain | Dreamcast-proven per-window reserve counts (`TViewWorldWindow`'s is 40 in Complete, 2 in Dreamcast) |
| 67 blocks carrying a Dreamcast CodeView enum's spellings and values | canonical | `homm3 enums`' native report; partial matches and respelling candidates written in each row |

Merges and respellings (each one commit; resets listed there):

| Family | Decision | Evidence |
| --- | --- | --- |
| `TSpellEffectID` | twenty members take Dreamcast's spellings (`eSpellEffectLightning_Bolt`, `..._Firewall_2`, `eSpellEffectRegenerate` ...) | CodeView enum 0x1f15; the tree had dropped the underscores |
| `TTerrainType` | `TERRAIN_NONE` -> `eTerrainNone` | CodeView |
| `eRS_Messages` | `RS_PING_REPLY` -> `RS_PING_RESPONSE`; the alias `RS_END_PLACEMENT_PHASE` retires into `RS_COMBAT_END_PLACEMENT` | CodeView; both name 1008 |
| `type_speed_catagory` | the alias `SPEED_CATAGORY_SHOOTER` retires into `const_ranged` | both 0, the same band |
| editor `TRewardType` / game `TSeerRewardType` | one `TSeerRewardType` in `seerrewardtype.h`, included by `seerhut.h` and `Editor/SeersHut.h` | the h3m seer reward type byte (the editor's reader and writer, the game's `TSeerReward::m_rewardType`); the members were already Dreamcast's; the editor's type name was not proven (Loki's copy is file-local; its asserts prove `eRewardNone` and `kNumRewardTypes`, which stays editor-side) |
| `TQuickHeroWindow::EDisguiseLevel` | merged into `TSkillMastery` | compared with `hero::disguiseLevel`, already typed `TSkillMastery` |
| castle.h `EBuildingId` | merged into `type_building_id` (`MARKETPLACE_SILO_ID`, `SPECIAL_BUILDING_ID`, `DWELLING_0_ID`) | `GetBuildingName`'s building id; the same band boundaries `get_build_cost_array` compares |
| `ESacrificeGeneralText` | merged into `EGeneralTextIndex` (`GENERAL_TEXT_SACRIFICE_*`; 273 is `GENERAL_TEXT_HERO_CREATURES_FORMAT`) | every member indexes `GameText` |
| game `ECampaignBonusType` / campaign editor `TScenarioBonusType` | one `TScenarioBonusType` in `campaignmap.h`, editor spelling | one h3c byte: the editor's writer and reader, the game's list reader at 0x485190; the batch 2 rule for `TScenarioOptionsType` |
| tradpost's six id sets | retain apart | per-window id spaces (the buy-artifact window reuses the trade pane's 0x3f..0x45) |

Second round (ledger 337 pending, 356 retain, 119 canonical, 49 reuse):

| Family | Decision | Evidence |
| --- | --- | --- |
| `ESpellId` members | `SPELL_X` -> Dreamcast's `SpellID` spellings for 59 ids, NH3API names in `eSpell` style for the 21 beta-named ids and `eSpellAcidBreathDefense` | The December 18 spell review above supersedes this choice for the 20 shared spells. The type name stayed `ESpellId` while `SpellID` was the tree's `typedef int` (195 uses); on 2026-12-06 the enum took the name `SpellID` and the typedef went |
| `TLevelUpWindow::ESelectionKeys` | merged into `EKeyCodes` (`KEYCODE_1` added, `KEYCODE_2`) | cases on a key message's `m_codeX` |
| `EArmageddonsBladeCampaignGuard` | campaign 7 -> `CAMPAIGN_AB`, hero 148 -> `eHeroGelu`; the map ordinal stays | `isCurrentScenario`'s campaign and `hero::id` |
| `ADVENTURE_OBJECT_TRAIT_COUNT` | retain | `TAdventureObjectType`'s count beside its traits table (no count member; Rust export) |
| 88 map and campaign editor blocks | retain | per-class input limits, UI state and each program's resource.h ids |
| game `ECampaignBonusHero`/`ECampaignBonusResource` | pending, merge decided | one h3c field with the campaign editor's `TScenarioHeroBonus`/`TScenarioBonusResource` constants; -2 is the hero generated at the main town (`getCampaignBonusHero` takes `heroes[0]`; the editor tests `getBGenerateHeroAtMainTown`) |
| rmg.cpp `ERmgRoadType`/`ERmgRiverType` | pending | copies of the editor's Dreamcast-proven `TRoadType`/`TRiverType`; `tools/homm3-rmg` imports the `RMG_*` names |

### Phase 2, batch 6 (2026-12-03, round 18)

Ledger after the batch: 0 pending, 638 retain, 158 canonical, 77 reuse
(223 pending before it; the pending ceiling is 0). Every game-side row is
decided; `homm3 enums --resolve` was refreshed first.

Merges (each one commit):

| Copy | Into | Evidence |
| --- | --- | --- |
| cmbtmgr.h `ECombatTerrainValue` (1/6) | `TTerrainType` `eTerrainSand`/`eTerrainSubterranean` | `DetermineCombatTerrain` stores them into the terrain int it also fills from `GetNativeTerrain`, `eTerrainWater` and `GroundSet` |
| cmbtmgr.h `ECombatMineType` (4/6) | `EGameResource` `CRYSTAL`/`GOLD` | compared with `mine::type`, the mine's resource |
| philai `AI_HERO_MOVE_SLEEP_DAY` | `EDayOfWeek::DAY_OF_WEEK_SUNDAY` | both compare `game::day` with 7 |
| singleselectionwindow `EWaitDialogCreatures` | `TCreatureType` `eCreatureDevil`/`eCreatureArchDevil` | the rerolled creature indexes `akCreatureTypeTraits` |
| rmg.cpp `ERmgExpansionDecorationType` | `TAdventureObjectType` `TERRAIN_DESERT_HILLS` .. `TERRAIN_SWAMP_FOLIAGE` | the object types of `g_rmgDecorationTypes` |
| `hero::NUM_SPELLS` | `ESpellId::kNumSpells` (now `SpellID::kNumSpells`) | Dreamcast `SpellID::kNumSpells`, the extent of the hero's spell tables |
| `RMG_HERO_COUNT`, `RMG_CREATURE_TYPE_COUNT`, `RMG_TERRAIN_COUNT` | `kNumHeroes`, `kNumCreatureTypes`, `kNumTerrainTypes` | the same per-id arrays; Rust reads `raw::k*` |

Retained with a reason in the ledger: the generator's own limits, columns
and sentinels (about 60 rmg rows); the Miles SDK values
(soundmgr); per-window ids and extents; the Victor PCX format
blocks (canonical, three images); `RMG_PLAYER_COUNT` (kNumPlayers has one
owner per program while rmg_request.h is shared); `EVictoryHallLevel`/
`EVictoryCastleLevel` (the editor's Loki-proven `TVCUpgradeTown::THallLevel`/
`TCastleLevel` name the same bytes but are empty there).

Respelling leads recorded on their rows: Dreamcast `hero::Formation`
(`GroupedFormation` 1, `PlacementFormation` 2) for `HERO_FORMATION_*`;
Dreamcast `army::OFFSET_X`/`OFFSET_Y` (196/267) for drawing.h's
`COMBAT_ARCHER_X/Y_BIAS`; Dreamcast `heroWindow::TAttribute`/`TStatus` for
`EWindowFlags`/`EWindowStates`; NH3API `combat_hero_seqid` (`chs_defeat`,
`chs_victory`) for `CombatHeroFrameType`'s `EVENT_2/3`; NH3API
`ECombatAction` for `EAIOrder` and command.cpp's `g_combatAction*` constants.

Job 2 of round 18 (native respellings; each one commit):

| Family | Decision | Evidence |
| --- | --- | --- |
| hero screen `HERO_FORMATION_TIGHT/TACTICS` | moved to `hero::Formation` `GroupedFormation`/`PlacementFormation` | Dreamcast CodeView `hero::Formation`; the bits of `hero::formation` |
| drawing.h `COMBAT_ARCHER_X/Y_BIAS`, army.cpp 196/267 | `army::OFFSET_X`/`OFFSET_Y` | Dreamcast `army::__unnamed`; army's draw and extent helpers use the same pair |
| csprite.h `CombatHeroSequence` | respelled `combat_hero_seqid` `chs_stand` .. `chs_cast` | NH3API; the members are the sequence strings, as Dreamcast's `hero_seqid`/`creature_seqid` members are |
| cmbtmgr.h `CombatHeroFrameType` | retired into `combat_hero_seqid` | `cmbtHeroFrameType` is the sequence passed to `GetNumFrames`; EVENT_2/3 are the Doh/Yeah reactions, `chs_defeat`/`chs_victory` |
| `EAIOrder` + command.cpp `g_combatAction*` | one domain `ECombatAction`, NH3API `COMBAT_ACTION_*` | both are `giNextAction`'s codes and `ProcessNextAction`'s labels; seven rungs stay command-local (`GetCommand` population wall, measured) |
| drawing.h `ECombatDrawPriority`, army `iDrawPriority` literals | Dreamcast `DP_*` | `combatManager::__unnamed`; restored to the class enum (type 0x432a). The five uses in army.cpp qualify the member names |
| war-machine hexes, fidget time | Dreamcast `*_GRIDINDEX`, `COMBAT_HERO_FIDGET_TIME` | the same class enum as the draw priorities, hero-panel hexes and drawbridge |
| `EWindowFlags`/`EWindowStates` | `heroWindow::TAttribute` (`BACKDROP`, `SAVEBACK`, `DROP_SHADOW`) / `heroWindow::TStatus` (`VISIBLE`) | Dreamcast CodeView; pure rename plus five `heroWindow::` qualifications |
| literal extents | `kNumCreatureTypes` (`g_deathCreature`), `kNumHeroes` (herospec.h), `kNumPlayers` (`GiveArtifact` guard, `playerReady`) | arrays indexed by that id |

All 33 members of Dreamcast's unnamed `combatManager` enum (0x432a) are
now in the class. In Complete, `GetGridIndex` returns `INVALID_HEX_INDEX`
(-1) outside the battlefield (0x464912). Combat army, hero and effect
arrays use `NUM_SIDES` (2). `DrawFrame` passes `LOWER_WALL_RIGHT_GRIDINDEX`
(200) to `DrawWallAt` (0x494a80). `army::range_attack` and
`combatManager::MirrorImage` pass `BASE_COMBAT_ANIMATION_PERIOD` (50)
as the frame delay (0x43fafc and 0x5a7017). Combat stack and wall-image
bounds use `MAX_COMBAT_ARMIES` and `MAX_WALL_LEVELS`, and
`army::do_attack` uses `DP_ATTACKING`. The adventure-map arrays
`game::GuardFlags` and `advManager::flagIcons` use `KEY_COLOR_COUNT`
and `kNumPlayers`, respectively.

Dreamcast CodeView names `combatManager::TDoorStatus` in record `0x4312` and types the stored `iDoorStatus` field as `int`. The four enum values and their two external pathfinding comparisons now use that class scope. Before and after this change, the entire VC6 objects for `ai`, `cmbtmgr`, `drawing` and `findpath` were identical.
