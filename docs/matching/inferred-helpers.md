# Project-inferred helper audit (2026-10-09)

`config/source/win_only.tsv` carried 105 "project-inferred" rows: helpers
that the #121/#123 helper recovery introduced without a Dreamcast procedure,
mostly measured MAX-neutral when they landed. An invented helper is not free:
it adds an /Ob2 candidate site to every caller (see
[the inliner](../vc6/inliner.md)), and an out-of-line copy adds a call retail
may lack. Each helper was checked against:

- **Dreamcast** line tables at every caller (`homm3 dreamcast show`). The
  older SH build expands explicit inline helpers with rows from the helper's
  own file or line range (`cursor.obj` shows `hero.h`/`struct.h` rows, for
  example), so a helper body written on consecutive caller lines with no
  foreign or back-jump rows is a flat statement in that source.
- **Mac** retail call sites (`homm3 mac calls --json` over every pair). The
  CodeWarrior candidate keeps calls to ordinary `.cpp` helpers; where it
  calls the helper and Mac retail has no call at that site, Mac retail has
  the operation in place.
- **Loki** `h3maped` dynamic symbols and disassembly
  (`orig/editors/loki-1.0/h3maped.dynsym.tsv`).
- **Windows retail** call sets (`homm3.vc6.inline_model._function_calls`
  over the normalized base/target objects): no helper in the list kept a call
  retail lacks except through the callers' inlining decisions.

A forwarding overload is the same kind of object. `void f() { f(0, 0); }`
written in a class to give callers a short spelling is an inline helper with
its own cost and call site; where the original declared default arguments
it is invented. `homm3 default-args forwarders` lists such overloads with
the native overload sets that decide the question, and `wrappers --unproven`
the one-call helpers no claim or native symbol names
([mechanism](../vc6/inliner.md#a-forwarding-overload-is-not-a-default-argument-2026-12-04),
[sweep](../vc6/pattern-sweeps.md#default-arguments-and-overload-sets-2026-12-04)).

Classes: **proven** (native evidence names or retains the helper), **contradicted**
(native evidence writes the operation in place; folded back), **unproven**
(no native counterpart; folded when scores held, kept when the fold
dropped a function) and **dead** (no remaining caller; removed).

| class | count |
| --- | ---: |
| proven, kept | 5 |
| contradicted, folded or replaced | 74 |
| unproven, folded (scores held) | 4 |
| unproven, kept (fold drops a function) | 2 |
| dead, removed | 20 |

## Proven

| helper | evidence |
| --- | --- |
| `TObjectType::getSlotCategory` | Loki `0x8363ad4`, called from the slot-traits `contains` bodies |
| `TObjectType::getTriggerLoc` | Loki `0x8363b48`; editor `TGameObject::getTriggerLoc` forwards to it |
| `TObjectImageNameTable::getCount` / `getName` | Loki `TObjectType::getImageName` calls `TUniqueSet<std::string>::numItems` and `get` on `{anonymous}::getImageNameSet()`; replaced by `TUniqueSet<std::string>` (include/Editor/UniqueSet.h) |
| `TSeerReward::getRewardType` | Mac body `0x16a4c4`; Mac `TSeerHut::DoSeerEvent` calls it on the reward member |

## Unproven

| helper | result |
| --- | --- |
| `SCampaign::isCurrentScenario` | kept: folding the `hero::initialize(const HeroExtra*)` site drops it 100 -> 75.31 (its depth-1 candidate site). Mac retail branches on both fields at that site (0xf4970..0xf4990) and in `initializeCrossoverHero` (0x949e0..0x949f4) where the helper materializes a bool in the Mac candidate; the carry-over site is folded (96.16 -> 100) |
| `game::getGameVersion` | kept: folding drops `type_sacrifice_window::backpack_click` 100 -> 89.03 (`update_all_slots`'s cost stays at the `put_down_artifact` threshold only with the accessor site) |
| `TCampaignBrief::CampaignHeaderStruct::getScenario` | folded to `m_scenarios[i]`; held |
| `SCampaign::getScenarioInfo` (both) | folded to `m_mapScores[i]`; held |
| `mouseManager::waitUntilIdle` | folded to the pre-helper `while (m_busy);` spin; DC `RobAppBlit` is a different body; held |

## Contradicted

| helper(s) | evidence of the in-place operation |
| --- | --- |
| `army::setAttackTarget`, `clearAttackTarget` | DC command.cpp:485, 617/618 store groupToAttack/indexToAttack directly |
| `army::setOwningSide` | DC spells.cpp:4712 stores the side directly |
| `baseManager::getStatus` | DC exec.cpp:150 reads `status`; DC retains `SetStatus` but has no getter |
| `game::getMineCount` | DC victorylossconditions.cpp:417 calls `vector<mine>::size` |
| `hero::getTargetX/Y/Z`, `clearTarget` | DC events.cpp:6120/6121 and cursor.cpp:983 (whose object shows `hero.h` inline rows elsewhere) |
| `TObjectType::getRecommendedTerrainCount` | Loki has `getRecommendedTerrainMask` (`0x8363ac0`, returns the member) and calls `bitset::count`/`operator[]` in the slot traits; replaced by that accessor |
| `CNetPlayerHandlerPlayer::resetTownAndHero`, `GetPlayerPos`, `setPlayerPos`, `getHeroIndex`; `CNetPlayerHandler::beginPlayerCycle` | DC singleselectionwindow.cpp:1007..1010, 1031..1070, 1081, 1182..1184 |
| `TAdventureMapWindow::drawTownLocatorHighlight`, `showButtonImage` | Mac retail has no call at either caller (DC stubs) |
| `type_AI_combat_parameters::getRestorationPriorityValue`, `type_AI_spellcaster::shouldRestoreNow` | DC ai_tactical.cpp:2665/2666, 2674 |
| `type_spell_choice::initializeSelection` | DC ai_tactical.cpp:759..762 and 769..772 |
| `BinkManager` copy/decode/draw/close track helpers | Mac retail has the SDK calls in place (DC stubs) |
| `initializeDirectPlayName`, `CDPlay::releaseDirectPlay` | DC dxplay.cpp:297..300, 93..97, 1454..1457 |
| `hero::hasArenaVisit` | DC hero.cpp:6156, one statement; Mac flat |
| `hexcell::clearArmy`, `resetArmy`, `resetObstacle` | DC hexcell.cpp:27..34, one store per line; Mac flat |
| `message::setNoInput`, `inputManager::commitBufferedEvent`, `resetQueueIndices`, `readBufferedEvent` | DC inputmgr.cpp:831/833, 859, 864..908, 1154..1159 |
| `mouseManager::finishPointerWithoutRedraw`, `setLocalMouseRect` | DC mousemgr.cpp:479..483, 491..493, 805, 849 |
| `clearOverviewWidget` | DC overview.cpp:241..259 |
| palette `selectHSVChannels`, `adjustPaletteHue`, `adjustPaletteComponent`, `TPalette16::convert24to16WithMasks` | DC palette.cpp:166..176, 335..354, 387..395, 477..480 |
| `recruitUnit::initializeNonTownSource`, `initializeCreatureChoices`, `prepareInitialCost` | DC recruit.cpp:1121..1141, 1159..1179, 1189..1209 |
| `adjustLoadedResourceSaturation`, `readPaletteRecord`, `getResourceFileSize` | DC resourcemanager.cpp:998/999, 1094/1101, 1106/1107; Mac flat loaders |
| `type_sacrifice_window::updateUnselectedCreatureOffering`, `clearCurrentCreature`, `type_skeleton_window::clearCreatureSelection` | DC sacrifice_window.cpp:1445..1450, 2060/2061 |
| `soundManager` playback/driver gates and `endAllSamples` | Mac retail has the tests and sample loop in place (DC uses a different engine) |
| `includeBoltInUpdateBounds`, `combatManager::showResurrectionMessage` | DC spells.cpp:4025..4037, 4871..4877 |
| `canCheckCurrentPlayerVictory`, `VictoryConditionStruct::allowsCurrentPlayerVictory`, `recordWin`, `LossConditionStruct::recordLoss` | DC victorylossconditions.cpp:70/71, 90/91, 510/511 |
| `widget::initializeLinks`, `InitializeHelpText`, `releaseHelpText`, `copyHelpText` | DC widget.cpp:45..55, 512..541 |
| `heroWindow::deleteWidgetObjects` | DC window.cpp:943..945 |
| `File::seekFrom` | DC winfile.cpp:213/214, 233/234, 258/259 |
| `clipScreenEffectRect`, `blendScreenPixel`, `darkenScreenPixelPair` | DC winmgr.cpp:1325..1345, 1814..1820; Mac flat |
| `message::setDialogEndCodes`, `heroWindowManager::finishDialog` | DC sacrifice_window.cpp:2294..2296 (the skeleton exit) |
| `heroWindowManager::invalidateHover` | DC winmgr.cpp:66..89, constructor stores |
| `CSprite::replacePalette` | DC CSprite.h:263/265, inside `SetPalette(TPalette16&)` |
| `TGameMap::_TImpl::_assignUniqueLinkID` at the town overload's visitor site (the helper itself is retained: 0x426fad, five callers) | Windows retail and the /O1 inliner: the loop is expanded only at h3maped 0x42739d while the same function's second site 0x4273e2 calls the helper; the post-substitution veto reverts both copies under any helper cost (total 30 against 12, nested budgets 396 and 669 refuse no child), so the first site was not a call in the source. Written in place: 77.02 -> 100 |

Folding `recordLoss` moves `CheckForDefeatedTownLoss` 100 -> 99.84: the
target point and the `get_location()` temporary exchange stack homes. Named
locals, a returned `true`, the store order, `const`, a braced guard and an
explicit cast all keep 99.84; the store order costs more (97.97).
`recordLoss` was restored on 2026-10-10 (CheckForDefeatedTownLoss 100 again):
an exact Windows shape is kept even where the Dreamcast build disagrees.

## Dead

`decodeMapBits`, `soundNode::reset`, both `TAutoStrPtr::copyText`,
`subtractResourceCost` and both `playerData::payResourceCost`, the three
`TSubWindow` collection helpers, `heroWindow::addOwnedWidget`, both
`townManager` hover helpers, `heroWindowManager::updateHover`, both
`resetForType`, both `message::setDialogEnd` and both `hero::setTarget`.

## Header declarations and the period-64 functions

Removing declarations shifts handle numbers in every TU that includes the
header ([handle period](../vc6/handle-period.md)). The four `message`
methods moved `initialize.cpp` out of retail's class (initialize_game_data 100
-> 94.07), and the combined removals left `monsters_sell_out` and
`TransmitSaveGame` one class off. Two complete Dreamcast enums restore all
three without padding: `type_building_id` gains its 200 remaining
enumerators (generic and per-town aliases), and `e_looping_sound_id`
replaces its 70 ordinal placeholders with the 122 Dreamcast names
(`GetSoundId` now returns the named sounds).

The CNetPlayerHandler accessors had made `OnPlayerPosClick` exact by
raising `IsFaceTaken`'s cost. Dreamcast's own `IsFaceTaken` shape
(`continue` on the excluded seat, a nested face test, a function-scope
`pPlayer`) supplies that cost and keeps it exact without them.

## Repeated shapes with no native boundary (2026-12-04)

These recur across callers but neither Mac nor Dreamcast keeps a call or an
inline line attribution for them, so they stay written in place:

| shape | callers | native evidence of the in-place form |
| --- | ---: | --- |
| `msg.codeX == WIDGET_DESELECT && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)` left-release test | 28 button callbacks | Mac `campaignSetSodHandler` 0x21e638 tests `codeX == 13` and the 0x200 bit in place; DC combatwindow.cpp:477 is one row with two branches and no inline residue |
| `msg.codeY = 10; msg.codeX = 10; return MESSAGE_DISPATCH_FORWARD;` dialog exit | 24 handlers | see `message::setDialogEndCodes` above (DC sacrifice_window.cpp:2294..2296) |
| adventure-view tile clip (`tilex/tiley/tilew/tileh` against the view edges) | six `advManager::Draw*` | DC `DrawRiver` advmgr.cpp:6458..6486 is consecutive own-file rows; `inline-clues` finds no foreign rows |
| RLE skip loops | about six `CSpriteFrame` draw bodies | `inline-clues` empty for `Draw`, `DrawCreatureImpl`, `DrawAdvObjImpl`; Mac `Draw` calls only `DrawTile`/`DrawAdvObjImpl` |

### Editor and RMG sweep (2026-12-06)

The map editor's rows are decided by Loki `h3maped` (its unoptimized bodies
keep every helper call), the generator's by Mac, the campaign editor's by
retail alone: a probe that lowers an exact body is the in-place form.

| shape | callers | evidence of the in-place form |
| --- | ---: | --- |
| combo or list row search by item data (`for (index = 0; combo.GetItemData(index) != value; index++);`) | 84 loops in 28 editor and campaign editor files | Loki has two such helpers, `{anonymous}::findCreatureIndex` (0x81f3560, restored in ArmyDlg.cpp) and `{anonymous}::findSkillIndex` (0x81f0df4, the secondary-skill page; here `TSecondarySkillsDlg::_findSkillIndex`). No other Loki function calls one: `TEditTimedEventGeneralPage::OnInitDialog` searches in place (0x81e7f57..0x81e7fc3), and the call lists of `TEditArtifactDlg::OnInitDialog`, the hero general pages, `TMapSpecsPlayerSpecsPage`, `TTownPropsGeneralPage`, `TFindDlg::OnInitDialog` and `TArmyDlg::OnInitDialog` (0x81f4d1c) have no index helper. The other dialogs have no Loki counterpart |
| `m_map.getMapItem(position)` in generator members (against the generator's by-value forwarder) | 26 sites in exact functions | Mac copies the position once there; the forwarder's callers copy it twice with interleaved stores (include/Editor/rmg.h) |
| first human-playable player of a scenario map | `TScenario::_TImpl::setMap`, `removeStartingOptionsChoice`, two option dialogs' `getOptions` | a `TCampaignScenarioMap` accessor: `removeStartingOptionsChoice` 100 -> 97.97 |
| crossover-choice removal loop | `TCampaign::_TImpl::removeScenarioMap`, `setBPrerequisite` | file-static helper: 100 -> 59.74 and 62.80 |
| file name after the last backslash; current directory with a trailing backslash | `TCampaignDoc::loadScenarioMap`/`exportScenarioMap`; `OnRefreshScenarioMaps`/`OnExportScenarioMaps` | file-static helpers: 100 -> 96.55/90.79 and 87.74/85.20 |
| prologue and epilogue resets | `TScenario::_TImpl::removeMap` | through `removePrologue()`/`removeEpilogue()`: 100 -> 78.72 |

`homm3 mac calls` over rmg, rmg_terrain, rmg_river, rmg_road, rmg_support
and rmg_voronoi leaves no retained Mac call to a game helper that the source
lacks: the remaining differences are MSL instances (the `addi r3, r3, 8`
accessors at 0x23ed5c and 0x25600c are vector internals) and helpers that
Mac expands where the CodeWarrior candidate calls them (`getTerrain`,
`getTile`, `getWidth`, `getHeight`, `TMapLineFilter::getCell`,
`~TRmgTerrainPainter`). random_object_placer has no Mac or Loki body.

## Helpers inferred from the inline budget (2026-12-04)

A helper here has no native name or body. It is kept because retail's
expand/call pattern at its sites fits one callee cost under the proven
budget rule ([inliner](../vc6/inliner.md)) and no statement written in
place gives that pattern.

| helper | sites | arithmetic | in-place forms measured |
| --- | --- | --- | --- |
| `TScenarioCrossover::setBRetained(TRetained)` (`m_retained[retained] = true`, 43 tuples) | the constructor's four defaults, h3ccmped 0x407e90 | Retail expands bits 0, 2 and 3 and calls `bitset<5>::set` for bit 1 (0x407ecd). The root is at the 1000 floor (cb 109); the three bitset constructors leave 784. A setter of cost c hands `(B - c) / remaining` to `operator[]` (41), `reference::operator=` (43) and `set` (91), so a site expands `set` when that share is at least 175. Four identical sites give expand, call, expand, expand only for 4c + 609 <= 784 < 2c + 700 with 41 <= c <= 45: c = 43. The two-argument `setBRetained` is 46 (expand, call, expand, call; 84.07%). | `m_retained.set(e)` and `set(e, true)`: root cb 113, all four expand, 53.21%. `m_retained[e] = true`: root cb 145, all four expand, 53.21%. `m_retained.set(a).set(b)...` chained: 53.21%. `: m_retained(0x0f)`: calls `bitset(unsigned long)`, 0%. |
| `TGameMap::_TImpl::_onHeroAdded(const THero*, bool, unsigned int)` (in-class, src/Editor/GameMap.cpp; `_registerLinkable(*pHero, ...)` then `_onBasicHeroAdded(pHero, ...)`, 62 tuples; the `THero` level of the handler family, which has one handler per class level) | `_onIdentifiedHeroAdded` (h3maped 0x4284d0) and `_onRandomHeroAdded` (0x428439) | Retail calls both members from `_onIdentifiedHeroAdded` (0x4284e5, 0x4284fe). Written in place, `_registerLinkable` (75) is the first of 19..21 root sites: the budget 1000 passes it, its nested map insert (64) is refused at 925 / 19 = 48, and the copy's weighted total 17 stays under the /O1 veto limit 18, so it expands. A veto needs the insert expanded: at most 14 root sites, or a root cost of 614 (258). Inside the helper the nested budget is (1000 - 62) / 20 = 46, which refuses both members (75, 110); the helper's own copy totals 14 of 18 and is kept: two calls. In `_onRandomHeroAdded` the nested budget is 938 / 4 = 234; both members expand and are vetoed (23 of 18): two calls, exact with or without the helper. | In place with the owner in a local: 83.27 (`_registerLinkable` expanded). In place with three `getOwner()` reads, as retail reloads the owner at 0x4285ce: 68.73. Helper with the owner in a local: 80.70 (calls right, `this` spilled). Helper with three reads: 100. The same with `m_heroesOnMap.set(heroID, true)` for the subscript proxy: 99.00. Helper taking `const THero&`: 100 (the pointer is the family's spelling). Helper only in `_onIdentifiedHeroAdded`: 100; only in `_onRandomHeroAdded`: 68.73. Earlier in-place forms: a `_TPlayerBookkeeping` reference 74.79, a `_registerHero` twin of `_registerLinkable` 56.91. A symmetric `_onRemovingHero(const THero*)` for the two removing handlers is byte-neutral (both stay exact) and is not adopted: it has no byte evidence of its own. |

## Helpers inferred from a retained frame aggregate (2026-12-04)

A helper here has no native name or body either. Retail's frame keeps a
whole aggregate where statements written in place leave only scalars, and
the field retail never stores dates the aggregate to a by-value return.

| helper | sites | frame evidence | in-place and other forms measured |
| --- | --- | --- | --- |
| `TArtifactsDlg::_getItem(int)` returning `TItem { m_artifact, m_slot }` (in-class; reads the row's item data and fills the two members) | `_removeItem` (h3maped 0x40510b), `OnEditButton` (0x405681) | `_removeItem`: slot read from `[ebp-0x10]`, the word beside it `[ebp-0x14]` never written, both below the nested-scope iterator; the artifact's own home is `[ebp-0x4]`. `OnEditButton`: slot `[ebp-0x1c]`, unwritten word `[ebp-0x20]`, frame 0x13c. Both read the slot from that word at each use. | Scalars decoded in place: 99.91 / 99.86 (frames 4 bytes short, slot shares the erase result's home). Reference or pointer out-parameters: the same bytes as in place. `std::pair` built by its constructor in the return: 100 / 82.83 or lower over sixteen caller spellings (the pair is scalarized, the slot takes EDI). A file-local `decodeItem(DWORD)` with the member-by-member body: 100 / 100, but the sort callback through it falls 100 -> 65.09, so the reader takes the row index and the callback keeps its in-place decode. |
| `TConstBitsetIterator` `operator+(const TConstBitsetIterator&, size_t)` (include/Game/const_bitset_iterator.h; a local copy, `m_position += n`, returned; a friend as the campaign editor's twin below, whose form the budget pins) | the narrowing copies' end iterators: `TGameMapHeader::write` (h3maped 0x43b6c8, town types and RoE heroes) and `TGameMap::_TImpl::save` (0x423b20, AB artifacts), each `It(bits, 0) + n` | Retail stores the copied iterator's position 0 to a frame word and never writes the pointer word beside it, then pushes the advanced position from a register: `mov [ebp-0xc],edx` at 0x43b7c7 inside the end argument's evaluation (its pointer through `mov ecx,eax; push ecx`), `mov [ebp-0x24],edx` at 0x43b9c9, `mov [ebp-0x40],edx` at 0x42418a. `write`'s frame is 0x28. The readers' widening copies (0x43b2cd) have no such store and keep ends constructed at their position. Loki's RoE writer has no older edition to narrow to. | `write`, every scalar through `writeValue` and both vector counts in locals: end constructed at its position 98.42 (frame 0x2c, no store); first named 98.38; last named 97.86; both named 98.38; target named, the copy's result captured, or the position taken by const reference in either constructor: 98.42, the same bytes; `operator+` returning a constructed iterator 98.42 (scalarized); a named first with `first + n` 97.73 (frame 0x28). The copy-and-advance body gives 100 as this friend, as a member, as a free `operator+` or a member over `operator+=`, and as `It(*this) += n`. With Loki's cast-form scalars the advanced ends give 90.71: `write` needs both. `save`: 99.04 -> 99.54, and 99.90 with the timed-event count in a local (all blocks match; frame 0x4b0 against 0x498). |
| `const_bitset_iterator` `operator+(const const_bitset_iterator&, size_t)` (campaign editor, src/CampaignEditor/Campaign.cpp; a local copy, `m_position += offset`, returned; 41 tuples) | `TScenarioCrossover::write` (h3ccmped 0x408250): the old-artifact copy ends at `const_bitset_iterator<kNumArtifacts>(m_artifacts) + kNumOldArtifacts` | The expanded copy keeps the advanced iterator in the frame: pointer and position 0 stored at 0x40836d/0x408371, the pointer read back at each end test (0x40837b), the end position folded to `cmp esi,0x81`; frame 0x60. The game's `bitset_iterator` has the same operator from Mac (`GetRandomMonster` 0xdff38). The cost is pinned by the budget: the copy's children must share 188 or 189, so the root has 458..461 before the copy; three `writeBitset` expansions (142 each) and `_Tidy` (72) leave 502, so one charged site of 41..44 tuples lies between. | End constructed at its position: 95.39 (frame 0x58, `reference::operator=` expanded). By-value friend as the game's (33 tuples, free): 97.69 (frame right, `reference::operator=` still expanded). Member with a local copy (45): 90.60. Member over `operator+=` 46..49, `It(*this)` copy 53 (not built). The const-reference friend with a local copy (41): 100. |
| `readChar` / `readByte` / `readLong(TRawIStream&, field&)` (file-local inline overloads in each editor's GameMapHeader.cpp; `field = readValue<file type>(stream)`, the flag form with `!= 0`) | every field read of `TGameMapHeader::TGameMapHeader(TRawIStream&, int)` in both editors (h3ccmped 0x422b70, h3maped 0x43b0ff) | The hero roster: retail loads the identity vector's base before the ID read and applies the index after it, then loads the base again for the name (h3ccmped 0x423267, 0x42327f, 0x423282; h3maped `mov [edx+ecx], eax` at 0x43b42e). The field's address is the call's argument, so the base is evaluated before the read. The campaign reader's inline budget needs the calls at every field (12..13 tuples against 13..15 for an assignment; root window 1397..1419, body 1419). | h3maped: assignment from `readValue`, `begin()[i]`, `*(begin() + i)` 98.82 (base loaded after the read); one bound identity reference 99.27; an iterator or `&*begin()` local 99.96; the flagged per-pass `&slot.m_heroes[0]` pointer 100 (removed). h3ccmped: 91.03 with assignments, a location read in each arm and a byte hero-ID local; 100 with the readers, one location read after the version branch, the stored ID compared as a byte and countdown loops. A `readValue<T>(stream, field)` template does not compile to distinct instances under VC6 (T is not in the signature). |
| `readMapPoint(TAbstractFile*, type_point&)` (file-local inline in src/Game/game.cpp; the three coordinate bytes of a map location, each assigned to its bit field through `readValue<unsigned char>`) | `CMapHeaderData::TPlayerSlotAttributes::readMapPlayerSlot` (game 0x4c3ef0), the main town's location | The reader's inline budget: retail keeps `vector::resize`'s `_N - size()` call (0x4c4255) and expands the first test's `size()`, which the state oracle gives only at a root cost of 568..640 (real C2; the body with three assignments costs 693) or with one more charged site ahead of `resize`. The location through one reader is that site (65 tuples; root 648). Both editors read the same three bytes through one location reader (`stream >> slot.m_mainTownLoc`). | Three assignments: 96.59 (the second `size()` expands). By-reference flag and number readers, unbraced arms and a hoisted index: root 656, 96.59. With the reader: 100. |
| `type_object::getProperties()` (include/Editor/rmg.h, in-class; returns `m_properties`) | `type_random_map_generator::addObject` (game 0x5402a0, h3maped 0x4a54a7): `object->getProperties()->m_prototype` | Retail loads `this` between the object and its properties and takes both chain loads through EAX (`mov eax,[ebp+8]; mov ecx,[ebp-0x14]; mov eax,[eax+4]; mov eax,[eax]` at game 0x540301): an inlined getter's result does not advance the scratch rotation (regalloc.md 3a-1). In the map editor the same read frees EDI for the object type. | Direct `object->m_properties->m_prototype`: game 99.52 with the budget met (chain through ECX, `this` loaded after it), h3maped 91.01. `type_object::getPrototype()` holding both loads: the direct read's bytes. With `getProperties()`: game 100, h3maped 98.91. |

## Game helper sweep over exact functions (2026-12-06)

`homm3 helper-search helpers --images game --evidence --min-size 2` lists
every existing helper body written out elsewhere. What decides a site:

- **Dreamcast calls tiny header helpers out of line** in nearly every
  module (`std::vector::operator[]`, `type_point::type_point`,
  `game::GetCurrHeroId`, `hero::get_artifact`; game.obj alone makes about
  1,500 calls to procedures of 0x30 bytes or less). Its call list for a
  caller therefore shows where the older source called an accessor:
  `hero::get_secondary_skill` from 10 procedures, `game::GetCurrHeroId`
  from 9, `ExtraInfoUnion::GetItemId` from 11. A `dc-flat` site read the
  member in place in that source. This does not decide Complete
  (`value_of_learning` is exact with either spelling).
- **A `DC-CALL+n` row is per caller, not per site.** `advManager::TeleportTo`'s
  extra `type_point` call is `GetCell(type_point(...))` on line 721 (our
  `get_location()`); its `map_origin` stores are three own rows (757..759).
- **Unit scores move with the other units' objects.** A unit rebuilt alone
  can show a dozen 99.9x rows that return to 100 once its neighbours are
  rebuilt. Compare the unit's object with the head's function for function
  (masked bytes plus relocation targets) to prove a change byte-neutral.

| change | sites | result |
| --- | --- | --- |
| `Bitmap16Bit::Draw(..., Bitmap16Bit* dst, ...)` for a hand-passed map/width/height/pitch | `TCampaignBrief::MapTextStruct::play` (3) | object identical, not adopted: SoD 3.1 /Od 0x4f3d50 passes the getters by hand |
| `textWidget::GetText()` for `Text.c_str()` | `CSaveGameEdit::OnKeyPress`, `TSingleSelectionWindow::WindowHandler` (DC calls it at both) | object identical |
| `hero::get_secondary_skill` for `SSLevel[...]` | `buy_mage_guild` (2), the necromancy and spellcaster artifact values, `army::range_attack` | object identical, not adopted: Dreamcast reads the array directly at these sites (it calls tiny accessors out of line elsewhere); `DoCombat` 94.92 and `GiveBlackBoxReward` 97.48 |
| `game::GetCurrHeroId()` for `gpCurPlayer->currHero` | `attempt_step`, three record replays, `town::SwapHeroes` | object identical, not adopted: Dreamcast reads the member directly |
| `town::IsCapitol()` for `HasBuilding(HALL_CAPITOL_ID, false)` | `playerData::HasCapitol`, `game::SetupDynamicStuff` | object identical, not adopted: Dreamcast tests HasBuilding directly |
| `GetMapExtra(type_point)` | `AI_value_of_observatory`, three record replays | bodies change; three-coordinate call kept |
| `game::get_cell(type_point)` | `game::ClaimShipyard` | body changes; `worldMap.cell` kept |
| `ExtraInfoUnion::GetItemId()` at all 25 visit-mask reads | `SetRolloverText`, `QuickInfo` | both bodies change; `item_id.id` kept |
| `GetCurrHero()->heroArmy` (DC kb.cpp:4665) | `HandleAppSpecificMenuCommands` | 99.28; unguarded lookup kept |
| `type_point(x, y, z)` assigned to the caller's point | `advManager::MoveHero` | 97.85; member stores kept |
| `SCampaign::isCurrentScenario` | `t_start_creature_bonus::apply` | 85.88; field tests kept |
| one static helper for the campaign hero placement tail | `initializeCrossoverHero`, `placeStartingHero` | called, not expanded (81.75 / 39.73); tail stays written out |
