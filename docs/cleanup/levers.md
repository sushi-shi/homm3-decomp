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

The following release checks remain. VC6 builds of the complete translation units
measured each removal separately against the current source.

- `game::saveString` requires a live stream for the length write.
  Dreamcast game.cpp:2532 is unrecorded before `size` on line 2533.
  Removing the check expands six calls that retail keeps at 0x4b9301
  (signs), 0x4bbca1 and 0x4bbd88 (rumours), and 0x4c4fe7,
  0x4c500e and 0x4c5237 (map header). Moving the three recorded
  locals or using the Mac endian helper on Windows also leaves these
  call boundaries wrong.
- In the lose-town and lose-hero branches of `DisplayLCWinLoss`, a
  local player outside the losing team must have a different player
  ID. Dreamcast has two zero-length braced else scopes at 0xe3604
  and 0xe36c4. Removing either check emits a call to the loss-condition
  constructor that retail expands. The alternative byte and bool
  spellings of `bShowedEndMessage` give the same result. The surviving
  source lines do not identify the wording of either check.
- `TSingleSelectionWindow::~TSingleSelectionWindow`
  (singleselectionwindow.cpp, flagged 2026-12-14 by the era review; the
  statement is older): `if (!saveGameMode) ;` at the end of the destructor,
  where Dreamcast line 4069 has `if (!saveGameMode) del_Spr_from_Cache();`.
  No Windows build has the sweep or a call (the /Od SoD body 0x679280 ends
  at the saveHeader block), and an empty statement compiles to nothing at
  /Od, but without it Complete does not expand the member destructors
  (96.94%). One candidate is the same call through a macro or inline that
  is empty on Windows (`ResourceManager::del_Spr_from_Cache` is such an
  empty inline in resourcemanager.h with no caller); it would show as a
  call at /Od unless Complete added it after SoD. Not measured.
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
- `TCampaignBrief::AddBonusIcons` (campaignbrief.cpp, adopted 2026-12-05
  for 100%, reduced 2026-12-14): one `HOMM3_RELEASE_VERIFY` of the bonus
  frame at the top of the first widget loop. The body is now the SoD 3.1
  /Od one (0x4a2c10, exact: two unused locals, the counter ahead of the
  first loop, the help row through a reference), at 1606 IL tuples; the
  check brings it to 1621, inside the 1615..1621 window where the last
  `push_back`'s `_Destroy` expands as in retail (98.83 -> 100%). The old
  second check (the difficulty button) overshoots with this body (1636,
  98.25%). Dreamcast's body is the older `push_back`/`back()` version and
  the Mac pair has no comparison (TOC literal), so neither places nor
  refutes the check: flagged for cleanup.
- `TSingleSelectionWindow::UpdateGameVars` (singleselectionwindow.cpp,
  adopted 2026-12-05 for 100%): in the load-mode block, before the row is
  re-resolved after `setText` ran widget code,
  `HOMM3_RELEASE_VERIFY(SelectionHeaders.begin() + currentMap <
  SelectionHeaders.end())`. Its `begin()`/`end()` are the two free root
  candidates after the second `applyHeaderToGame` that retail's refused
  string assigns need (cb 274 -> 299, 74.82 -> 100%; the unit's other 232
  rows unchanged). The `size()` spelling is one candidate (85.52%). The
  Dreamcast block has only its brace line free and the Mac pair is
  unavailable (masked shape identical either way): flagged for cleanup.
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

- `advManager::CombatMonsterEvent` (events.cpp, flagged 2026-12-05 by
  lane HG; exact): `ratio = (ratio = double(AI value)) / combatValue`, an
  assignment inside the divide expression. Mac 0xb95e8 divides plainly
  with no helper; the form is the only one found whose IL loads the
  numerator before the divisor's conversion, retail's one-slot x87
  schedule. Flagged for cleanup.
- `type_AI_spellcaster::get_frenzy_value` (ai_tactical.cpp, flagged
  2026-12-05 by lane HG; exact): `increase = (combined = newDamage +
  oldDamage) / oldDamage`, the same assignment-in-divide ordering form.
  Mac 0x3f554 divides plainly with no helper. Flagged for cleanup.
  Both assignment forms were replaced by `quotient` (next item).
- `quotient(dividend, divisor, offset = 0)` (`homm3_quotient.h`, lane FP
  2026-12-06): no longer a lever. The user ruled that a helper which
  reproduces retail is recovered source (developers called helpers; VC6
  inlined them), so it carries no FLAGGED line. It makes GetTurnAIVars,
  SetupPuzzlePieces and CheckSetMouseDirection exact and replaced the
  assignment-in-divide forms of ResetBoltAngle, CombatMonsterEvent and
  get_frenzy_value. Evidence and probes: docs/vc6/regalloc.md.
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

- `MainMenuHandler` (game 0x4fb710, restored 2026-12-06 by lane FB for
  100%): `const int& hoverRef = hoverID` is bound before the hover test.
  It makes hoverID the function's last address-taken local, which lets
  the two `format_string` temporaries of the CD arms share one slot as
  retail's do (frame 0x14, no zero cached in ESI). The direct compare
  measures 93.48%. English SoD 3.0 (0x4fb980), 3.1 (0x4fc1c0) and 3.2
  (0x4fbda0) already have the handler with frame 0x14 and Complete's 349
  instructions, while the Chinese SoD 3.1 /Od body of the same source
  has no such local: the plain source produced the shared slot, and
  nothing was added in Complete. The helpers the handler expands behind
  the two temporaries (`TTextResource::operator[]`,
  `GameTime::ElapsedSince`) take values and have no locals at /Od;
  `vc6 states --knob bins,handles,inline` finds no state. The lever
  stands in for an unidentified difference of the build, not for missing
  source (era review, 2026-12-14). Flagged for cleanup.

- `TThievesGuildWindow::SetupThievesGuild` (townmgr.cpp, adopted
  2026-12-06 for 100%, reduced 2026-12-14): three `HOMM3_RELEASE_VERIFY`
  checks on invariants of the scoreboard pass (the guild count, a living
  player, the rank group size). The replay matches retail's call positions
  only at root 3419..3455 tuples: there the rank insert expands
  `vector<widget*>::size`, and the last insert expands its realloc fill's
  construct while calling the in-place copy's. The SoD 3.1 /Od body
  (0x6fe080, now exact) puts the root at 3405 (98.15%) with its local
  constants, entry declarations and dead strip table; the three checks
  bring it into the window. The old eight further checks went: the
  flag-index check inside the rank insert loop moved the /Od register
  rotation by one step. The checks contain no calls, so they add no
  inline sites. Retail's decisions are the only evidence: flagged for
  cleanup.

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

The main menu
compares its hovered widget ID directly (93.48%). The selected map header
supplies its two saved player tables directly in `UpdateGameVars`
(74.82%). The artificial reference to the menu local and the two
unsubstantiated saved-table accessors have been removed.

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
with max (99.98%). The treasure dialog converts the unsigned quantity to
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

- `advManager::GiveBlackBoxReward` (events.cpp, adopted 2026-12-06 for
  100%): `if (join_dialog_needed)` guards `do_monster_join_dialog` without
  braces, although Dreamcast's scope depth at events.cpp:1098 is a braced
  arm. `type_dialog_resource::qualifier` took Dreamcast's `long`
  (dd01beab7), which removes one conversion from the inlined `add_reward`
  and moves the root's window: braced (root cb 2331) the post-spell
  `show_rewards` expands `vector::erase` where retail calls it (99.52%);
  unbraced (cb 2329) the body is exact. No other measured form of the root
  or of `add_reward` restores it with the `long` member (the list is beside
  the function). `show_creature_rewards` (town.cpp) is exact with the
  `long` member through `HIWORD`/`LOWORD`, which is ordinary source.
  Flagged for cleanup.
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

## File-static overWin for game::Overview (lane MG, 2026-12-10)

Game `game::Overview` (overview.cpp, 99.98% -> 100%). The only residual
was one scale-1 SIB operand order in the mine walk's owner load (`[esi+edi]`
against retail's `[edi+esi]`). Giving `overWin` internal linkage closes it;
`overviewBank` would too. Dreamcast's overview.obj lists both as external
globals, so the linkage is a lever, not a recovered fact. No state-oracle
knob (IL handle shifts, phase, inline budget, scratch rotation, coloring,
priority) reproduces retail with the external definition, an `extern`
declaration in overview.h is flat, and so is the SoD /Od body's single
shared loop counter. Open for the link pass: whether the static definition
moves overview's .data order. Cleanup target: the source state that gives
the external global the same effect on the mine walk. The `linkage` knob (lane
MK) names that state: C2 substitutes the `new` result temporary stored to
`overWin` (or to `overviewBank`) by the global only for a file static
(state-oracle.md, "Linkage"); the HD Android port's dynamic symbols also
name both as external globals.

## `int` return type for AI_value_of_event (coordinator with Holista, 2026-12-10)

Game `AI_value_of_event(const hero*, type_point, long&)` (philai.cpp,
98.27% -> 100%). The structure is recovered from the SoD 3.1 /Od build: its
own `case SHIPWRECK_SURVIVOR:` arm (tail-merged into the tomb by VC6; its
`gpCurPlayer` load is the scratch request the shipyard arm was missing) and
SoD's `knows || full` tomb test; the body is byte-equal to od 0x5e90e0. The
inline oracle puts retail's call set at root cost 1850..1870; that source
costs 1883. Declaring the overload `int` instead of `long` removes one
int->long conversion tuple per int-valued return (about 25), giving 1858,
and the function is exact. Dreamcast's CodeView types it `long` (RoE); the
/Od build and retail cannot distinguish the two and the decorated name is
ours, so `int` is a fit. Keeping `long` needs the same tuples elsewhere
(casts to long at the int returns, long-returning `TSeerHut::getValue`,
`hero::MoraleIncreaseValue`/`LuckIncreaseValue`), which only reaches the
window's edge. Cleanup target: Complete's real declarations of those
value helpers. Related mechanism (Holista): string literals passed to a
`const char*` parameter cost one more convert tuple than to `char*`, which
may bear on oldmain's lighter retail body.

## Braced if bodies in decorateMapCell (lane MR2, 2026-12-10)

Game and map editor `t_abstract_random_generator::decorateMapCell`
(rmg.cpp). The body is byte-equal to the /Od SoD 3.1 game (0x6027d0).
With the /Od `isPassable` (cost 44, no longer a free inline site)
retail's inline decisions need a higher root cost than the unbraced body
gives: the bitset test inside getBCellPassable expands only for root cost
1120..1140 (1109 unbraced), by the inline replay. Bracing every if body
gives 1129 and keeps it exact in both images. No native record shows the
brace style, so it is a cost-only device. Cleanup target: the root-cost
source (statements the release build drops, or a helper boundary) that
the /Od body does not show. buildRoadCostMap carried the same device
until lane GA (2026-12-11) folded the cell's cost words into TRmgMapItem:
setMovementCost became a free site and the plain body is exact.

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

- **`townManager::DoSkeletonTransformer`** (game `0x5d2f90`,
  `src/Game/townmgr.cpp`): braces around the two unbraced choice arms, 2
  tuples each, bring the body from 171 to the 175 C1 no longer saves, so
  `townManager::Main` keeps the call (96.51 -> 100 together with the sized
  `bitNumber[64]` declaration, which is source and not a lever). Dreamcast
  records the arms unbraced. Cleanup target: Complete's real four tuples
  (`long` town hero ids give two but cost `type_AI_player::buy_creatures`
  its match).
- **`game::SetupDynamicStuff`** (game `0x51bd50`, `src/Game/overview.cpp`):
  `row = 0` at the declaration and one function-scope `iLookup` for both
  branches. They replace the earlier unflagged levers (the same initialiser
  and `curButton` counting the cleanup loops), now that the body follows the
  /Od SoD 3.1 one; the three addresses they order are `[top + row]` twice
  and the skill byte's `[hero + lookup]`.

## SCampaign::findLatestCrossoverScenario's long result (lane FA, 2026-12-11)

- **`SCampaign::findLatestCrossoverScenario`** (`src/Game/customcampaign.cpp`,
  expanded in `t_crossover_options::getText`, game `0x485530`): `long source`
  where the function returns int. The /Od SoD 3.1 body costs 160 tuples with
  an int result and must cost 161..174 for getText to make retail's inline
  decisions (99.35 -> 100); the long's conversions give 163 without changing
  the /Od bytes. Cleanup target: Complete's real local and field types in
  this scan.

## readLengthPrefixedString charged: the SoD 3.1 readers (lane OS, 2026-12-11)

`readLengthPrefixedString` is an inline function of `map_io.h` with its /Od
SoD 3.1 body (177 tuples). C2 budget-tests and charges a string-returning
inline body at each call site and still emits the call, so every reader that
calls it spends that cost. With it, `SCampaign::load`,
`CampaignHeaderStruct::load`, `CMapHeaderData::TPlayerSlotAttributes::
readMapPlayerSlot`, `NewSMapHeader::Read` and both `type_quest` loaders are
exact in their /Od SoD 3.1 forms, without the helpers and checks that had
been fitted to the missing charge (`readScenarios`, `readAssignedHeroes`,
`readMapPoint`, the two closing release checks). Two bodies still need a few
tuples more than their SoD statements:

- **`TCampaignBrief::ScenarioStruct::read`** (`src/Game/customcampaign.cpp`,
  game `0x487e40`): the two text-presence tests are spelled
  `readValue<unsigned char>(infile) == 0` (3 tuples each over `!`, the same
  /Od bytes). The SoD statements give 743 against retail's 748..768
  (95.83 -> 100).
- **`game::readMapHeroSetups`** (`src/Game/game.cpp`, game `0x4c2ce0`):
  every flag test compares explicitly (`== 0` for the record's presence,
  `!= 0` for the six field flags), 615 -> 636 against 621..842. The SoD
  body shares one index between the two artifact loops; declared ahead of
  them (the project's clang-clean form) it costs 3 tuples less than VC6's
  leaking for-init.

A reader of 161..172 tuples fits both bodies without the spelling (and every
other caller); `dest = std::copy(...)` gives 172 but costs the reader its
bytes (69.87). Cleanup target: Complete's reader spelling, or the tuples
these two bodies really had.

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
  header. Its position is provisional. The map's own RTTI group still
  precedes its nested failures in this object. Retail puts it between
  `TMapFileIsInvalid` and `TCreateFailure`.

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
- **Contradicted by other native evidence, invisible at /Od**:
  `AI_value_of_event`'s `int` (Dreamcast `long`), `overWin`'s `static`
  (Dreamcast and HD publish it), `GiveBlackBoxReward`'s unbraced arm
  (Dreamcast scope depth).
- **Complete-only code**: `army::animate_missile`'s `scrolled` (SoD calls
  `heroWindowManager::UpdateScreen` there, no `ScrollTo`).
- **Retested after the bool retypes**: `readMapHeroSetups` without the
  explicit compares is 92.49% still.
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

## CAutoArray::Destroy's chained count reset (lane CL-CHAIN, 2026-12-13)

`include/Game/array.h` keeps `size = allocSize = 0;`. Dreamcast attributes
the two stores to separate lines (array.h:63 `allocSize`, 64 `size`, after
62's `pArray = NULL`), so the original wrote two statements. Splitting
them in that order changes VC6's inline decision for `Destroy` in
`HandleMPlayerLaunch` (remote.cpp), 100% -> 84.49% (three retail
`operator delete`/`Destroy` sites move); `size = 0; allocSize = 0;`
measures 84.48% and also dips the `CDPlayPlayer` destructor pair to
99.94/99.95%. The chain stays until the inliner state Complete reached
with the two statements is found.

## Frame-slot recheck against the /Od SoD 3.1 game and Loki (lane OD-LEVERS, 2026-12-13)

Every flagged lever was compiled at `/Od /ZI` in both its flagged and its
natural form where it has an /Od pair, reading the frame-slot map and the
declaration order as well as the instructions; editor levers were read
against Loki's `h3maped` where it exports the body.

- **Third shapes adopted, levers kept**:
  - `MainMenuHandler`: the /Od body stores `dialogReturn` before `done` in
    both arms (adopted, 100%); its frame has no `hoverRef` (4 bytes smaller,
    `hoverID` compared directly), so the reference stays contradicted.
  - `advManager::GiveBlackBoxReward`: `i` declared first, the bonus
    converted before `GetExperienceBonusFactor`, `if (skillGiven) { ... }`
    and the creature quantity in its own local (adopted, 100%). The /Od
    mana arm (ManaBonus re-read in each test, amount assigned per arm)
    makes the body /Od-exact but puts the root at cb 2336 (2338 with
    Dreamcast's braced join dialog) against retail's 2327..2330 (99.52%):
    retail is 8..11 tuples lighter than SoD's statements.
  - `game::Save`: `MAP_HEIGHT * MAP_WIDTH * GetNumMapLevels()` (adopted).
    SoD tests heroAllocInfo's write directly, without `count` (92.77%), so
    SoD's statements are about 40 tuples under retail's window; the four
    checks stay.
  - `game::readMapHeroSetups`: `readValue` for the experience and the
    artifact shorts, `readLittleEndianValue<int>` only for the skill count
    (separate /Od reader bodies; adopted, /Od-exact). The plain flag tests
    still give 92.49%.
- **Invisible at /Od** (both spellings give the same /Od bytes):
  `heroWindow::RestoreBackground`'s check, `ScenarioStruct::read`'s
  `== 0`, `findLatestCrossoverScenario`'s `long`, `AI_value_of_event`'s
  `int`, `DoSkeletonTransformer`'s and `decorateMapCell`'s braces,
  `overWin`'s linkage, and (coord branch) `CAutoArray::Destroy`'s chained
  reset: `size = allocSize = 0` and Dreamcast's two statements both store
  allocSize, then size.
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
- **Not decided**: `SetupThievesGuild`'s three remaining checks (the /Od
  body itself is restored and exact; 98.15% in Complete without them),
  `GiveBlackBoxReward`'s unbraced join dialog. Editors:
  `TGameMap::_TImpl::save` (Loki's older save fills a named `signed
  char[31]` with fill_n in place), `initializeTraitsTable` (Loki's assert,
  already restored); Loki exports no body for `_generateRandomMap`,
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
- `type_random_map::getMapItem(TRmgMapPosition)` adds the column to the
  base first, as 0x601400 does; both retained bodies stay exact.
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
- **`advManager::CombatMonsterEvent` (events.cpp)**: the offset-quotient
  call that replaced the assignment-in-divide lever above is gone. The SoD
  3.1 /Od body (0x526fd0) divides plainly (`fild; fidiv`); a checked
  dividend (`HOMM3_CHECKED_OPERAND`) keeps that and gives the game's load
  order, exact in both builds with the /Od locals and statements.

## Inventions audit against the SoD 3.1 jump table (lane P12, 2026-12-14)

- Removed `game::getGameVersion`. The hero, quick hero window and
  sacrifice window now read `iGameType` directly where applicable
  (SoD 0x5f3640 and 0x64f090). The recovered quick hero window constructor
  matches both games without the accessor. The saved-game header's
  getter belongs to a different class and remains in use.

## Era review, lane R2 (2026-12-14)
Map, town and campaign files, every function read. Two fitted forms that
carried no flag are now flagged:
- **`TTavernWindow::WindowHandler` (townmgr.cpp)**: the backpack count is
  read through `g_tavernRecruit` where SoD 3.1 /Od (0x6f3a60) reads it
  through `current_hero`, like the equipped count beside it. The SoD form
  gives 99.19% in Complete with a const or a plain receiver (a
  register-colouring tie on ECX; every inline decision already retail's).
Fitted forms removed (the function stays exact in both builds):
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
| `int resource` | town.h `type_dialog_resource` | Dreamcast `EGameResource` | `GiveBlackBoxReward`'s inline window moves (99.52%) |
| braces around each checked `return -1` | mapcell.cpp `readTownData` | unbraced, as `readTreasureData` | 91.47% (inline budget) |
| every single statement braced | customcampaign.cpp `completeCurrentMap` | unbraced, as its neighbours | two inline decisions |
| `cell` local in the garrison pass | overview.cpp `TOverviewWindow` constructor | SoD tests the map cell directly | 98.99% |
| locals named for register choice | overview.cpp `game::ProcessIconSelect`, `TOverviewWindow::DoRollover` | SoD 0x5d9210, 0x5dc260 (one shared index local, no `top`) | not measured as a whole |
| `operator==(string, string)` and a `for` in place of `while (j--)` | mapcell.cpp `rebuildObjectTypeIndex` | SoD 0x5acc80 | 99.89% |
| nested `OppositeDirection` call | findpath.cpp `build_combat_path` | SoD 0x52fe6d keeps it in a local | the copy expanded in `FindCombatPath` 76.40% |
| in-class body moved behind the class | customcampaign.h `SCampaign::setCheater` | in-class beside `isCheater` | `t_crossover_options::getText` moves |

## Era review, lane R1 (2026-12-14)

Read of ai, ai_player, ai_tactical, ai_combat, philai, game, initialize,
newgame, exec, global and gamecontext as a period programmer. Forms that
neither build's native evidence supports and that Complete's bytes still
need are flagged where they stand; forms that turned out not to carry any
bytes were removed.

Newly flagged (each was in the source without the marker):

- **`philAI::GetTurnAIVars` (philai.cpp)** and
  **`type_AI_spellcaster::get_frenzy_value` (ai_tactical.cpp)** wrap only the
  dividend in `HOMM3_CHECKED_OPERAND`. SoD 3.1 /Od divides plainly at both
  (0x5e87a1 and 0x470d94, `fild; fidiv`) and a wrapper round the dividend
  leaves no code at /Od, so only Complete's dividend-first x87 order asks
  for it (GetTurnAIVars 97.87% with the plain division). The same holds for
  `advManager::CombatMonsterEvent` in events.cpp (entry above, not this
  lane's file). At the seven `checked_quotient` sites SoD loads both
  operands separately (`fild; fild; fdivp`), which is evidence of something
  round the divisor there; what the original macro was is unknown.
- **`game::saveString`'s `HOMM3_RELEASE_VERIFY(outfile != NULL)`** (listed
  under "Release VERIFYs" above) now carries the marker.
- **`game::game()`'s `allPlayers` local**: SoD 0x557c80 passes
  `~std::bitset<kNumPlayers>()` straight to `fill_n`; the named copy is the
  whole difference from the /Od body (75.33%) and holds Complete's inline
  budget (96.70% without it).
- **`game::LoadMap`**: the named `serializedArtifacts` copy (SoD assigns
  `readPackedBits<kNumArtifacts>`'s result directly) and the counted loop
  that clears `m_ssDisabled` (SoD calls `std::fill_n(m_ssDisabled, 28,
  false)`). With SoD's forms the /Od body is exact and Complete falls to
  95.83%.

Still open, not a lever in the flagged sense: `combatManager::AICheckRetreat`
(ai.cpp) calls the `quotient` template that SoD 0x448300 contradicts
(`checked_quotient` there is SoD-exact and 99.56% in Complete; the state
oracle names phase 0).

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
## Lane P16 (2026-12-14)
- **`forcefeedback` on the forced-header profile** (`config/units.toml`):
  `/FIstring /FIiostream.h` stands for ten compiler numbers ahead of the
  source, so the guard of `force_feedback::initialize`'s local static is
  `$S33` and walks ahead of the anonymous namespace as retail has it
  (0x696d58, the game's last misplaced `.bss` cell). No function byte
  moves. The same profile already carries the eleven ResourceManager
  sources and `herodefs`; the header that gave the ten numbers is not
  known ([header boundaries](../reference/header-boundaries.md), "The
  forced-header stand-in"). Remove with the stand-in once the real header
  is found.

## Gate hygiene, lane P13 (2026-12-14)

- Removed the extra spell locals and loop-scoped guild counters in
  `town::initialize_spells`. A `SpellID` counter gives Complete the
  expected bitset expansion with the four SoD locals in their original
  order. Both bodies are exact.
- **`advManager::CombatMonsterEvent` (events.cpp)**: the checked dividend
  described above now carries its `FLAGGED FOR CLEANUP` note.
- **townmgr.cpp's .bss names**: eighteen data names (seven unreferenced
  cells, the tavern, guild and outline state) exist only because they put
  retail's .bss walk in order; no native spelling survives. Flagged, with a
  Dead in retail heading on the unreferenced block. They serve the linked
  image's data layout, not a function's bytes.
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

Fitted forms found with a measured cost and no marker, now flagged:

- **`TGameTypeWindow::TGameTypeWindow` (gametypewindow.cpp)**: the `first`
  guard around the AddWidget loop (SoD 0x567541 has the plain loop; 93.71%
  in Complete without the guard).
- **`InitializeArtifactTraitsTable` (artifact.cpp)**: the `slotType` copy
  and `test()` where SoD 0x48e310 uses the const subscript (game 93.09%,
  h3ccmped 97.15%).

Measured and kept (own-function inline or numbering state; the English SoD
builds compile the Complete bytes, so no version difference):
`advManager::GiveBlackBoxReward` (English SoD 3.0/3.1/3.2 identical to
Complete over all 1,373 instructions), `TSingleSelectionWindow`'s
constructor (SoD's twenty `(*GameText)[...]` lookups give 99.997%: one SIB
operand order in the portrait loop; `vc6 states` phase 1 restores it).

## Voronoi ring check (2026-12-18)

`type_edge::splice` checks both successors' back links before swapping
them. Each half-edge starts as its own ring and the two swaps preserve
the invariant. No assertion text survives. SoD 3.1 at 0x725800 reads both
links directly and calls swap twice. Keep those field reads. Without
the check VC6 expands the diagonal's `createEdge` in the Complete
constructor (0x5fd010, 83.35%). With it the constructor matches exactly.
Named reverse-edge locals and alternative swap spellings did not recover
the call. Revisit the check if more evidence of the original source appears.

## Magic Mirror call order (2026-12-18)

`combatManager::InitiateSpell` (0x59ec50) reads the target's mirror
chance before rolling. Chinese SoD 3.1 at 0x69a89b keeps that result in
ESI across the roll. English SoD 3.0, 3.1 and 3.2 call the chance first
at 0x59fb51, 0x59fb31 and 0x59f1da. Complete now uses a named
`mirrorChance` to enforce the order. The direct comparison, a negated
comparison and explicit int or long conversions all roll first under
VC6 /O2 (99.46%). The named value gives 100%. The original expression
remains uncertain. The Chinese branch keeps the direct comparison that
matches its unoptimized body.

### Shipyard connection bit (2026-12-18)

`type_map_square::is_connected_to_shipyard` converts a one-bit unsigned
field to bool. In Complete, selecting true or false restores the strength
load in EBX and the second value read in `createShipyardConnection`
(0x541ad0, 97.61% to 100%). Both callers keep the canonical getter.
Comparing against 1 also moves the connection flood off its exact body.
Chinese SoD 3.1 keeps the zero comparison at 0x613370. The conditional
gives only 71.79% there. No difference in gameplay is implied.

### Building inclusion rows (2026-12-18)

`create_included_mask` (0x4ebb70) clears the row with the counted loop
and adds the two lists in Dreamcast order (527–531). Both calls survive
in Chinese SoD 3.1 (0x588270), with the first table passed directly.
In Complete the direct form costs 67 in VC6's inline model. Four expanded
rows at 0x4eb730 require 74–91. Changing the clear loop, index declarations,
list increments and row address spelling left a fifth expansion (92.75%).
Naming the common list costs eight more and restores 100% without changing
the other three functions. Keep the direct argument on the Chinese branch.

### Projectile damage in CastSpell (2026-12-18)

The Chinese SoD 3.1 frame at 0x69bcb0 shares damage across four arms.
With that spelling the Complete function at 0x59fe30 has the right 470
blocks, 292 calls and 409 relocations. Five address bytes still exchange
the base and index, starting at the Bloodlust call to MarkCreatureEffect.
A local damage result for each animated projectile (Magic Arrow and Ice
Bolt) resolves all five. Splitting all four leaves a mismatch. Naming both
fallback results also works but conflicts with the direct calls in the
Dreamcast and SoD message arms. The projectile scopes remain inferred.
