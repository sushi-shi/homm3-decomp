# Flagged levers

A lever is source that steers VC6 to an exact match without being a
recovered fact: an assignment inside an expression, a lifetime block, a
declaration order chosen for register allocation. While the project accepts
a lever only for a function it makes exactly 100%, each one carries a
`FLAGGED FOR CLEANUP` comment naming what it does and the date.

Measured by `homm3 debt` (row `flagged`): every `FLAGGED FOR CLEANUP`
comment except a pointer to another note ("the FLAGGED FOR CLEANUP note
there"). `homm3 debt --sites flagged` lists them. Owner: lane C2.

A source-backed change can leave a Windows byte or call mismatch. Record
the remaining difference with the measured function, including any retail
body VC6 no longer emits. Preserve the earlier peak in the score history.

Dispositions are recorded here, one paragraph per lever, as they are worked.

## Current workarounds

The game and editors contain 63 comments marked `FLAGGED FOR CLEANUP`.
Each link goes to one of them. The program can match the original
executable even when the evidence leaves a source choice open. For
example, renaming a local can move a wait cursor on the stack and
change the instructions that destroy it during exception handling.

Use `homm3 debt --sites flagged` to locate the markers after an edit.
Keep this list with the current markers. The investigations below
also cover workarounds that have since been removed.

### Game

| Source | Why this form remains |
| --- | --- |
| [`Adventure manager globals`](../../src/Game/advmgr.cpp#L195) | `g_advManagerUnreadFlag` and `g_advManagerUnreadOffset` are placeholders for two unread words. Their suffixes only place them in their `.bss` buckets. |
| [`TCampaignBrief::AddBonusIcons`](../../src/Game/campaignbrief.cpp#L255) | `const` on the two snapshots and the help row adds the inline cost that expands the last `push_back`. The unoptimized SoD 3.1 build cannot show a local's `const`. |
| [`campaignwindow.cpp includes`](../../src/Game/campaignwindow.cpp#L10) | Nothing in the file uses `netmsg.h`. Read after `game.h`, it restores the order of the hero destructors ([link layout](../reference/link-layout.md#campaign-and-map-declarations-in-complete-2026-12-18)). |
| [`Combat manager globals`](../../src/Game/cmbtmgr.cpp#L685) | `g_combatUnreadTime` is a placeholder that places an unread word in its `.bss` bucket. Nothing supports "Time". |
| [`t_campaign_state::set_won`](../../src/Game/customcampaign.cpp#L2573) | Every single statement is braced, which changes two inline decisions. The rest of the file leaves single statements unbraced. |
| [`drawing.cpp includes`](../../src/Game/drawing.cpp#L18) | Nothing in the file uses `netmsg.h`. Read after `game.h`, it restores the number of the static guard of `old_hexes` in `UpdateMouseGrid`. |
| [`Game globals`](../../src/Game/game.cpp#L82) | `g_gameUnreadValue` is a placeholder that places an unread word between the Snow and Rough masks. |
| [`game::saveString`](../../src/Game/game.cpp#L2333) | The cleared size is multiplied by `sizeof(*outstr)`, which is 1. The product adds the inline cost that keeps the six calls; `loadString` clears `size + 1` bytes. |
| [`game::Save`](../../src/Game/game.cpp#L3137) | Four save results are compared with `== false`. Dreamcast and Mac show only a test. |
| [`game::RandomizeEvents`](../../src/Game/game.cpp#L4875) | A monster's troop count is tested through the raw 12-bit mask of `extraInfo` instead of `monster_info.qty`. |
| [`game::load_map`](../../src/Game/game.cpp#L5103) | The hero and artifact loops count with `THeroID` and `TArtifact`. SoD 3.1 and Mac show only signed indices, and `int` counters change the vector cleanup calls. |
| [`game::readMapHeroSetups`](../../src/Game/game.cpp#L5271) | The hero counter is a `THeroID`. SoD 3.1 and Mac show only a signed index. |
| [`game::game`](../../src/Game/game.cpp#L10107) | Each `fill_n` range starts at `&array[0]` instead of the array. The subscripts keep `bitset<8>::flip` expanded. |
| [`DisplayLCWinLoss`](../../src/Game/kb.cpp#L2816) | Comparisons with `false`, `NULL` and `0` and a `const` local supply the inline cost of the release checks they replaced. Their spelling is not recovered. |
| [`MainMenuHandler`](../../src/Game/mainmenu.cpp#L126) | The `hoverRef` reference lets the CD messages share a stack slot. The Chinese build compares the ID directly. |
| [`TCSLock::TCSLock`](../../src/Game/mousemgr.cpp#L86) | An inferred assert keeps the constructor a call in `CheckUpdate`. A gap in the Dreamcast line table does not prove the check. |
| [`ExtraInfoUnion::GetArtifactDefender`](../../include/Game/mapcell.h#L1008) | Five getters cast an enum bit field to its own type. CodeWarrior needs the casts and VC6 does not, but `H3_ENUM_BITFIELD`, which drops them for VC6, gives the other of two assemblies of `TCampaignBrief`'s constructor. That choice depends on a handle count. |
| [`New game globals`](../../src/Game/newgame.cpp#L30) | `g_newGameUnreadType` is a placeholder that places an unread word between the Snow and Rough masks. The other four words have Heroes II's names. |
| [`TSingleSelectionWindow constructor`](../../src/Game/singleselectionwindow.cpp#L2285) | Twenty direct `GetText` calls keep the addressing of the hero portrait load. The earlier game uses subscripts. |
| [`spellbookwindow.cpp includes`](../../src/Game/spellbookwindow.cpp#L12) | Nothing in the file uses `netmsg.h`. Read after `game.h`, it restores the number of the static guard of `level_strings`. |
| [`TSpellbookWindow::WindowHandler`](../../src/Game/spellbookwindow.cpp#L840) | Braces round the two rollover assignments let VC6 share the empty assignment's tail. The rest of the handler leaves single statements unbraced. |
| [`spells.cpp includes`](../../src/Game/spells.cpp#L3) | `misc.h` stands with the shared utilities because that position orders the Magic Mirror calls in `combatManager::InitiateSpell` ([Magic Mirror call order](#magic-mirror-call-order-recovered-2026-12-18)). |
| [`Town screen globals`](../../src/Game/townmgr.cpp#L873) | Four private names place two pairs of unread integers at the observed addresses in `.bss`. Their original names are unknown. |
| [`VictoryConditionStruct::CheckForArtifactWin`](../../src/Game/victorylossconditions.cpp#L29) | Comparisons with `false` and braces round single statements expand `out_of_range` in `bitset::test`. The twin scan in the same file uses `!`. |

### Random map generator

The generator's files compile into both the game and the map editor.

| Source | Why this form remains |
| --- | --- |
| [`type_edge::getLeftNext`, `getLeftPrevious`](../../include/Editor/rmg.h#L729) | Two members that nothing calls place `TRiverOp::TAbstractMap`'s deleting destructor ahead of `place_obstacle` in the game's object. SoD 3.1 has no copy, and their names are invented. |
| [`t_abstract_random_generator::obstacle_weight`](../../src/Editor/rmg.cpp#L4434) | The four off-map skips are braced and the other skips are not. Both images match only with the braces. |
| [`type_random_map_generator::traceZoneBoundary`](../../src/Editor/rmg.cpp#L6256) | Two named inputs of `min` keep Complete's vector expansions. SoD 3.1 passes the values directly. |
| [`type_random_map_generator::write_header`](../../src/Editor/rmg.cpp#L12465) | Braces round single statements let VC6 expand the range check at 0x54a81d. |
| [`TTerrainPlacementOp::_TImpl::reset`](../../src/Editor/rmg_terrain.cpp#L1163) | Three asserts copied from the constructor supply inline cost. Loki shows them only in the constructor. |

### Map editor

| Source | Why this form remains |
| --- | --- |
| [`TArray::~TArray`](../../include/Editor/Array.h#L102) | The cursor is declared before a `while` loop to lower the destructor's inline cost. The copy constructor declares its cursor in the `for`. |
| [`writeContainer`](../../include/Editor/RawStream.h#L235) | The count is copied to an unsigned local before its cast. Loki writes the cast size. |
| [`TEditArtifactDlg::_isAllowed`](../../src/Editor/EditArtifactDlg.cpp#L106) | The scan iterator is a copy of a temporary. Constructed in place, the count takes another register. |
| [`TGameMap::_TImpl::_TProperties::getPTimedEvents`](../../src/Editor/GameMap.cpp#L727) | The getter returns through a local, which keeps both `get()` calls before `resize`'s arguments in the map-file constructor. |
| [`TGameMap::_TImpl::save`](../../src/Editor/GameMap.cpp#L2382) | A temporary lets VC6 reuse the 31 reserved map bytes for the artifact mask. The original scope is uncertain. |
| [`TGameMap::_TImpl::_placeNewObject(TTown*)`](../../src/Editor/GameMap.cpp#L3192) | `_assignUniqueLinkID`'s loop is written in place through a const alias. Every other site calls the helper. |
| [`TGameMap::_TImpl::_writeHeroSettings`](../../src/Editor/GameMap.cpp#L3746) | The change flags go through `writeValue`, which costs the inliner nothing, beside bytes written with the stream operator. |
| [`TGameMap::_TImpl::_TProperties::_TProperties`](../../src/Editor/GameMap.cpp#L5483) | The prototype copy walks two pointers to a hoisted end, which adds the inline site that calls `bitset<28>::_Tidy`. |
| [`THeroPrototype::setPrimarySkills`](../../src/Editor/Hero.cpp#L236) | The current skills are bound to a reference before the comparison. The other setters compare with the getter. |
| [`initializeTraitsTable`](../../src/Editor/Hero.cpp#L325) | Default construction of `gameVersions` and a check of the hero class bound let VC6 inline the insertion result. |
| [`THero::read`](../../src/Editor/Hero.cpp#L506) | Eleven custom flags are assigned inside their `if` conditions. Loki fits a separate store as well; only this form tests the byte still in AL. |
| [`TIdentifiedHeroPropsGeneralPage::OnInitDialog`](../../src/Editor/HeroPropsGeneralPage.cpp#L494) | The portrait setup is a bare block with its rectangles inside it. The block may stand for an unrecovered helper. |
| [`THeroPrototypePropsGeneralPage::OnInitDialog`](../../src/Editor/HeroPrototypePropsGeneralPage.cpp#L258) | The same portrait block as the hero page. |
| [`TMapDoc::_generateRandomMap`](../../src/Editor/MapDoc.cpp#L1641) | Six settings pass through locals to reproduce the order of the loads. |
| [`kCustomizeGenderCheckStr`](../../src/Editor/MapEditorText.cpp#L529) | The name affects code generation in the hero properties dialog. The string actually controls the experience check. |
| [`TMonsterPropsTreasurePage::OnInitDialog`](../../src/Editor/MonsterPropsTreasurePage.cpp#L79) | Each quantity passes through an `int` local before it is formatted. |
| [`TTownDistanceLess::operator()`](../../src/Editor/RandomGeneratorPropsDlg.cpp#L330) | The displacement is declared separately and assigned once for each town. |
| [`TTileVRuler::OnPaint`, text position](../../src/Editor/TileVRuler.cpp#L237) | The text position is copy-initialized, which moves a span in VC6's ranking. The destination beside it is constructed directly. |
| [`TTileVRuler::OnPaint`, row start](../../src/Editor/TileVRuler.cpp#L257) | The row start is addressed in bytes through a local, which reorders VC6's ranks. The highlight's copy adds its column to the word pointer. |
| [`TTimedEvent::read`](../../src/Editor/TimedEvent.cpp#L68) | Two flags are stored directly instead of through their setters, for the inline budget. Loki uses the setters. |
| [`TTown::write`](../../src/Editor/Town.cpp#L397) | The event count is copied to an unsigned local before its cast. |

### Campaign editor

| Source | Why this form remains |
| --- | --- |
| [`readBitset`](../../include/CampaignEditor/RawStream.h#L210) | The index is declared before its loop for inline cost. `writeBitset` beside it declares its index in the `for`. |
| [`Campaign.cpp includes`](../../src/CampaignEditor/Campaign.cpp#L40) | The position of `herotraits.h` preserves the load order in `importText`. Only `getHeroName` needs the traits. |
| [`TScenario::_TImpl::setMap`](../../src/CampaignEditor/Campaign.cpp#L1161) | The `setPlayer` path reads the options pointer twice to reproduce register allocation. |
| [`TScenarioStartingOptionsWriter::visit`, three option writers](../../src/CampaignEditor/CampaignDoc.cpp#L429) | Each writer copies its count to an unsigned local used once. Loki's long count does not decide this local. |
| [`TCampaignDoc::loadScenarioMap`](../../src/CampaignEditor/CampaignDoc.cpp#L914) | The names `hourglass` and `index` place the wait cursor at the stack offset used for exception cleanup. |
| [`TCampaignDoc::exportScenarioMap`](../../src/CampaignEditor/CampaignDoc.cpp#L970) | The name `hourglass` preserves the wait cursor cleanup offset in the single-map exporter. |
| [`TCampaignDoc::OnRefreshScenarioMaps`](../../src/CampaignEditor/CampaignDoc.cpp#L1054) | The names `hourglass`, `length` and `last` preserve the cleanup offset. The export loop uses the same local names. |
| [`TCampaignMapWnd::initialUpdate`](../../src/CampaignEditor/CampaignMapWnd.cpp#L70) | Each image name is copied to a local before its load, loop indices are declared before the loops and null checks use `!image.get()`. All three set VC6's registers and inline cost. |
| [`TEditCrossoverScenarioOptionDlg::OnInitDialog`](../../src/CampaignEditor/EditCrossoverScenarioOptionDlg.cpp#L76) | The loop reads the region count into a local and stops with `break`. |
| [`TGameMapHeader::TGameMapHeader`](../../src/CampaignEditor/GameMapHeader.cpp#L233) | The loop indices are declared at the top and the team branch is unbraced to meet the inline budget. The map editor's copy braces it and scopes its indices. |
| [`TMainFrame::OnCreate`](../../src/CampaignEditor/MainFrame.cpp#L223) | The average character width is read through a `const TEXTMETRIC&` reference. |
| [`TScenarioPropsGeneralPage::OnOK`](../../src/CampaignEditor/ScenarioPropsGeneralPage.cpp#L217) | Two setters take `_m_scenario` and the third takes `_getScenarioIndex()`, and the scenario index is copied to a local before the old campaign is read. Each spelling was chosen for registers. |
| [`TScenarioOptionsBonusDlg::OnSelChangePlayerCombo`](../../src/CampaignEditor/ScenarioPropsStartingOptionsPage.cpp#L582) | The code binds the bonus list reference between reading the old town type and testing it. |

## Inventory (lane C2, 2026-12-04)

The opening inventory recorded 46 comments covering 45 levers. The
groupings below describe the starting source. Subsequent findings and
the current dispositions follow the inventory.

- **Pre-review exact form restored** ("the exact form from before the
  October review cleanup", 2026-11-28; 16 sites): `RawStream.h`
  writeContainer; campaign editor `CampaignDoc.cpp` (three option
  writers), `EditCrossoverScenarioOptionDlg::OnInitDialog`,
  `ScenarioPropsStartingOptionsPage.cpp` 658/1277/1291; map editor
  `GameMap.cpp` `_TImpl` ctor, `Hero.cpp` secondary-skill writer,
  `HeroPropsGeneralPage` / `HeroPrototypePropsGeneralPage` /
  `MonsterPropsTreasurePage` `OnInitDialog`, `MapEditWnd::_drawMap`,
  `Monster::write`, `Town::write`. The cleaner form is in git history and
  measures below 100%; Loki h3maped exports no symbol for these bodies'
  helpers (no `writeValue`/count-local evidence), so nothing decides it.
- **Helper call written out or bypassed** (8): `advmgr.cpp:7766` and
  `swapmgr.cpp:834` expand `UpdateScreen()` (lane D's checklist tracks the
  pair); `Campaign.cpp:526` reads the traits table, not
  `getNumScenarios()`; `Campaign.cpp:917` sets the last retained bit
  directly; `GameMap.cpp:3116` expands `_assignUniqueLinkID`;
  `hero.cpp:5184` reads the owner row and human byte, not
  `getPlayer()`/`IsHuman()`; `town.cpp:1274` reads `generator_bonus`, not
  `get_generator_bonus()`; `townmgr.cpp:7033` omits Dreamcast's
  `del_Spr_from_Cache()` (console addition not proven).
- **Duplicated helper bodies** (2): `seerhut.cpp:599` (second
  `get_quest_text`), `town.cpp:957` (second `update_full_building_mask`).
- **Header inline placed in a .cpp** (1): the resource overload of
  `ExtraInfoUnion::SetWagon` was originally reconstructed in `game.cpp`.
  See the measured caller and placement below.
- **Inline-budget sites** (5): `seerhut.cpp` 170/228/475 closing VERIFYs
  (also among the `HOMM3_RELEASE_VERIFY` uses), `singleselectionwindow.cpp:4247`
  accessor reads, `game.cpp:3034` braced write-guard returns.
- **Register/stack levers** (8): `volatile` in `command.cpp:622` and
  `game.cpp:1819` (the cleanliness board's two volatiles), the embedded
  assignment in `philai.cpp:2613`, `mainmenu.cpp:255`'s late reference,
  `resourcemanager.cpp:1811`'s unread `--remaining`, `rmg.cpp:9224`'s
  counted fit loop (the editor's /O1 schedule), the campaign editor's
  `MainFrame::OnCreate` structure view and
  `ScenarioPropsStartingOptionsPage.cpp:574` member alias (2026-12-03).
- **Spelling choices without native evidence** (5):
  `ScenarioPropsGeneralPage.cpp:194` (four measured setter spellings),
  `ScenarioPropsStartingOptionsPage.cpp:309` (`while (true)` scan),
  `TimedEvent.cpp:63` (direct flag stores versus Loki's setters),
  `GameMap.cpp:3668` and `GameMapHeader.cpp:157` (`writeValue<T>` recovered
  from h3ccmped, absent from Loki h3maped's symbols).

## Release VERIFYs (lane C2, 2026-12-04)

VC6 builds of each translation unit measured the cost of removing the
following release checks. Resolved entries describe what replaced them.

- `game::saveString` no longer checks the stream. Clearing the buffer in
  bytes, including the terminator, preserves the six calls from
  `SaveSignPool`, `SaveRumours` and `NewSMapHeader::Save`. The unoptimized
  SoD 3.1 body at 0x53ea20 is identical. With `size + 1` alone the body
  costs 174 tuples, just below VC6's automatic inlining cutoff of 175.
- `DisplayLCWinLoss` has no player-identity checks on the two non-allied
  paths. Dreamcast has zero-length scopes at 0xe3604 and 0xe36c4. SoD
  3.1 at 0x592210 tests two byte flags, a name pointer and two integer
  outputs against zero. Explicit tests and const locals preserve that
  body and all three loss-condition constructor expansions in Complete.
  Removing the old checks alone gave 81.85%. See
  [the VC6 cost breakdown](../vc6/inliner.md#displaylcwinloss).
- `TSingleSelectionWindow::~TSingleSelectionWindow` now tests `pDPlay`
  inside the network-mode block and braces the widget deletion loop, as
  Dreamcast lines 4013..4016 and 4057..4060 show. The nested guard alone
  restores Complete's member destructor expansions (96.94% to 100%).
  The trailing empty `if` is gone. SoD 3.1 at 0x679280 and Mac at
  0x17b504 both end the teardown after the save header.
- `heroWindow::RestoreBackground` (window.cpp, adopted 2026-12-05 for
  100%, removed 2026-12-14 by the era review):
  `HOMM3_RELEASE_VERIFY(background != NULL)` before the delete raised the
  body from 174 to 184 IL tuples so that `heroWindow::Close` kept retail's
  call. The entry guard written `if (background == NULL)` costs 176 and
  keeps the call without any added statement: Close and RestoreBackground
  are exact, the /Od body is unchanged. No lever remains.
- Map editor hero `initializeTraitsTable` (src/Editor/Hero.cpp, adopted
  2026-12-05 for 100%): `std::bitset<3> gameVersions;` default-constructed
  instead of `gameVersions(0)` (no native record of the initializer; the
  `unsigned long` constructor is a 95-tuple charged site), and a plain
  `assert(heroTraits.m_class < kNumHeroClasses)` (2 IL tuples, no code).
  Retail expands the class roster's `set::insert` with its result pair and
  calls `_Tree::insert` (0x42d20d): the insert needs budget 146; the
  default constructor alone leaves 145 (96.02%), the assert makes 149
  (cb 846, 99.98 -> 100%). A verify of the same bound (+11 tuples) also
  fits; a two-term range verify (cb 864) flips the skill pairs (92.61%).
  Hero's other 132 rows unchanged. Flagged for cleanup. 2026-12-06 (lane
  RL): the assert's budget held only with the edition-indexed
  `m_available[]` subscripts; with the named flags restored for the
  map-editor constructor the assert leaves 96.02%, so the bound is now
  `HOMM3_RELEASE_VERIFY`d (100%).
- `TCampaignBrief::AddBonusIcons` no longer checks the bonus frame.
  With the early return and mutable locals, removing the check drops
  Complete to 98.83%. Giving the two view modes separate branches and
  using const for the snapshots and help row restores the final
  `push_back` expansion and all of Complete's bytes. SoD 3.1 /Od
  0x4a2c10 keeps the same frame and calls. The qualifiers are inferred.
- `TSingleSelectionWindow::UpdateGameVars` no longer checks the row
  bounds in load mode. The former `begin()` and `end()` calls stood in
  for `t_save_game_header::get_player_dead()` and `get_was_human()`.
  Chinese SoD 0x678d20 calls both at 0x678ef0 and 0x678f20. The saved
  row is resolved again after the description widget runs, as Complete
  0x583833 and 0x583839 reload the index and vector. The two getters
  restore 100% in Complete without a release check.
- `type_quest::read` and `type_quest::loadFromMap` (seerhut.cpp, restored
  2026-12-05 for 100%): the closing
  `HOMM3_RELEASE_VERIFY(m_completionText.length() <= m_completionText.size())`
  removed in 4cc418e0f. Its two accessor calls are the two free root
  candidates after the third assignment that retail's split of retained
  and expanded string calls needs (25.52 -> 100%, 10.38 -> 100%; seerhut
  136/136). The invariant is weak (the accessors return the same count).
  The Mac pairs fall from 100% to 94.16% and 95.09%: CodeWarrior gives the
  discarded expression frame slots, while the calls are unchanged. No
  Dreamcast body: flagged for cleanup. Removed 2026-12-11 (lane OS): the
  two free sites stood in for readLengthPrefixedString's own charge.
  Made the inline header function it is (hero.h, the /Od SoD 3.1 body),
  C2 charges it at each read and still calls it, and both loaders are
  exact without the check.
- `type_random_map_generator::createSubterraneanGate` (rmg.cpp, 2026-12-06,
  lane FC): closing
  `HOMM3_RELEASE_VERIFY(source->getTemplateZone() != destination->getTemplateZone())`.
  Its two accessor calls are the two free root candidates behind the last
  `placeGuard` that keep `clear()`'s range erase a call in the game (nested
  budget 70 against cb 69 without them; game 98.99 -> 100, h3maped stays
  100). The invariant holds (a gate joins two zones) but nothing native
  records it: Mac 0x245600 goes from the second `placeGuard` to the
  vector's destructor. Flagged for cleanup.
- `type_AI_creature_purchaser::do_purchase` now has no release checks.
  Mac 0x30cd8 loads the stored army for consolidation. Dreamcast
  ai_player.cpp:2639 calls `do_best_purchase` in the braced loop body
  and line 2640 tests its result. The adjacent `get_purchase_value`
  uses the same named-result loop. Restoring those operations preserves
  the complete VC6 object, including the retail calls from
  `mark_town`, `buy_creatures` and `value_of_hiring`.
- `seerhut.cpp` 170/228/475: flagged budget levers (see the inventory
  above); their functions are exact and the natural forms measure lower.
  The subsequent source review below removed all three.
- `hero.h` `get_value_of_knowledge` / `get_value_of_power` `__forceinline`:
  removed by lane C3 (2026-12-04). Their only callers (philai, ai_player)
  compile to identical objects as plain in-class inline accessors, and so do
  all 73 units that include hero.h; no native evidence asked for forced
  inlining (the Dreamcast out-of-line copies at 0x037dcc/0x037dd4 are
  ordinary emitted inlines).

- The x87 ordering workarounds are gone. `CombatMonsterEvent` and
  `get_frenzy_value` originally assigned a temporary inside the divide.
  The subsequent `quotient` template added a zero offset, and the
  `checked_quotient` macro checked the operands. Grouping the floating
  casts alone matches both Windows builds across all nine divisions.
  See [the VC6 comparison](../vc6/regalloc.md#parentheses-on-floating-operands-2026-12-18).
- `TScenarioPropsGeneralPage::OnOK` (campaign editor, restored 2026-12-05
  by lane HG for 100%): `int scenarioIndex = _m_scenario;` before the old
  campaign is read, used for its `getScenario` only (the pre-cleanup form).
  Retail has the document in ECX and the index in EAX there; the direct
  member read gives EAX/EDX (99.92%), the getter 91.07% (budget). Using the
  local in the prerequisite loop too measures 97.82%. No native record for
  the campaign editor: flagged for cleanup.

- `TEditCrossoverScenarioOptionDlg::OnInitDialog` (campaign editor,
  restored 2026-12-05 by lane HG for 100%): the scenario loop names the
  region count in its body and breaks on it (the pre-cleanup form). Retail
  loads the count into a register for the entry test; the for-condition
  spelling compares memory (99.26%). No native record: flagged for cleanup.

- `TGameMap::_TImpl::_TImpl` new-map constructor (map editor 0x41f21d,
  restored 2026-12-06 by lane RL for 100%): THeroTraits names its two
  availability bytes `m_availableInOriginal`/`m_availableInExpansion` again
  and the constructor selects one through a `bool THeroTraits::*` before the
  loop (the pre-cleanup form). Retail computes setge + 0x38 once and tests
  `[eax+ecx]`; the edition-indexed array measures 98.37%.
  Disposition (lane FY3, 2026-12-12): recovered source, flag dropped. The
  value retail hoists is the member's offset (0x38 + setge), which a
  pointer to member is and an index is not (an index hoists 0 or 1 and
  leaves 0x38 in the address), and the map-file constructor (0x41f350)
  keeps the same value in its version parameter's slot; it takes the same
  member pointer (96.78 -> 98.29%).

- `TMainFrame::OnCreate` (campaign editor 0x427290, restored 2026-12-06 by
  lane RL for 100%): the average width is read through
  `const TEXTMETRIC& metric = textMetric` bound after the pane query. It
  may be the original spelling; no native record decides it. The direct
  member read measures 92.62%. Flagged for cleanup.

- `MainMenuHandler` in Complete at 0x4fb710 still binds
  `const int& hoverRef = hoverID`. The two CD message temporaries then
  share a slot at `[ebp-0x20]` in a 0x14-byte frame. Comparing the ID
  directly gives a 0x24-byte frame and 93.48%. Chinese SoD 3.1 at
  0x5a1501 compares the ID directly. English SoD 3.0 at 0x4fb980,
  3.1 at 0x4fc1c0 and 3.2 at 0x4fbda0 already have Complete's frame
  and instructions. The binding is a reconstruction aid. The original
  cause is unknown. See the [stack allocation experiments](../vc6/regalloc.md#the-last-created-memory-local-does-not-join-an-earlier-bin).

- `TThievesGuildWindow::SetupThievesGuild` no longer needs any of its
  eleven checks. Chinese SoD at 0x6fe080 stores 284 and 66 as the first
  two layout constants. The eight column centers are `284 + i * 66`.
  Subtracting half the width of each widget gives the observed offsets
  260, 258, 251 and 255. The skill rows start at 396 and advance by 11.
  VC6 folds the offsets at /Od. In Complete, writing the centered
  positions this way also reproduces the vector insert expansions.
  Constant left edges give 98.15% after the last three checks come out.
  Centering the widgets gives 100% in both builds.

- `TCampaignMapWnd::initialUpdate` (CampaignMapWnd.cpp, h3ccmped, lane
  CC3 2026-12-07 for 100%): the three image names copied to locals before
  their GetBitmap816 calls are the source (a copy takes EAX without
  advancing the rotation); they add 15 to the root cost, and the window
  that keeps the first TRuntimeError string constructor inline and the last
  TResourcePtr operator= out of line is 660..665. Two cost-only spellings
  bring it to 664: the `scenario`/`color` loop indices declared ahead of
  their loops and `!image.get()` for the four null checks (the editor
  otherwise writes `== NULL` 58 to 1). Hoists alone 86.59%; 99.74 -> 100%.
  Flagged for cleanup.

## Removed inline-budget probes and duplicate helpers

The three closing quest assertions compared a string's `length()` with
its `size()`. They supplied two calls to VC6's inline estimator without
checking a game invariant. Removing them leaves the native string reads,
assignments and full-expression destructor order intact. Under VC6 the
base quest's `load` measures 25.52%, `loadFromMap` 10.38% and the skill
quest's `doProgressDialog` 88.95%. Their earlier exact measurements are
historical. The retained versus expanded string and allocator calls are
still open. On 2026-12-05 the base quest loaders' check was restored
because it makes both exactly 100% (see the release-check list above).

The skill quest now reads its text row through the same `get_quest_text()`
member as the other quests. Its `setDefaultText` measures 49.31%. The
earlier duplicate added two locals to change the inline decision at the
second string assignment. Mac's counterpart at 0x165390 and the Windows
row selection have no second operation to recover.

`town::BuildBuilding` calls the canonical `update_full_building_mask()`.
The duplicate's downcast to a derived access type had no corresponding
game object. Dreamcast town.cpp:2087 copies the mask before the loop. The
Windows rebuild measures 99.58%.

`SetHeroContext` and `DrawSwapWin` use the full-screen `UpdateScreen()`
that Dreamcast identifies. Both Mac callers expand the same arguments
before calling the rectangle overload at 0x20df2c (0x0186d8 and
0x1a61c0). As an in-class forwarding overload that call left
`SetHeroContext` at 96.65%, `OnWidgetDeselect` at 88.95% and `IsLeftHero`
without a body. Lane GM2 declares the full-screen form as the rectangle
function's default arguments (`winmgr.h`): the caller then carries the
four argument tuples and no extra inline candidate, which is the cost
retail's expansions of `DrawSwapWin` need (52..64; 55 against 47). All
three functions are exact, the eleven full-screen calls that were still
written out are `UpdateScreen()` again with identical objects, and the
other callers keep their bytes. `heroWindow::RestoreBackground` again calls the bitmap
destination overload identified by Dreamcast window.cpp:686 and Mac.
The resulting VC6 expansion into `heroWindow::Close` scores 0.00%:
`RestoreBackground` costs 174 IL tuples, one below the 175 limit under
which VC6 saves an ordinary body for expansion, and retail's call needs
175 or more. Dreamcast's body is the console's full-screen variant and
its scopes are unbraced, so no native record names the missing tuple.

The combat mouse-direction ratio no longer uses a volatile numerator.
Mac retains the horizontal and vertical float conversions in the nonzero
arm. In this checkout the delinker supplies a lexical name at 0x474a00
while VC6 emits the decorated member. Pairing those symbols in a copy
of the comparison object gives 98.45%.

`game::SetupPuzzlePieces` again divides using its two Dreamcast float
locals (98.96% Windows). `philAI::GetTurnAIVars` no longer assigns its
numerator to a dead local inside the division (97.87%).
`GetBitmapResourceSize` walks the index list until it finds the bitmap.
The loop's unused counter and its decrement are gone (96.77%). 2026-12-06:
the walkers' shared step is the inline `nextArchive(archive, remaining)`
helper; this function discards its result, which reproduces retail (100%)
as ordinary source. 2026-12-14: SoD 3.1 /Od (0x644460, 0x63f7e0, 0x6430b0)
writes the step out in every walker (`++archive; --remaining;`); the
helper is gone and all three stay exact.

The unsigned `TAbstractFile` interface removes all four speculative
`HOMM3_RELEASE_VERIFY` checks from `game::Save`. The four bool results
are compared with `false`. All eighteen short-write returns remain
unbraced as in Dreamcast. This preserves the two out-of-line
`save_vector<type_point>` calls in Complete, and the same source
reproduces SoD 0x541900. With all four checks the optimized body scores
89.63%. The checks have no effect on SoD's instructions.

The main menu compares its hovered widget ID directly (93.48%).
The artificial reference to the menu local was removed.

Town growth reads `generator_bonus` directly again (lane GM2, 100%). The
inventory above listed that read as a bypassed helper call; it is the
recovered form. Retail narrows the load to a word, which a member operand
gives and the by-value `long` accessor Dreamcast proves cannot (97.89% with
the call or a short local receiving its result). The term is Complete-only,
so no native body shows a call at this site; Dreamcast's `town.obj` never
references the accessor (only `townmgr.obj` does); Mac 0x1b55cc loads the
full word in either spelling. The castle constructor again
calls the empty Complete cache hook named at Dreamcast line 8256 (99.97%).
Both CodeWarrior objects compile; unresolved references prevent comparison
of those two full functions. GiveArtifact's Mac owner reload after the
component call computes the row without the negative test in get_player,
and 0x103f74 reads the human byte directly; the IsHuman body is in game.cpp.

The map editor again uses the existing link-ID helper for a visiting
hero (77.02%) and the timed-event setters for both computer and human
flags (95.65%). Loki names the computer setter; Complete adds the human
flag in the immediately preceding slot. The campaign constructor reads
its initialized type through getNumScenarios (98.63%). All four retained
hero attributes use setBRetained (84.07%).

The three campaign option writers use the public option and choice getters.
Their editor scores are 97.51% for bonuses and 82.47% for each choice
writer. The normalized target used anonymous-namespace hash names while
VC6 emitted original file-qualified local names; pairing the corresponding
25 names on a disposable target copy gave the three measurements.

The map editor now serializes rumor counts, town event counts and secondary
skills with the Loki scalar casts (96.12%, 98.84% and 99.95%). Monsters clear
their two reserved bytes with Loki's fill_n; with the artifact written
through `writeValue` at its edition width (retail's parameter-home store)
the fill expands as in retail (78.46% -> 100%, lane HG 2026-12-05). The drawing pass clamps its first road row
with max (99.98% then); `TMapEditWnd::_drawMap` is exact in this form and
carries no flag, so the inventory's entry for it is resolved. The treasure dialog converts the unsigned quantity to
its signed %d argument before constructing the CString (99.72%). Both
portrait pages keep their rectangles beside the client DC and release the
DC before applying the portrait; no separate rectangle scope is needed.

The map-editor constructor computes +0x38 plus the expansion test once at
0x41f2dc..0x41f2e8 and indexes that edition byte at 0x41f2fe. An
edition-indexed `m_available[kNumMapEditions]` array measured 98.37% with an
edition enum (a bool index 95.08%); the flagged member pointer over the two
named bytes is exact and was restored (see the row above).

The map editor writes hero customization flags directly to the bool stream
operator (99.69%). Its victory writer uses the edition-specific scalar
widths and separate quantity slots (99.97%), fetching the resource
quantity after writing its resource type. A fully cast-only spelling
measured 98.00%.


## Wagon setter and caller

Dreamcast attributes the five resource-wagon stores to MapCell.h:1177–1181.
Mac expands the same stores in `randomize_wagon` at 0x0d6778–0x0d67c4.
Both setter overloads now have one definition in `mapcell.h`.
The original case scopes in `game::RandomizeEvents` hold six locals.
Both lith arms read the object's index again after recording the cell.
The corresponding Mac load pairs are 0x0d7a7c/0x0d7ac0 and
0x0d7b98/0x0d7bdc.

Windows retains one call to the resource overload at 0x4c1ecf and one
to the artifact overload at 0x4c1efe. VC6 still expands the resource
overload in the reconstructed caller and emits no standalone copy of
its 39-byte retail body at 0x4c2360. The artifact overload still emits.
The combined source measured 93.44% for `RandomizeEvents` against its
93.69% banked MAX. The linked resource body at the preceding revision
reproduced all 39 bytes. The missing Windows inline decision remains open.

## Dispositions revisited (lane E3, 2026-12-04)

`TTimedEvent::read` stores the human and computer flags directly again
(h3maped 97.66% -> 100%). This is not a steering choice. Loki's reader is
the non-member `operator>>` (0x08186094), which has to use every setter.
Retail's is a member, and it writes its own members in place: it reads the
resource quantities straight into `_m_resourceQuantities` (0x4c02e6) where
Loki reads a local and calls `setResourceQuantities`. The inline budget
gives the same answer independently: retail expands the bitset proxy's
assignment inside `setBApplyToPlayer`, which needs at most 9 depth-1 sites
remaining at the loop; the three flag-setter sites make 12.

`TGameMap::_TImpl::_writeHeroSettings` writes its twelve flag bytes through
`writeValue` again (h3maped 99.69% -> 100%, and the retained
`bitset<70>::operator!=` at 0x42bf49 with it). `writeValue`
(include/Editor/RawStreamWriteValue.h) is the editors' existing by-value
scalar writer; the same image's quest writer (QuestLocation.cpp) uses it
for the same job, so calling it here adds no device. The arithmetic is
b681c8ad3's: a `writeValue` site is free to the root, a vetoed
`*pOStream << flag` keeps its 71 charge, and retail's out-of-line
`operator!=` needs budget / sites >= 75 at the spell comparison.

`THeroPrototype::TSecondarySkills::write` writes each pair through
`writeValue<signed char>` again (h3maped 99.95% -> 100%), on byte evidence:
retail stores both bytes to one home (`[ebp-0x1]` at 0x44a331 and
0x44a346), where two cast temporaries of one block take `[ebp-0x1]` and
`[ebp-0x2]`. A by-value parameter is one home per expansion. A single byte
local assigned twice gives the same bytes and is the less natural reading.

`TGameMap::_TImpl::_placeNewObject(TTown)` has the visiting hero's
link-ID loop in place again (h3maped 77.02% -> 100%): in place by proof,
not a bypassed helper. Retail expands the loop at exactly one site
(0x42739d) while every sibling, and the town's own second site 0x4273e2,
calls `_assignUniqueLinkID` (0x426fad). No call of that helper gives this:
past the /O1 candidate limit (cb 132) both sites stay calls, and under it
(cb 123) the post-substitution veto reverts both copies (weighted total 30
against 12) because the two sites differ only in nested budget, which
refuses no child. The solver finds no fit; `_makeLinkIDUnique` there stays
a call as well. The loop reads the link map through a const handle
reference, the form the function already uses for its bookkeeping; the
earlier `pConstThis` view is not needed. Loki's RoE build has no link IDs.
This is a judgment the owner can reverse.

`TGameMapHeader::_writeVictoryCondition` writes the switch's scalars
through `writeValue<T>` (h3maped 99.97% -> 100%). Retail stores each of
them to the dead version parameter's home (`[ebp+0x10]` at 0x43af75,
0x43afa0, 0x43afc2, 0x43afde); the scoped scalar locals that stood in for
the by-value parameter put the creature quantity in the data parameter's
slot.

## Brace forms for the inline budget (lane FA, 2026-12-06)

- `NewSMapHeader::Save` (game.cpp): resolved (lane P6, 2026-12-14). The
  whole SoD 3.1 /Od body (0x54ad60) - every status stored in `count`, a
  const_iterator over the setup records and the name written through
  `type_quest::writeText` - is exact in both builds; the thirteen-store
  lever is gone.

`TTownDistanceLess::operator()` (RandomGeneratorPropsDlg.cpp, h3maped
82.88% -> 100%) declares its displacement point and assigns it for both
towns. The match itself comes from source: each town's object is a named
reference (`layer.getObject(id)`, then `obj.getTriggerLoc()`), as the map
validation and quest dialogs read their trigger cells, which keeps `rhs`
in EBX from entry and frees both parameter homes. The flagged part is the
declaration: initializing the point from the first town's anchor gives
97.12% (the first returned location is not shared with the second).

`TScenarioOptionsBonusDlg::OnSelChangePlayerCombo` (campaign editor
ScenarioPropsStartingOptionsPage.cpp, h3ccmped 97.14% -> 100%) binds
`CListBox& bonusList = _m_bonusList;` between the old town type's
assignment and its test, and reads the list through it. Retail keeps the
inlined getter's `-1` arm and the test apart (`or ebp, -1` / `cmp ebp,
-1`); VC6 folds them whenever the two statements are adjacent
(behavior-catalog D12b). Which statement the original had there is not
known: the binding is the one measured form that costs no instruction.

## Banked through a temporary include (lane HL, 2026-12-07)

`initialize_game_data` (initialize.cpp, 96.06%) and `army::do_attack`
(army.cpp, 99.96%) are exact only at certain declaration-handle offsets
(docs/vc6/handle-period.md). One unused header included in the unit
reaches the window: ten headers do for initialize, five for army. No
evidence names one: none changes the object beyond the function's
registers, retail's objects run the same initializers as ours, and
Dreamcast's line tables name no header outside our closures. The notes
beside the two functions list the windows and the headers.

MAX is keyed to the function's own token hash, so each was banked once
from a commit that includes a fitting header (`castle.h`,
`combatwindowchatedit.h`), and the following commit removes the include
again. MAX stays 100 while CUR returns to 96.06 and 99.96 until the units'
real declaration counts are recovered. This replaces lane OA's two flagged
includes.

2026-12-11 (lane OK): `initialize.cpp` includes its own `initialize.h`
instead of the carcass's commented-out include and local redeclaration of
`initialize_game_data`, and the claim sits on the definition (a reviewed
`va-order-placements.tsv` row: VC6 emits the static mask helpers after
their caller). With that, `initialize_game_data` is CUR 100 with no extra
include; `army::do_attack` is unchanged.

## Options pointer re-read in setMap's setPlayer arm (lane OM, 2026-12-07)

h3ccmped `TScenario::_TImpl::setMap` (Campaign.cpp, 96.73% -> 100%). The
arm that repairs an unplayable bonus player assigns
`static_cast<TScenarioOptionsBonus*>(m_pStartingOptions.get())` to
`pBonusOptions` again before `setPlayer`. C2 folds the load into the
bonus-branch entry's (no instruction), but the arm becomes a second
definition of the options pointer, which raises its coloring priority above
both bonus loops' indices: ESI for the options pointer and EDI for the
indices, as retail has it. The state is a one-point priority tie
(`vc6 states --with prio=16:1`), and no natural spelling reached it in
about 3,000 compiled variants (setMap's notes list them). Cleanup target:
a source form of the bonus branch that gives the options pointer the same
weight without the redundant assignment.

## Fitted local names for CampaignDoc's wait-cursor funclets (lane OD, 2026-12-07)

h3ccmped `TCampaignDoc::loadScenarioMap`, `exportScenarioMap`,
`OnRefreshScenarioMaps` and `OnExportScenarioMaps` (CampaignDoc.cpp; each
100% before and after). The `CWaitCursor`'s inline constructor and
destructor never store it, so only its unwind funclet names a frame offset,
and VC6 takes that offset from a walk of the scope's local names
([eh-cleanup](../vc6/eh-cleanup.md), "A funclet's frame offset for an object
the body never stores"). MFC's `wait` and the tree's other names give
[ebp-0x10], [ebp-0x10], [ebp-0x4] and [ebp-0x4]; retail has 0x30, 0x28,
0xc and 0xc in every campaign editor build from AB 2.0 to the 2003 Buka
recompile, so the source fixes it. IL handle shifts k = 0..63 (uniform and
at five positions), the phase flag and C1XX heap pads 0..10240 leave the
offsets unchanged. The fit: the cursor is `hourglass` in all four, the split
position of loadScenarioMap is `index`, and the two directory scans keep
GetCurrentDirectory's result in `DWORD length` (the map editor's
getAutosavePathName idiom) and name the last index `last`. Adding a local
instead of renaming one in loadScenarioMap moves a nested funclet
([ebp-0x74] -> -0x78); a buffer pointer local moves OnExportScenarioMaps'
registers (99.46%). No native record names these locals. Cleanup target:
the original names, from any build with symbols or local debug data.

## External overview window restored (2026-12-18)

Dreamcast exports `?overWin@@3PAVTOverviewWindow@@A`. The Android
dynamic symbols also publish `overWin` and `overviewBank`. Earlier
`game::Overview` source required one file-static pointer for the mine
owner load at 0x51ebc8 (99.98% to 100%). The Chinese SoD 3.1 frame
recovered in 4212eb7be now permits both external definitions. The
load still addresses [edi+esi]. Both storage classes give the same
158 COFF contributions, including `overWin` at .bss+0x84 (0x69cc3c).
Only the external spelling agrees with the native symbol evidence.

Chinese SoD 3.1 reuses one title counter at [ebp-0x4c] in
`SetupNewOverviewType` (0x5d7e97, 0x5d7f20 and 0x5d8008). Declaring
it before the first loop also puts it in scope for the hero and town
loops in standard C++. All 15 Complete routines and both Chinese
bodies (628 and 287 instructions) match.

## AI_value_of_event returns long

Dreamcast types the three-argument overload `long`. In the SoD 3.1 jump
table, `?AI_value_of_event@@YAJPBVhero@@Utype_point@@AAJ@Z` hashes to
1137, inside the 1135..1137 interval for 0x5e90e0. An `int` return gives
1386. With the return type restored, six floating-point returns still
passed through `int`, costing 1877 tuples. VC6 then expanded
`ValueOfPowerSchool` in Complete at 0x528040 (98.48%). Converting each
value directly to `long` saves those six conversions and restores both
functions to 100%. The individual appraisal helpers retain their
Dreamcast return types.

## Resolved — obstacle placement in the game and map editor

The two loop counters in `t_abstract_random_generator::place_obstacle`
are inferred as `int`, like the zone indices in `type_map_def::find_zone`
and its destructor. Mac 0x235b9c and Chinese SoD 0x6027d0 +0x159,
+0x1a3 and +0x3c5 compare them as unsigned. In all three comparisons
the right operand is already unsigned (`sizeof` or `vector::size()`).
The tests therefore leave the declared counter type open.

With unsigned counters, removing ten pairs of braces grew the Complete
code section from 1,344 to 1,424 bytes. Correcting the object and terrain
types alone had the same result. With ordinary int counters the unbraced
loop retains the bitset expansion in `getBCellPassable` and all 862
sections of the game object agree in payload, symbols and relocations.
The map editor and Chinese SoD also match. Explicit comparisons of each
negative Boolean test against false and both pointers against null also
matched the game, so the exact bytes do not establish the spelling.

The three populated vectors hold each candidate, anchor and weight. A
fourth vector of object types has no users, but its construction in SoD
at 0x6028f3 and Mac at 0x235b84 and its cleanup on both exit paths rule
out deleting it. The generator and the map keep their separate by-value
lookups (Mac 0x235a78 and 0x235fc0). Height is read before width at
0x235c20 and Complete stores the bottom before the right edge at 0x537587.

## Bare flag reads in isObjectEntrance and isConnectionVisited (lane MR3, 2026-12-10)

`TRmgMapItem::isObjectEntrance` and `isConnectionVisited` (rmg.h). The /Od
SoD 3.1 bodies (0x5ffb70, 0x613370) convert the bit to bool with an
explicit compare (neg/sbb/neg); `!= 0`, `!!`, `0 !=` and `!= 0U` are all
byte-identical there, and the bare read is not (it emits no conversion).
Every compare spelling, and an unsigned char result, moves the map
editor's buildRoadCostMap 100 -> 99.06 (isObjectEntrance: the operands of
the last expanded cost store's bitfield merge swap) and the game's
createShipyardConnection 100 -> 97.61 (isConnectionVisited: the expanded
getRmgGuardValue takes other registers); the inline decisions are the
same. The bare read keeps both exact, so it is a codegen-only device. The
other four flag queries take the /Od compare, neutral in both images.
Cleanup target: the caller-side source that gives the /Od compare the
same register outcome.

## townManager::DoSkeletonTransformer braces, game::SetupDynamicStuff (lane FA, 2026-12-11)

- **`townManager::DoSkeletonTransformer`** (game `0x5d2f90`, resolved
  2026-12-19). Dreamcast lines 5709–5715 support single statements in
  the two army-selection arms and a braced strip override. Chinese SoD
  0x6ecbe0 clears the army pointer at +0x24, checks `srcStrip` for null
  at +0x67 and compares it with `garrisonStrip` at +0x7c. Mac 0x1cfdd0
  checks the same two conditions. With `town::occupyingHero` now a
  `THeroID`, the unbraced arms and an explicit `srcStrip != NULL` emit
  the same Complete object as the former braced source, apart from the
  COFF timestamp. The implicit truth test instead grows `Main` from
  6,608 to 6,864 aligned bytes. The pointer test is proven. Its spelling
  is inferred.
- **`game::SetupDynamicStuff`** (game `0x51bd50`, `src/Game/overview.cpp`):
  `row = 0` at the declaration and one function-scope `iLookup` for both
  branches. They replace the earlier unflagged levers (the same initialiser
  and `curButton` counting the cleanup loops), now that the body follows the
  /Od SoD 3.1 one; the three addresses they order are `[top + row]` twice
  and the skill byte's `[hero + lookup]`.

## kCustomizeGenderCheckStr's spelling (coordinator, 2026-12-11)

- **`kCustomizeGenderCheckStr`** (map editor `src/Editor/MapEditorText.cpp`,
  `0x005a05bc`): row 15 labels `IDC_CUSTOMIZE_EXPERIENCE_CHECK`, so the
  accurate name is `kCustomizeExperienceCheckStr`. No native spelling
  survives. Renamed, `THeroPropsGeneralPage::OnInitDialog` (h3maped) drops
  from CUR 100 to 99.98, and four other accurate spellings
  (`kCustomizeExperienceStr`, `kExperienceCheckStr`, `kCustomizeExpCheckStr`,
  `kCustomExperienceCheckStr`) do the same: the identifier feeds C2's symbol
  hashes (behavior-catalog C12). The old spelling stays, with a comment
  saying what the string labels, until a spelling with evidence turns up.

## Campaign.cpp's shared headers (2026-12-12)

- **`TCampaign::_TImpl::importText`** in `src/CampaignEditor/Campaign.cpp`
  needs the index load before the reload of `this` at 0x4069f7. After
  restoring `EGameResource`, the old iterator placement swapped the two
  loads. The crossover page reads the creature and artifact declarations
  together, then Campaign.h and CampaignEditorText.h together.
  GameMapHeader.cpp reads the bit set iterator before RawStream.h.
  Keeping these pairs and reading herotraits.h with the map reader gives
  the retail bytes and function order. Only `getHeroName` uses that last
  header. Its position is provisional. Since 2026-12-19 the file no
  longer reads `campaignmusic.h`. The constructor now gets
  `CAMPAIGN_MUSIC_DEFAULT_CUE` (0x22) from `campaignmap.h`.
  This keeps the map's own RTTI group between `TMapFileIsInvalid`'s
  and `TCreateFailure`'s, as in retail (0x94318, 0x94348, 0x94398).

## Random map request settings (2026-12-12)

- **`TMapDoc::_generateRandomMap`** (map editor, `src/Editor/MapDoc.cpp`,
  `0x4602c1`) reads the computer team count before storing the human player
  count, then reads water content and monster strength before storing the
  computer player count. Staging those reads explicitly reproduces the
  editor's sequence. SoD's game lobby uses two-argument setters at
  0x67ced0 and 0x67ce70. Using them in the editor finishes each pair too
  early, even with the read-back scope and a third pair for the map
  settings (99.63%). The six locals and their interleaving remain
  unconfirmed.

## Map header padding (2026-12-12)

- **`TGameMap::_TImpl::save`** (map editor, `src/Editor/GameMap.cpp`,
  `0x423b20`) writes 31 zero bytes after the header. The AB artifact mask
  later occupies part of that same buffer. A temporary `TMapReserved`
  gives the observed lifetime and the 0x498-byte frame. A writer paired
  with `readMapReserved` stays out of line, and a local array lasting to
  the end of `save` adds 24 bytes to the frame. The temporary's type and
  original scope remain unconfirmed.

## The 33 flagged levers against the /Od SoD 3.1 game (lane FV, 2026-12-12)

What `/Od` can decide was checked for each lever (`odbuild diff`); braces,
release checks, `int` against `long` and declaration positions that only
move handles are invisible there.

- **Contradicted by SoD, kept for 100%**: `MainMenuHandler`'s `hoverRef`
  (the /Od frame is 4 bytes smaller and compares the hover id directly; it
  also sets the dialog return ahead of `done`; the English SoD builds
  have Complete's frame, so the local is not a later addition); `NewSMapHeader::Save`'s
  thirteen stores (SoD stores every result in `count`, the two
  `saveString` results included: nine more than ours); `game::
  SetupDynamicStuff`'s `row = 0` and shared lookup; `TRmgMapItem::
  isObjectEntrance` and `isConnectionVisited` (SoD converts explicitly).
- **Dreamcast and HD both publish `overWin`**. The external definition
  now matches Complete and Chinese SoD.
- **Complete-only code**: `army::animate_missile`'s `scrolled` (SoD calls
  `heroWindowManager::UpdateScreen` there, no `ScrollTo`).
- **A native statement beside the lever**: the map editor's
  `initializeTraitsTable` regains Loki's `assert(aHeroObjType.size() ==
  kNumHeroClasses + 1)`; the class-bound verify is still needed (96.02%
  with the assert alone).
- The rest are open: the campaign editor has no unoptimized or symbol-
  bearing build, and the optimized SoD 3.0/3.1/3.2 games are second
  targets for an oracle run, not source.

## Assignments inside expressions (lane CL-ASSIGN, 2026-12-13)

Issues #226 and #222. A libclang pass over every unit of the three images
listed each assignment whose value is used (call argument, condition,
initializer, operand) and each comma or assignment-valued ternary outside a
for header. Most became plain statements at 100%; none is kept as a lever.

`campaign.cpp`'s `t_campaign_type_window` constructor assigns each plate
inside its `push_back` argument on evidence. Under `/ZI` every temporary
keeps its own frame slot in creation order: the SoD 3.1 /Od body (0x4a10c0)
gives the widget* conversion temporary its slot ahead of the
new-expression's, which only the embedded assignment produces (`homm3
odbuild diff`'s slot map is the identity; the split spelling permutes each
plate's three slots). `plate = new ...; Widgets.push_back(plate);` also
measures 99.95% in retail. The same body copies `widgetId` for the Exit
plate, so it is `widgetId++` there too (frame 0xb0, now equal).

`Hero.cpp` `THero::read` keeps each custom flag (a one-bit bitfield)
assigned in its `if` condition on evidence, not as a lever. Loki's -O0
reader (0x815f53c) stores each flag directly into the bitfield and tests the
stored bitfield, with no setter call and no test of the flag byte. Of the
forms that fit that, VC6 reproduces the game's test of the merged byte only
with the assignment inside the condition. A separate store measures 95.22%;
the setters and getters measure 96.17%.

`overview.cpp`'s generator test, `if (genClass = CREATURE_GENERATOR_1)`,
is not a lever but the original typo, now marked `Retail bug:`. The game
stores 0x11, and the dead switch arm must stay in the source because it
steers the /Ob2 inline decisions. Written as a store and an unconditional
add, the constructor measures 96.14%.

## Do-while loops kept for 100% (lane CL-DW2, issue #227, 2026-12-13)

One loop outside the archive code reads as a decompiler shape, but its
plain form loses an exact function; it carries a `FLAGGED FOR CLEANUP`
comment. Two more were first flagged here and then settled by the /Od
SoD 3.1 build (see the recheck below): `advManager::DrawShroud`'s
`do { } while (0)` is gone (the SoD body, /Od-exact and retail 100%), and
`Process1WindowsMessage`'s if-plus-do-while is SoD's own code.

- `type_AI_creature_swapper::do_swap`: settled 2026-12-14 (lane P1). The
  /Od form (`do { swap = do_best_swap(...); } while (swap > 0)`) landed
  together with `set(town*)`'s and `buy_creatures`' /Od bodies; with all
  three, buy_creatures' mask-operand order is the game's. Its remaining
  inliner shortfall is the brace lever below.
- `type_AI_player::buy_creatures` (ai_player.cpp): braces round the
  garrison assignment and the two early returns (+6 intermediate bytes,
  invisible at /Od). Without them the root is cb 698 against the 703..712
  the game's purchaser `_Destroy` expansion needs (92.69%). The SoD 3.1
  statements are otherwise exact at /Od.

## Frame-slot recheck against the /Od SoD 3.1 game and Loki (lane OD-LEVERS, 2026-12-13)

Every flagged lever was compiled at `/Od /ZI` in both its flagged and its
natural form where it has an /Od pair, reading the frame-slot map and the
declaration order as well as the instructions; editor levers were read
against Loki's `h3maped` where it exports the body.

- **Third shapes adopted, levers kept**:
  - `MainMenuHandler`: the /Od body stores `dialogReturn` before `done` in
    both arms (adopted, 100%); its frame has no `hoverRef` (4 bytes smaller,
    `hoverID` compared directly), so the reference stays contradicted.
  - `game::Save`: `MAP_HEIGHT * MAP_WIDTH * GetNumMapLevels()` (adopted).
    SoD tests heroAllocInfo's write directly, without `count` (92.77%), so
    SoD's statements are about 40 tuples under retail's window; the four
    checks stay.
- **Invisible at /Od** (both spellings give the same /Od bytes):
  `heroWindow::RestoreBackground`'s check, `findLatestCrossoverScenario`'s
  `long`, the since-removed braces in `DoSkeletonTransformer` and
  `place_obstacle`,
  and the now-restored external linkage of `overWin`.
- **Contradicted by /Od, kept for 100%**: `TRmgMapItem::isObjectEntrance`
  and `isConnectionVisited` (explicit compare), `NewSMapHeader::Save`
  (SoD stores all nineteen counts and walks the setup records through a
  const_iterator), `SetupDynamicStuff`'s `row = 0` and shared lookup,
  and (coord branch) `type_AI_creature_swapper::
  do_swap`: the /Od body stores each `do_best_swap` result in a local and
  tests it (`do { value = ...; } while (value > 0)`, as get_swap_value);
  with it, long or int, do_swap stays exact but buy_creatures, which
  expands it, is 99.59% with every inline decision already retail's.
- **Proven original by /Od** (coord branch, for the coordinator):
  - `advManager::DrawShroud`: the SoD body (0x434e60) has no `do { }
    while (0)`. It declares `baseX`, `baseY`, `cell = GetCell(...)`,
    `iCloudType = 0`, `bDraw`, `bCloudFlip`, tests
    `gbAllBlack || !(GetMapExtra(...) & giCurWatchPlayerBit)`, draws the
    stars and returns for a zero cloud type, and draws the cloud under
    `if (bDraw)`. Written so, the body is /Od-exact and retail advmgr stays
    127/127 at 100%.
  - `Process1WindowsMessage`: the do-while inside `if (IsIconic(...) &&
    !gbRemoteOn)` is SoD's own (0x59a590), so it is source, not a lever;
    the outer loop is `for (;;)` (no constant test at /Od), also 100%.
- **Complete-only**: `army::animate_missile`'s `scrolled` (SoD calls
  UpdateScreen there).
- **Editor evidence** for `TGameMap::_TImpl::save` comes from Loki's
  older save, which fills a named `signed char[31]` with fill_n in place.
  The source now has Loki's assert in `initializeTraitsTable`.
  Loki exports no body for `_generateRandomMap`,
  `TTownDistanceLess` or the gender-check string. The campaign editor's
  ten levers have no unoptimized, symbol-bearing or Loki build (the SoD
  3.1 `h3ccmped` is an optimized RTM build).

## Kept against the /Od SoD 3.1 game (lane OD-G4, 2026-12-13)

Sites where the SoD 3.1 `/Od` body shows a plainer form that drops an
exact retail function; the retail form stays, flagged at the site.

- `hero::IsWieldingArtifact`'s slot loop reads `get_artifact(slot)`; the
  /Od body reads `equipped[slot].type` (GetLuck 94.23%,
  get_morale_description 94.99% in retail with it). The spellbook test
  takes the /Od `== whichArtifact` form without loss.
- `combatManager::find_spell_target` initialized `target` to NULL; the
  Landed (lane P8, 2026-12-14, the user's native-forms decision): both
  tests read `equipped[]`; the dips (GetLuck 94.23%,
  get_morale_description 92.02%) are in od-structure.md's state-dip table.
  /Od body declares it without a value (every switch arm assigns it).
  Resolved (lane P9, 2026-12-14): the native declaration landed under the
  land-what-the-developers-wrote policy; ValidSpellTarget (72.65%),
  InitiateSpell (96.49%) and CastSpell (97.59%) are state dips recorded
  in docs/reference/od-structure.md.

## Lane OD-G2 (2026-12-13)

- **`load_vector` (game.cpp) keeps `readValue`/`readValues`**: the SoD 3.1
  /Od body (0x562230) reads the count and the payload straight through
  `infile->read`, as every other loader in game.cpp and mapcell.cpp now
  does; that plain form makes the university reader cheap enough for VC6
  to inline into `game::Load` (97.92%). Flagged at the template.

  Landed (lane P2, 2026-12-14, the user's native-forms decision): the
  template reads through the stream and `readValues` is gone. Recovering
  the unsigned stream counts restores `game::Load` to 100% in Complete
  with the same direct reads.

## Native forms landed in the shared headers (lane P2, 2026-12-14)

Under the user's 2026-12-14 decision (land what the developers wrote,
record the Complete state dips) these levers gave way to their /Od SoD 3.1
forms; od-structure.md lists the dips they leave.

- `TRmgMapItem::isObjectEntrance` and `isConnectionVisited` compare
  explicitly (0x5ffb70, 0x613370). `createShipyardConnection` is 97.61%.
- `type_random_map::get_square(type_3d_point)` adds the column to the
  base first, as 0x601400 does. The direct form also matches the game
  and editor callers with the direction and passability flags at +0x28
  declared on `type_map_square`.
- `load_vector` reads through the stream (see the lane OD-G2 entry).
- `army::animate_missile` presents through `UpdateScreen` (0x47baa0)
  instead of the fixed-viewport `ScrollTo`/`UpdateCombatArea` facades,
  which are gone (no Windows image has a body for them); with
  `get_clockwise`'s reassigned direction and `do_attack`'s `group` read the
  army unit is exact.
- `TCheatCode::encode`'s `cppMin<int>` went earlier (8254bef0d).

## Lane P3 (2026-12-14)

- **`advManager::DoEventShrine` (events.cpp) keeps a discarded
  `result.c_str()` and `get_secondary_skill(eSecSkillWisdom)`**: the SoD
  3.1 /Od body (0x51f0d0) has neither (exact at /Od without them). The game
  keeps `SetInfoFlag`'s nested `GetTeam` out of line (0x4a56b9; English SoD
  3.1 does too at 0x4a5899); the native form inlines it (94.10%). The state
  oracle asks for 2..12 free candidate sites after `SetInfoFlag` or a
  `GetTeam` cost 4..48 higher. Dreamcast's scope depths (game.h:866-872)
  give `GetTeam` an if/else body, which makes this function exact natively
  but drops `type_AI_player::buy_creatures` to 93.10%, philai's `MoveHero`
  to 95.92% and `CheckForArtifactWin` to 99.75%; with it the /Od form of
  `buy_creatures` (no `maskPtr`, shared counter) stays at 92.69%.
- `advManager::CombatMonsterEvent` divides the converted army value by
  `combatValue` directly. Parentheses around the dividend preserve
  Complete's load order and SoD 3.1 /Od's `fidiv` (0x526fd0). Neither
  the offset helper nor the operand check is needed.

## Inventions audit against the SoD 3.1 jump table (lane P12, 2026-12-14)

- Removed `game::getGameVersion`. The hero, quick hero window and
  sacrifice window now read `iGameType` directly where applicable
  (SoD 0x5f3640 and 0x64f090). The recovered quick hero window constructor
  matches both games without the accessor. The saved-game header's
  getter belongs to a different class and remains in use.

## Era review, lane R2 (2026-12-14)
Map, town and campaign files, every function read.

Fitted forms removed with exact functions in both builds

- `TTavernWindow::WindowHandler` now counts backpack and equipped artifacts
  through `current_hero` as at SoD 0x6f3a60. The [private tavern and
  guild state](../reference/link-layout.md#private-town-screen-state)
  restores Complete's register allocation with this receiver. The
  unproven private names remain flagged.
- `town::HasBuilding`'s braces around the first return (Dreamcast's line
  table shows an unbraced arm; SoD /Od is identical either way). Removed
  2026-12-14 on the user's rule; two callers dip in Complete (state work).
- `TCampaignBrief`'s widget ids were split into a second enum to move the
  constructor's reload of `this`; one enum now.
- `game::SetupNewOverviewType` wrote eight message fields in Complete's
  store order; it constructs the message and sets four, as SoD 0x5d7cd0.
- `advManager::DispatchEvent`'s `resources[GOLD] += -1000`.
- mapcell.h's unused `struct tagRECT;`.
Fitted forms found and left, each with its measured cost beside the code;
none of them carries a `FLAGGED FOR CLEANUP` comment yet:
| Form | Where | Native form | Cost of the native form |
| --- | --- | --- | --- |
| braces around each checked `return -1` | mapcell.cpp `readTownData` | unbraced, as `readTreasureData` | 91.47% (inline budget) |
| every single statement braced | customcampaign.cpp `completeCurrentMap` | unbraced, as its neighbours | two inline decisions |
| `cell` local in the garrison pass | overview.cpp `TOverviewWindow` constructor | SoD tests the map cell directly | 98.99% |
| locals named for register choice | overview.cpp `game::ProcessIconSelect`, `TOverviewWindow::DoRollover` | SoD 0x5d9210, 0x5dc260 (one shared index local, no `top`) | not measured as a whole |
| `operator==(string, string)` and a `for` in place of `while (j--)` | mapcell.cpp `set_base_type_ids` | SoD 0x5acc80 | 99.89% |
| nested `OppositeDirection` call | findpath.cpp `build_combat_path` | SoD 0x52fe6d keeps it in a local | the copy expanded in `FindCombatPath` 76.40% |
| in-class body moved behind the class | customcampaign.h `SCampaign::setCheater` | in-class beside `isCheater` | `t_crossover_options::getText` moves |

## Era review, lane R1 (2026-12-14)

Read of ai, ai_player, ai_tactical, ai_combat, philai, game, initialize,
newgame, exec, global and gamecontext as a period programmer. Forms that
neither build's native evidence supports and that Complete's bytes still
need are flagged where they stand; forms that turned out not to carry any
bytes were removed.

`philAI::GetTurnAIVars` and `type_AI_spellcaster::get_frenzy_value`
no longer use `HOMM3_CHECKED_OPERAND`. Parentheses around the converted
dividend give Complete's load order (97.87% and 98.98% to 100%) and
keep SoD 3.1's `fidiv` at 0x5e87a1 and 0x470d94. See
[the VC6 comparison](../vc6/regalloc.md#parentheses-on-floating-operands-2026-12-18).

Three `game.cpp` changes on 2026-12-18 match both the unoptimized
Chinese SoD 3.1 bodies and Complete.

- `game::saveString` no longer needs the release check, as described above.
- `game::game` passes the complemented player mask straight to `fill_n`
  at 0x557c80. Using the first element's address for each range preserves
  the expansion of `bitset<8>::flip` (96.70% to 100%).
- `game::LoadMap` assigns the artifact mask directly and clears skills
  with `fill_n`, as at 0x547be0. Walking the edition-specific hero and
  artifact ranges with `THeroID` and `TArtifact` preserves Complete's
  vector cleanup calls (91.72% to 100%). The enum types are inferred.
  Neither binary distinguishes these signed indices from `int` alone.

`combatManager::AICheckRetreat` no longer needs the quotient template.
Direct division with both float casts parenthesized matches SoD 0x448300
and keeps Complete's fight-value multiply from memory. The old checked
division put the multiply's second operand in ECX (99.56%).

Re-measured and kept: `type_AI_player::buy_creatures`' braces (92.69%
without them, also with `bool is_free`); `calculate_demand`'s
`resourceTotal = resourceTotal + x` (95.70% with `+=`; both spellings are
the same /Od body, so Complete decides between two natural forms);
`RandomizeEvents`' `(extraInfo & 0xfff) == 0` monster test (99.54% as
`monster_info.qty == 0`, same /Od body).

Removed because they carried nothing (both builds unchanged): the `register`
keyword on `cast_spell`'s `spell_power`; `static_cast<unsigned char>` round
bool results in `AI_value_of_combat`, `ValueOfGenerator`, `value_of_town` and
`NextPlayer`; `type_creature_source::is_free` as a byte ("as bool,
buy_creatures stops inlining this constructor" no longer holds); the braces
round five lone returns in `split_armies` and four town arms in `NewMap`;
`SaveHeroPool`'s unsigned index; the explicit `__fastcall`/`__cdecl`
keywords in game.h, game.cpp and philai.cpp; `__cdecl` on
`MaxBuyableCreatures`; include lines hoisted ahead of va.h in newgame,
philai and ai_player (object symbol tables unchanged).

Cross-lane, not changed here: `ECombatAction` (cmbtmgr.h) holds five of
the thirteen action codes and command.cpp and ai.cpp define the others as
file-local `static const int`, by their own comments because the full enum
moves `combatManager::GetCommand` (99.95%) and `game::TransmitSaveGame` by
declaration count. The period form is the one enum in the header.

Later the same day (coordinator's instruction, lane R2's finding):
`game::GetTeam` takes the braced if/else Dreamcast records (game.h:865-873;
one /Od body either way), and `advManager::DoEventShrine` loses its lever (the
discarded `result.c_str()` and the `get_secondary_skill` call; the Lane P3
entry above): it is exact in both builds as SoD 0x51f0d0 has it. The cost is
state: `type_AI_player::buy_creatures` 92.69% and
`VictoryConditionStruct::CheckForArtifactWin` 99.75%
(docs/reference/od-structure.md). `buy_creatures`' flagged braces stopped
mattering with that (92.69% with and without) and are removed, so that lever
is gone as well.

## Gate hygiene, lane P13 (2026-12-14)

- Removed the extra spell locals and loop-scoped guild counters in
  `town::initialize_spells`. A `SpellID` counter gives Complete the
  expected bitset expansion with the four SoD locals in their original
  order. Both bodies are exact.
- **`advManager::CombatMonsterEvent` (events.cpp)**: the checked dividend
  described above now carries its `FLAGGED FOR CLEANUP` note.
- **Town screen globals in `townmgr.cpp`**. Eleven private names fit
  Complete's `.bss` order. Calls and data references identify their roles
  in recruitment, the tavern, the guild, the blacksmith, the shipyard and
  town selection. Four more fitted names model two eight-byte gaps with
  no known readers. The three explicit zeroes after `townCheat` occupy
  another twelve bytes in definition order regardless of spelling. See
  [the Windows layouts](../reference/link-layout.md#recovering-the-town-screen-declarations-from-two-windows-layouts)
  for the evidence and the limits on recovering the original spellings.
- **cspriteframe.h's Draw facades in class** (c9883d58c, two
  order_placements rows): kept in class against Dreamcast's out-of-class
  lines 147..200 because behind the class h3ccmped's
  `TCampaign::_TImpl::importText` swapped two loads. Later header edits
  moved importText to 99.99% either way (era review R3), so the in-class
  placement protected nothing: the facades are back behind the class with
  Loki's default arguments, and the rows are gone.

## Lane P22 (2026-12-14)

Levers that gave way to the /Od SoD 3.1 form with the function exact in
both builds:

- **`game::SetupDynamicStuff`** (overview.cpp): `row = 0` and the shared
  function-scope `iLookup` are gone. With the rest of the /Od shape (the
  backpack count at function scope, no unread title tables, the skill level
  read from `SSLevel`, the army rows' y as `monsterY[item] + 27 + row * 116`)
  Complete keeps its bytes without them and SoD 0x5d3b00 is exact.
- **`TOverviewWindow::TOverviewWindow` (overview.cpp)** now tests
  `worldMap.cell(...)->objectIndex` directly in both builds. The single
  nested test in `add_generator` follows the category search in
  combatresultswindow.cpp. Wrapping that test in a block adds two to
  the VC6 inline cost and expands the last shipyard insert. Without
  the block both Complete 0x51fa40 and Chinese SoD 0x5da430 match.
- Era review R2's table: the "locals named for register choice" in
  `game::ProcessIconSelect` and `TOverviewWindow::DoRollover` are gone (both
  now follow SoD 0x5d9210 and 0x5dc260, one shared index and no `top`, and
  stay exact in Complete), and so is `build_combat_path`'s nested
  `OppositeDirection` call (SoD 0x52fde0's local landed; `FindCombatPath`
  is a recorded state dip in od-structure.md).
- **`type_random_map_generator::place_town`** (rmg.cpp) now calls
  `getNextObjectId()` as in SoD 3.1 at 0x618772. Complete at 0x544d90
  stays exact with the call. Only compiler-local label numbers change.
- **`InitializeArtifactTraitsTable`** (artifact.cpp) now tests
  `aArtifactSlotMasks[mask][slot]` as at SoD 0x48e310. Loki retains
  the id, row-size and class assertions. With those checks and the
  shared loop declarations, the game and both editors reproduce the
  loader and keep both text buffers in place.
- **`TGameTypeWindow::TGameTypeWindow`** (gametypewindow.cpp) now
  visits each widget with the single loop in Chinese SoD 0x567541.
  The [five individual rectangles](../versions/sod-3.1-chs.md#b12-resolved-with-five-separate-button-rectangles)
  seen on Mac let Complete keep its original calls inside `reserve`.

The `TSingleSelectionWindow` constructor keeps its current lookups.
SoD's twenty `(*GameText)[...]` lookups give 99.997% in Complete.
Only the SIB operand order in the portrait loop differs, and
`vc6 states` phase 1 restores it. English SoD builds compile the same
instructions as Complete.

## Voronoi ring check removed (2026-12-18)

Chinese SoD 3.1 at `0x725800` exchanges the successors' back links,
then the successors, with two calls to `swap`. Mac `0x25c184` expands
both swaps. Neither supplies evidence for the former assertion in
`type_edge::splice`.

Removing the assertion alone drops the Complete constructor at `0x5fd010`
to 83.35%. VC6 charges 52 instead of 54 for each perimeter splice and
has 115 left for a diagonal `createEdge` costing 112. Keeping the two
input pairs and the newly allocated edge pointer constant in `createEdge`
raises its cost to 116. The four perimeter expansions leave 99 for
the diagonal, which stays a call. The destructor uses an unsigned vector
index declared before the loop, as in `removeEdge` and `buildVertices`.
This retains the SoD `_Destroy` at `0x727590` ahead of the lava mask
initializers at `0x7275b0` and `0x7275d0`. All 20 Complete functions
match. The original top-level qualifiers and local spelling are unknown.

## Magic Mirror call order recovered (2026-12-18)

`combatManager::InitiateSpell` can compare the returned chance with
`Random(1, 100)` directly. Chinese SoD 3.1 at 0x69a89b keeps the result
in ESI across the roll. English SoD 3.0, 3.1 and 3.2 call the chance
first at 0x59fb51, 0x59fb31 and 0x59f1da. Complete at 0x59eeca does
the same. Mac at 0x18facc calls in the opposite order, consistent
with the two calls appearing in one comparison.

Both VC6 operands have demand 8 and cost 6. With the utility declarations
after `army.h`, the low ranks are 0xc231 for the chance and 0xf5dc for
the roll. VC6 evaluates the roll first (99.46%). Including `misc.h`
with the shared utilities gives 0xd0a9 and 0xc5b5, respectively. All 59
functions match, as does the 730-instruction Chinese body. The ranks
constrain the relative order of these calls. The precise historical
include sequence remains inferred.

### Shipyard connection bit (2026-12-18)

`type_map_square::is_connected_to_shipyard` converts a one-bit unsigned
field to bool. In Complete, selecting true or false restores the strength
load in EBX and the second value read in `createShipyardConnection`
(0x541ad0, 97.61% to 100%). Both callers keep the canonical getter.
Comparing against 1 also moves the connection flood off its exact body.
Chinese SoD 3.1 keeps the zero comparison at 0x613370. The conditional
gives only 71.79% there. No difference in gameplay is implied.

Resolved with the flags at +0x28 declared directly on the cell. The
zero comparison now gives the same optimized game and editor functions
as the earlier conditional, including both callers and their emission order.

### Building inclusion rows (2026-12-18)

`create_included_mask` (0x4ebb70) clears 44 entries, then applies the
common list and the town list in Dreamcast order (527–531). Chinese
SoD 0x588270 passes the common table directly. The same calls now
match both builds. With an `int` counter VC6 gives the helper a cost
of 67 and expands a fifth row in `initialize_game_data` (92.75%).
The four expansions at 0x4eb730 require 74–91.

Dreamcast records `type_building_id building` for the same range in
`advManager::TownQuickView`. Declaring that counter in this loop adds
seven VC6 cost units for the conversions and explicit successor.
The resulting cost of 74 restores all four Complete functions. Chinese
SoD retains all 98 instructions across the helper and its two callers.
The original local type and name here remain inferred.

### Projectile damage in CastSpell recovered (2026-12-18)

Chinese SoD 3.1 stores damage at [ebp-0x4c] in all four arms (0x69ca85,
0x69cb3e, 0x69cc37 and 0x69ccb1), each with its own death count. The
same four assignments and the direct damage calls in both fallback
messages now match Complete (0x59fe30).

With three integer Dispel indices, five addresses swap base and index
(99.9859%). Walking the full effect table twice and the combat spell
table once with `SpellID` restores all five. Both full walks start at
`eSpellSummonBoat` and skip poison. The helpful-spell walk starts at
`eSpellQuicksand`. Converting just the full walks leaves all five
differences. The domain is native. The local types remain inferred.

A passive VC6 replay puts the Bloodlust term at rank 0x18b80, ahead
of 0x184c0, where the integer loop gave 0x18240. The string field in
the Familiar message rises from 0x10222 to 0x1fe61, reversing the four
remaining operand pairs. Chinese SoD retains all 3,281 instructions
and 307 calls.

### Scenario window label lookups (2026-12-18)

`TSingleSelectionWindow::TSingleSelectionWindow` at 0x579960 uses twenty
direct `GetText` calls in Complete. The Chinese subscripts produce all
3,685 instructions at 0x66bb80 under `/Od` and 99.99738% of the Complete
constructor under `/O2`. The address byte at 0x57c440 changes from
`3a` to `17`. All 61 distinct candidate callees in the VC6 expansion
trace already match the paired Chinese bodies. See the [portrait address
trace](../vc6/regalloc.md#portrait-address-in-the-scenario-window).

### Campaign briefing include (removed 2026-12-20)

The briefing and name entry windows both compile exactly without
`campaignmusic.h` after the shared constant changes. The linked game
before post-link processing also matches its previous bytes. Neither
window uses the music table. The measurements below describe the
2026-12-19 sources.

`TCampaignBrief::TCampaignBrief` at 0x4590c0 has two assemblies that
differ in register choice and three bytes of length. VC6 picks between
them by the symbol handles of `gText` and of the class vtable modulo 64.
`homm3 vc6 states 0x4590c0 --knob handles` reports the exact one with
16, 38 or 58 more handles before `gText`, or 38 more between `gText`
and the vtable.

`customcampaign.h` used to read `campaignmusic.h`, although only
`customcampaign.cpp` and `kb.cpp` use the music cues. With the include
moved to those two sources the constructor took the other assembly.
Restoring the header there changed `game::TransmitSaveGame` instead.
At the time, including it directly from `campaignbrief.cpp` before
`customcampaign.h` restored the constructor without affecting the other
functions or their order.

## State probes of the remaining game levers (lane LEVERS, 2026-12-19)

Each lever was taken out, its function measured with `homm3 vc6 states`
and the flagged form put back. The menu and scenario window levers do not
stand for compiler state that a declaration count, the phase flag or the
inline budget reaches. The briefing constructor's state is a handle count.

### Main menu CD dialogs

`MainMenuHandler` (0x4fb710) comparing `hoverID` directly measures
93.48%. `homm3 odbuild diff MainMenuHandler` shows that form equal to
Chinese SoD 0x5a1120 apart from the binding's own frame slot.
`homm3 vc6 states 0x4fb710 --knob bins,handles,phase` on it:

- Handles: one assembly at every shift 0..63, at the top of the unit
  and before `g_cdRomErr`, `GameText`, `gpWindowManager` and
  `_Nullstr`'s `_C`.
- Phase 0 and 1 give the same bytes.
- Bins: four stack bins for four symbols, the two flags and the two
  16-byte results. No bin-first or bin-swap probe improves, so the
  results already interfere when AssignStackBins runs. The generic arm,
  laid out first, keeps its three `_Tidy` zeroing stores and its own
  `operator delete`; retail drops the stores and jumps to the other
  arm's delete.

Outside the oracle, compiled with the same source:

- Twenty single changes to the game profile keep two slots: `/Oa`, `/Ow`,
  no `/Op`, `/Oy`, `/Gf`, `/GF`, `/Gy`, `/Os`, `/Og`, `/Ob1`, `/G5`, `/G6`,
  `/GB`, `/Zi`, `/Z7`, no `/GX`, `/Oi`, `/Oi-`, `/Gs`. VC6 RTM's compiler
  gives an object byte-identical to SP3's.
- HD Android 1.1.6 exports `MainMenu` (0x37ed0c) and `bShowedMessage`
  (0x37ed15) as global `.bss` symbols, so that port defined them
  externally. External definitions of either or both, and of
  `g_lobbyLaunchTime`, leave the two slots.

The two-slot frame therefore comes from the IL, not from reachable
compiler state. Three diagnostic compiles narrowed down which IL can supply
the later address-taken symbol that the binding provides. None of these
helpers is a candidate source.

- An inline helper called in the hover test, which copies its argument to
  a local and compares through a reference to that copy, makes the
  handler exact. A memory symbol inside an expansion is therefore enough.
- The same helper called in the disk-space test, before the dialogs,
  leaves two slots. The symbol has to come after the second result.
- A helper that takes the hover ID by const reference also leaves two
  slots.

The handler's statements are the Chinese ones. After the dialogs,
Complete expands only two things: the lobby timer and the quit prompt's
text lookup (`TTextResource::operator[]`, `GetText` and
`vector::operator[]`). US Chronicles Underworld at 0x4f3200 has no timer
and still shares the slot. The Chinese bodies of the three lookup helpers
(0x41d320, 0x41d350 and 0x41fce0) have no local. The shared slot
therefore points to an address-taken value after the dialogs in the
English source. Neither the Chinese handler nor its expanded callees
show one. The binding stays flagged.

### Scenario window subscripts

`TSingleSelectionWindow::TSingleSelectionWindow` (0x579960) with the
twenty Chinese `(*GameText)[...]` lookups measures 99.99738%. Only the
byte at 0x57c440 differs. `homm3 vc6 states 0x579960`:

- Handles: one assembly at every shift 0..63, at the top of the unit
  and before `""`, `GameText`, `g_installedGameContext` and `akHeroTraits`.
- Phase: 0 gives 99.99, and 1, the captured state, gives the current
  bytes.
- Inline: every traced decision is already retail's. Real C2 at root
  costs 9150..9400, in steps of 10, gives one assembly (the current one,
  at 9266).

The portrait operands are ordered by C2's record keys, as the
[portrait address trace](../vc6/regalloc.md#portrait-address-in-the-scenario-window)
describes. Neither a declaration count nor the inline budget moves those
keys. The direct calls stay flagged.

### Campaign briefing include, measured

Without the include, `homm3 vc6 states 0x4590c0 --knob handles,phase`
finds the exact assembly only at +16, +38 and +58 handles (mod 64). These
are single points, not intervals, and they apply equally at the top of
the unit and before each cluster up to `gText`. Phase is inert. The
include adds exactly 16 handles after `gText` (0x2f1b), moving `gpGame`
from 0x10dee to 0x10dfe and the vtable from 0x11c59 to 0x11c69. A
uniform +16 shift, which moves `gText` as well, is also exact, so the
requirement falls on the handles from `game.h`'s declarations on, not on
`gText`'s own number. In the unit's include order, `game.h` reads
`DC_precompiledheaders.h`, `platform.h` and `<windows.h>` between `kb.h`
and its own declarations. A new precompiled-header boundary changes that
count, so the include needs measuring again after one. This pass found no
declaration with native evidence that would supply 16, 38 or 58 handles,
but it did not audit every header in the closure.

### Town screen names and their buckets

The eleven private names in `townmgr.cpp` fit their `.bss` buckets.
They are reconstruction, not levers, and no longer carry a flag: no
release names these cells, each name says what its cell is used for, and
a natural name that lands in the cell's slot is the best the evidence
allows. The four unread cells keep their flag, because their names claim
meanings nothing supports.
`homm3 verify bss-order --unit townmgr` lists them. Each has to hash
between fixed neighbours: the ten terrain masks and the native
`multiWin`, `castleOpen` and `blacksmithArtifactType`.

| Name | Bucket | Interval |
| --- | ---: | --- |
| `g_blacksmithBuyWindow` | 1 | before `kLavaMask` (30) |
| `g_tavernRecruit`, `g_guildDialog` | 101, 137 | `kLavaMask` 30 .. `multiWin` 180 |
| `g_guildBestStackIndices` | 204 | `multiWin` 180 .. `kRockMask` 206 |
| `g_guildBestCreatureStacks`, `g_shipyardWin` | 310, 454 | `kSnowMask` 262 .. `kRoughMask` 467, around `g_buildingInfoText` (343) |
| `g_guildBestHeroIndex` | 488 | `kRoughMask` 467 .. `castleOpen` 523 |
| `g_tavernWin` | 778 | after `g_outlinedTownObjectId` (673) .. `kSubterraneanMask` 794 |
| `g_tavernOnMap` | 951 | `blacksmithArtifactType` 850 .. `kGrassMask` 952 |
| `g_activeTownSlot`, `g_buyCreatureWindow` | 976, 989 | `kGrassMask` 952 .. `kSandMask` 991 |

No native spelling exists for any of them. Dreamcast leaves the cells
unnamed, Android addresses them relative to the program counter without
dynamic symbols, Mac reaches them through `r2` or the TOC, and the
Chinese SoD jump table lists only functions. Dreamcast names the file's
window pointers with `Win`: the global `multiWin` and the parameters
`mageWin` and `wellWin` of `SetupMage` and `SetupWell`. The shipyard and
tavern pointers follow them (`g_shipyardWin`, `g_tavernWin`; they were
`g_shipyardWnd` and `g_tavernDialog` until 2026-12-20). The `Win` forms of
the recruit, guild and blacksmith pointers do not fit their intervals.

### Campaign briefing and the precompiled prefix (2026-12-19)

Under the shared precompiled prefix (2026-12-19, [the game
project](../reference/header-boundaries.md#the-game-project)) the lever
held only while `campaignbrief.cpp` writes the prefix file itself, as
it does after `campaign.cpp`, which precompiles its own includes. A file
that reads the prefix another file wrote numbers its own symbols one
higher, and with that the constructor takes the other assembly again:
no position of `campaignmusic.h` among the 17 leading includes, none
of 30 small game headers in its place, no order of the first three
includes and `campaignmusic.h` back in `customcampaign.h` restores it.
The state oracle (`homm3 vc6 states 0x4590c0 --knob handles`) puts the
reader's extra handle ahead of `gText`; shifted there by 22 or 42 it
predicts the retail code, but the two headers with those counts
(`heroclass.h`, `tiles.h`) did not give it in a real compile.

### Name entry include (removed 2026-12-20)

`CEnterNameEdit::OnKeyPress` at 0x57cdc0 swaps the stack slots of two
saved values (`[ebp-4]` and `[ebp-8]`) when its file reads the shared
precompiled prefix; the function score does not show it, the
object comparison and the linked image do. The oracle finds the retail
slots with 9 to 43 more handles ahead of `basic_string::_Nullstr`'s
static than a compile without the shared file, so 8 to 42 more than a
reader has. The 2026-12-19 build used `campaignmusic.h` after the
other includes in `singleselectionwindow.cpp`. Its 16 handles preserved
the object layout. The window no longer needs this workaround.


## Forms still to be judged (2026-12-22)

A suspect is an odd form that has neither native evidence nor an
admission that it is there for the bytes. Each is settled by finding
evidence for it or a natural form that keeps the bytes; until then it
carries no flag. Private names chosen among natural role names for their
`.bss` position are reconstruction and are not listed.

### Game

| Where | Form | Open question |
| --- | --- | --- |
| `ai.cpp` `combatManager::ChooseBallistaTarget` | `damage = average_damage;` copied each pass, then `static_cast<long>(damage * ...)` | The comment gives only VC6's conversion timing; no native local. |
| `ai_player.cpp` `type_AI_player::calculate_demand` | `resourceTotal = resourceTotal + resource_value[i];` | The only `x = x + y` among 83 `+=` in the file; SoD 3.1 /Od has the same body either way. |
| `ai_player.cpp` `type_AI_initializer::type_AI_initializer` | braces round the single flag store | Added on 2026-12-19 with no evidence. |
| `command.cpp` `combatManager::Main` | `goto process_action;` out of the network message switch | Only scores are recorded for the flag and `do`/`continue` forms. |
| `customcampaign.cpp` `t_scenario::read` | `(flags & (1 << 0)) != 0` ... `(1 << 4)` | Replaced flagged `== 0` tests; literal masks also match SoD 3.1 (95.58% in Complete). |
| `customcampaign.h` `t_campaign_state::set_cheated` | inline body defined behind the class | The native form sits in the class beside `is_cheater`; moved because `getText` moves. |
| Enum loop counters: `customcampaign.cpp` `t_scenario::initializeCrossoverHero` (`TArtifactSlot`), `initialize.cpp` `create_included_mask` (`type_building_id`), `spells.cpp` `combatManager::CastSpell` (`SpellID`, three loops) | `counter = T(counter + 1)` | The types are inferred; an `int` counter changes Complete. |
| `gzinflatebuf.cpp` `TGzDeflateBuf::~TGzDeflateBuf`, `sync`, `overflow` | assignment in the loop condition, and `result = deflate(...), avail_in > 0` | Restored as SoD 3.1's form, but no exact SoD pair is recorded; the plain loops matched too. |
| `hero.cpp` `hero::GiveSS`, `hero::GetHeroSpellBonus` | bound asserts | They carry inline cost; only a Dreamcast line gap supports them. |
| `hero.cpp` `hero::equip_artifact` | `for (slot = ...; true; ...) { if (slot >= kNumArtifactSlots) return false; ...` | Nothing supports the endless loop with the bound inside. |
| `mapcell.cpp` `NewfullMap::readTownData` (twelve returns), `readShrineData`, `readTreasureData`, `loadTreasureData`, `readShipyardData`, `loadMonsterData` (nine) | braced `return -1` error exits | About 40 sibling readers leave them unbraced; unbraced `readTownData` gives 91.47%. |
| `singleselectionwindow.cpp` includes | `prefs.h` ahead of `va.h`, `resourcemanager.h` third | Placed for registers and frame slots in two functions. |
| `swapmgr.cpp` `swapManager::UpdateSlot` | `for (int i = kNumArtifactSlots; ; ) { --i; ...` | Nothing supports the empty condition and step. |
| `townmgr.cpp` `townManager::DoSkeletonTransformer` | `srcStrip != NULL &&` | Replaced flagged braces; the function above tests `srcStrip &&`. |
| `viewwrld.cpp` `VWClipScaleToScreenBuffer`, `VWScaleToScreenBuffer` | `int y, x;` ahead of both loops | Hoisted for inline cost; the only support was an unrecorded Dreamcast line. |
| `window.cpp` `heroWindow::RestoreBackground` | `if (background == NULL) return;` | Replaced a flagged check; SoD 3.1 /Od does not distinguish it from `!background`, and the file writes `!ptr` elsewhere. |

### Random map generator

| Where | Form | Open question |
| --- | --- | --- |
| Include blocks of `objecttype.cpp` (`<yvals.h>` named directly), `rmg.cpp` (header groups) and `rmg_terrain.cpp` (headers before `#pragma hdrstop`) | include choice and order | They fill the precompiled windows ([link layout](../reference/link-layout.md#inferred-choices-in-those-include-blocks)); the original headers are unknown. |
| `rmg.cpp` `type_monster::write`, `type_seer_hut::write`, `type_treasure_block::object_fits`, and `write_header`'s version checks | braces round single statements | Sibling writers have the same lines unbraced; SoD 3.1 /Od cannot show braces. |
| `rmg.cpp` `t_abstract_random_generator::loadObjectPrototypes` | `unsigned int index = 0; for (; ...)` | Nothing supports the empty `for` initializer. |
| `rmg.cpp` `type_random_map_generator::update_zone_distances` | ten locals at function scope | Gives a pushed zero its own home in the map editor; Complete-only, no /Od body. |
| `rmg.cpp` `type_random_map_generator::place_object` | `unsigned int selected = rand() % candidates.size();` | `createGroundConnection` uses `int selected`. |
| `rmg.cpp` `type_random_map_generator::tryPlaceMine` | `entrance.m_x += 0;` | A commit pairs it with SoD 3.1 /Od 0x619570; the source cites nothing. |
| `rmg.cpp` `type_random_map_generator::createRoads` | `item = m_map.get_square(source);` overwritten unread | Dead lookup without a `Dead in retail` heading. |
| `rmg_terrain.cpp` `TNormalTerrainTypeTraits::hasSpecialTiles` | `0 < m_numTiles` | `pickFullTile` writes the same test as `m_numTiles > 0`. |
| `rmg_terrain.cpp` `TTerrainPlacementOp::_TImpl::_validateTile` | `goto gapsBuilt;` out of two `do` loops | Supported only by retail's control flow. |

### Map editor

| Where | Form | Open question |
| --- | --- | --- |
| Bare blocks: `GameMap.cpp` `save` (victory and loss data), `importText` and `exportText` (timed events); `MapDoc.cpp` `_generateRandomMap` (inflater), `onTerrainTypeChanged` (river and road maps), `_autosave` (directory); `Hero.cpp` `initializeTraitsTable` (class traits); `HeroPrototypePropsGeneralPage.cpp` `OnOK` (two); `NewMapDlg.cpp` `OnInitDialog` (two `CRect` blocks) | `{ ... }` round a lifetime | Each may stand for an unrecovered inline helper; the recorded reason is the destructor point or the score. |
| Const views in `GameMap.cpp`: `_placeNewObject` (three overloads), `onObjectRemoved`, `_onPlayableAdded`, `_onRemovingTown` | `const TRefCountingPtr<...>& pConstBookkeeping = _m_pBookkeeping;` and similar | The original const-read spelling is unknown; Loki's assert spells it `static_cast<const _TPBookkeeping&>(...)`. |
| Map pointer copies: `const TGameMap* pMap = _m_pMap;` at 20 sites in 6 files (`MapDoc.cpp` adapter getters, `MapSpecsGeneralPage.cpp`, `HeroPlaceholderPropsDlg.cpp`, `QuestLocationPropsDlg.cpp`, `SeersHutPropsDlg.cpp`, `RandomGeneratorPropsDlg.cpp`); `TGameMap* pMap = _m_pMap;` in `TRepaintMapOp::setTileNum` | pointer copy before the call | `MapView.cpp` writes `static_cast<const TGameMap*>(_m_pMap)->getLayer(...)`; the twin bodies call `_m_pMap` directly. |
| `GameMap.cpp` `TGameMap::_TImpl::setVersion` | `goto heroMoved;` out of the layer and object loops | No native body; Loki's `_setTriggerMask` uses the same exit. |
| `MapValidation.cpp` `TMapValidationFunc::_checkForUnreachableObjects` | `bReachable = true; goto reachable;` out of three loops | Loki has this function; its body can decide the shape. |
| Count locals: `GameMap.cpp` `save` (`numTimedEvents`), `GameMapHeader.cpp` `TGameMapHeader::write` (`numHeroes`, two sites) | count copied to a local used once | The flagged `writeContainer` device; Loki writes cast `size()` calls. |
| Iterator ends: `GameMap.cpp` `save`, `GameMapHeader.cpp` `TGameMapHeader::write` (two) | `TConstBitsetIterator<N>(mask, 0) + n` as the copy's end | The readers construct their ends at the position; `operator+` has no native name. |
| Reads: `GameMap.cpp` map-file constructor (`numTimedEvents`), `THero::read`, `Hero.cpp` lines 79 and 132, `Army.cpp`, `TimedEvent.cpp` | `readValue<T>(stream)` where Loki reads into locals | Chosen for inline cost; the read form comes from the campaign editor. |
| Writes: `Hero.cpp` `TSecondarySkills::write`, `GameMapHeader.cpp` `TGameMapHeader::write` (27 scalars), `Monster.cpp` `TMonster::write` (artifact only) | `writeValue<T>(stream, ...)` | Chosen per site for inline cost (the monster's artifact write also matches a retail parameter-home store); Loki casts into the stream. |
| `GameMap.cpp` `setHeroID`, `clearPlaceholderHeroID` | bookkeeping pointer where siblings bind a reference; re-read beside a bound reference | Only a codegen reason is given. |
| `GameMap.cpp` `save` | main town reference copied, layer aliased, accessor read again | Supported only by a retail address. |
| `GameMap.cpp` `_onRemovingPlayable` | `THeroID heroID;` ahead of its only loop | Siblings declare the index in the `for`. |
| `GameMap.cpp` `importText` | `loc -= TTilePoint(obj.getTriggerLoc().m_x, obj.getTriggerLoc().m_y);` | `exportText` writes `loc -= obj.getTriggerLoc();`. |
| `GameMap.cpp` `_writeHeroSettings` | primary skill references for the comparison, accessor read again for the write | No comment or evidence. |
| `GameMap.cpp` `TLayer::_TImpl::_unstampObject` | `TTilePoint` setter loop cursors | `_stampObject` uses plain unsigned indices. |
| `GameMapHeader.cpp` six `readChar`/`readByte`/`readLong` overloads | inline read helpers | The names are inferred; they set the base-load order (98.82%, 99.27%). |
| `GameMapHeader.cpp` `TGameMapHeader::TGameMapHeader` | braces round single statements at five sites | Later single statements in the same function are unbraced. |
| `Army.cpp` `TCreatureStack::read`, `GameMapHeader.cpp` | `static_cast<unsigned char>(creatureType) == CREATURE_ID_NONE_BYTE` | The byte local is at hand; the cast changes the register flow. |
| `EditArtifactDlg.h` `artifactCombination`, `combinationComponents` | inline accessors | No native name; they supply the two inline sites `_isAllowed` needs. |
| `Hero.cpp` `THero::s_akPrimarySkillTraits`, `s_akSkillMasteryTraits` | two static members in one declaration | Supported only by retail's single 21-byte initializer. |
| `HeroPropsGeneralPage.cpp` `TIdentifiedHeroPropsGeneralPage::OnOK` | one `bool` reused for two checkboxes | Separate bools reverse the calls (99.52%). |
| `HeroPrototypePropsGeneralPage.cpp` file scope | `#include "terrain.h"` in the middle of the file | The masks' initializers lie there; which original header it was is unknown. |
| `ObjectPaletteWnd.cpp` `TObjectPaletteWnd::OnPaint` | literal `3` | The file spells it `_s_kNumColumns` elsewhere (99.96%). |
| `RandomGeneratorPropsDlg.cpp` `TTownDistanceLess::operator()` | `lhsObj` and `rhsObj`, each used once | In a flagged function but not named by its flag; chosen for registers. |
| `Tile.cpp` `animateTilesets` | eighteen `register const int` locals | No comment or evidence. |
| `TileVRuler.cpp` `TTileVRuler::OnPaint` | three clamp spellings and a copy in five lines | The comment gives only the evaluation order. |
| `VictoryCondition.h` file scope | `enum TCreatureType;` forward-declared enum | Avoids an extra locale initializer; how the original did is unknown. |

### Campaign editor

| Where | Form | Open question |
| --- | --- | --- |
| `Campaign.cpp` includes | `BitsetIterator.h` ahead of `Campaign.h`, `CampaignEditorText.h` behind it | The position gives `importText`'s handle period. |
| `Campaign.cpp` `TCampaign::_TImpl::_TImpl(int)` | `getNumRegions(akCampaignMapTraits[type])` instead of `getNumScenarios()` | Flagged once; the flag was dropped and the form kept. |
| `Campaign.h` `TScenarioCrossover::setBRetained(TRetained)` | one-argument setter beside the two-argument one | Inferred from the constructor's inline budget. |
| `Campaign.cpp` `TScenario::_TImpl::setMap` | `getNumBonuses()` where the next loop uses `size()`; a choice reference bound but the test reads `getChoices()[i]`; `int heroPlayer = playerIndex;` | An inferred helper, an early address and a signedness copy that may hide a search helper. |
| `Campaign.cpp` `TCampaign::_TImpl::exportText` | two bare blocks (description and region text) | The same body appears under the prologue and epilogue tests: a possible helper. |
| Region counts: `getNumRegions` (`Campaign.h`, 22 sites) against `m_numRegions` read directly (9 sites), mixed in `TCampaignMapWnd::initialUpdate`, `loadCampaign` against `saveCampaign`, and `TScenarioPropsGeneralPage::OnOK` | accessor or field chosen per site | No native symbol; each site is chosen for registers. |
| Scenario index: `_getScenarioIndex()` (`ScenarioPropsGeneralPage.h`) against `_m_scenario` in `ScenarioPropsSheet.cpp`, and in `ScenarioPropsStartingOptionsPage.cpp` `prepare`, the crossover `getOptions`, `_getPlayers`, `OnOK` and `OnSetActive` | getter or member chosen per site | An inferred helper with no native record; several stand where flagged locals stood. |
| `CampaignDoc.cpp` `readStartingOptions` | `readCrossoverChoice` at one of two twin arms | The mirrored choice is equally exact. |
| `CampaignDoc.cpp` `loadCampaign` | raw `iStream.read(&fileVersion, ...)`; version search `for (v = 0;;)` with `continue` and `break` | Every other scalar uses `readValue`; no plain form is recorded for the search. |
| `CampaignDoc.cpp` `TFileContent::~TFileContent` | empty inline destructor defined behind the class | Moved for the source-order gate. |
| `GameMapHeader.cpp` `TGameMapHeader::TGameMapHeader` | `stream.read(&legacyHeaderByte, ...)`; count-down loops for the placeholder and custom heroes | The map editor's copy uses `>>` and counts up. |
| `GameMapHeader.cpp` `TGameMapHeader::_readVictoryCondition` | braced case arms without declarations; reads through the helper where the twin uses a local | Stated purpose is stack slots. |
| `MainFrame.cpp` `TMainFrame::OnQueryOpen` | `BOOL result;` assigned in both arms, then returned | Chosen so the multiply stays ahead of the destructor. |
| `EditStartingBonusDlg.cpp` `TStartingBonusResourceDlg::OnInitDialog` | two bare blocks round a formatted name | A temporary in the call has the same lifetime. |
| `EditStartingBonusDlg.cpp` `TStartingBonusPrimarySkillDlg::_onChangeSkillEdit` | `_m_numSkills++` and `--_m_numSkills` inside the conditions | No comment or evidence. |
| `ScenarioPropsProloguePage.cpp` `_showPrologue` | inner block as the last statement of its block | It changes no destruction order. |
| `ScenarioPropsProloguePage.cpp` `OnInitDialog` | `unsigned int movie;` ahead of its only loop | The next loop declares its index in the `for`. |
| `Town.h`, `Hero.h` | trimmed copies of the map editor's headers | The trim is chosen by emitted-body order. |
