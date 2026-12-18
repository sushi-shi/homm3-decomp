# Goto reconstruction audit

This document records the historical checkpoints named below. The renewed
H1/H2-style review and current dispositions are in
[the control-flow cleanup](../cleanup/control-flow.md); later matching work
has changed the surviving inventory, including reintroducing an RMG gap-scan
exit. The old totals and probe scores are retained as historical evidence.

The [shared SoD and Complete keyboard reconstruction](../reference/od-structure.md#shared-forms-in-text-entry-and-the-lobby)
later removed the `CSaveGameEdit::IgnoreKey` jump. Putting the Shift-only
cases last makes the period fallthrough exact in both builds.

The renewed cleanup's final total is **31 gotos**, unchanged from its starting
tree. Its `_setTriggerMask` direct-return probe stayed game-exact but lowered
`h3maped` source-owned MAX from 100% to 98.72% in the complete integration
build, so the original goto was restored before push. Four terrain-scan
assignments moved outside conditions remain. This disposition supersedes the
worker's intermediate total of 30; the separate historical checkpoints below
are unchanged.

The recorded inventory is **31 goto statements in 12 functions across 10 files**.
That is **285 fewer than the initial 316 (90.2%)**, across 117 functions;
111 original functions and 45 files no longer contain gotos. Every surviving
statement has an individual disposition below. The latest 23 removals preserve
the 16 affected function contributions' code and relocation references/addends.
The integrated result preserves all 4,764 incoming CUR/MAX/HIST triples
from `3423ece1`; the isolated goto pass also preserves `22f8b0fd`.

That inventory included six RMG statements in four functions
(`canFitObject` twice, `canPlaceTreasureGroup`, `repairTerrainPoint` and
`hasMultipleAdjSimilarSpans` twice). The later RMG readability cleanup replaced
them with direct returns and structured loops, accepting the score cost;
the RMG sources now contain no gotos. Counts below predate that cleanup.

The preceding completion pass removed nine more original sites and two PCX
sites introduced by parallel work. Its integrated result preserved all 4,764
incoming CUR/MAX/HIST triples. The source-scope pass before that removed 31
statements and corrected retail spell-immunity switch routes. The measured
checkpoints below distinguish these compiler contexts.

The isolated audit removed **198 statements (62.7%)**, across 83 functions,
without lowering any current score. That checkpoint contained 118 statements
in 53 functions across 29 files. Its measurements below describe that source
context; the integration and subsequent reductions are recorded separately.

The isolated worktree follow-ups from `bcb7f5ed` remove **123 statements
(241 to 118)**. The final search removes **25 (143 to 118)** in fourteen
functions, including map stamping, elemental placement, artifact equipping,
recruitment and player selection. Each pass was measured against its own
full-build baseline; final match and collateral results are below.

These are source counts, not a claim that all 316 were originally structured
C++. Some jumps have positive Dreamcast source evidence; others model compiler
joins. Matching a jump instruction does not distinguish these origins.

## Current inventory (2026-12-04, lane C)

`scripts/tools/audit-gotos.py` at `origin/decomp-complete-4.0` (`6722b2e5c`)
counts **36 gotos in 18 functions across 15 files** (two backward, one
targeting a terminal return). Against the 31 recorded below: the five
`TMultiPlayerWindow::OnWidgetDeselect` sites are gone; new since then are
`TThievesGuildWindow::setupThievesGuild` (4, `010695158`, Dreamcast
early-out bands), `DoSinglePlayerWindow` (1, `08e57d618`), the RMG
`repairTerrainPoint` gap-scan exit (1, back since `fc2ea6ea2`/`29ae0418d`),
and the two map-editor sites the game audit never counted (their probes are
in [the editors record](../cleanup/editors.md)). No structured form was
adopted in this pass; each site keeps its goto for the reason below.

The source-debt table records the 36 reviewed edges by file and destination.
In particular, the remote-combat transfer skips local setup and level checks
after destroying its wait dialog. The terrain-painter loop leaves two scans
at retail offset +0x52d. The four thieves-guild tests share the single player
increment recorded at Dreamcast line 9588. The detailed alternatives and
their comparisons follow below.

| Function (image) | Sites | MAX at origin | Disposition |
| --- | ---: | --- | --- |
| `TAdventureMapWindow::ProcessHover` | 3 | 100 | Retained: hero/town/generic-help probes above (94.31% to 70.25%). |
| `combatManager::automate_catapult` | 1 | 100 | Retained: target selection shares the order emission; the local comment records the structured probes. |
| `combatManager::Main` | 1 | 100 | Retained: received-action flags and do/continue scopes recorded above (both lower); the goto crosses the `CMessageKill` lifetime. |
| `advManager::DoCombat` | 1 | 100 (CUR 99.62) | Remote wait-dialog destruction precedes the shared winner handling. The do-scope experiment below changes the retail control flow. |
| `oldmain` | 2 | 89.13 | In a non-exact function, left to the matching lane (replay-scope probes recorded above). |
| `DoSinglePlayerWindow` | 1 | 100 | Retained: its comment records switch-with-return 98.58% and if/else-if 98.30%; only the CANCEL goto keeps 100% and keeps it under oldmain's inline gate. |
| `TObjectType::_setTriggerMask` (game, h3maped) | 1 | 100 / 100 | Retained: the direct return is game-exact but h3maped 98.72% ([control flow](../cleanup/control-flow.md)). |
| `TRmgTerrainPainter::repairTerrainPoint` | 1 | 99.18 (game) | Retail +0x52d leaves both circular gap scans. The editor body is exact. |
| `CSaveGameEdit::IgnoreKey` | 1 | 100 | Retained: direct return 97.54%, do/continue 97.84%, period fallthrough 97.86%. |
| `soundManager::Open` | 3 | 100 | Retained: driver-open retry joins; earlier structured alternatives recorded. |
| `combatManager::DoBolt` | 1 | 100 | Retained: break/guard/continue 96.45%, completed-arm cleanup 97.62%. |
| `swapManager::Main` | 1 | 100 | Retained: separate assignments 71.68%, combined selector 80.39%, conditional 83.63% (recorded when the function was 84.05%). |
| `townManager::Main` | 11 | 99.46 | In a non-exact function, left to the matching lane (popup probes recorded above). |
| `TThievesGuildWindow::setupThievesGuild` | 4 | 98.34 | The four report-band guards reach the single player increment at DC 9588. |
| `loadpcx`, `loadpcxpalette` | 2 | 100 / 100 | Retained: shared row copy 84.17%, header select 98.12% ([control flow](../cleanup/control-flow.md)). |
| `TGameMap::_TImpl::setVersion` (h3maped) | 1 | 100 | Retained: a propagated `heroMoved` flag scores 89.675% ([editors](../cleanup/editors.md)). |
| `TMapValidationFunc::_checkForUnreachableObjects` (h3maped) | 1 | 100 | Retained: propagating `bReachable` scores 89.9647% ([editors](../cleanup/editors.md)). |

## Scope and reproduction

Run the read-only inventory from the repository root:

```sh
python scripts/tools/audit-gotos.py
python scripts/tools/audit-gotos.py --revision HEAD
python scripts/tools/audit-gotos.py --json /tmp/homm3-gotos.json
```

The script reads tracked C/C++ files under `src/` and `include/`, excludes
comments, literals and `#if 0` carcasses, and resolves each label within its
own function, including the three unannotated helpers in the initial inventory.
It excludes vendor code and untracked build copies. This is a lexical inventory,
not a complete preprocessor. There are no counted gotos in `include/`.

The recorded before tree is commit
`231248aaac65c6a630d22f3bed3d26b1f5e8c133`; pass that to `--revision` to
reproduce the 316-statement inventory after these changes are committed.

The initial inventory contained 275 forward and 41 backward jumps. The isolated result
contains 106 forward and 12 backward jumps. Eighteen of those statements
syntactically target a terminal return; that alone does not make a direct return
byte-equivalent.

Dreamcast `show`, `asm --blocks`, `inline-clues` and retail `sema diff`
summary/structure/source outputs were collected for all 120 retail-addressed
functions in the initial inventory, plus the local-player selection helper.
The targeted rewrites use the recovered source calls, scopes and retail CFGs.
Missing inline-clue attribution was never treated as evidence against expansion.

The VC6 source-family search completed **103 controlled families**, scoring
**799 states and 717 distinct objects**, summed within their separate contexts.
The final search and collateral recovery account for 30 families, 173 scored
states and 156 distinct objects. These totals include unchanged parents, not
independent fixes. Families use unchanged-source and opposite-corner
reproduction controls, score every sibling in their selected TUs, and reproduce
retained candidates.

The victory-helper and serializer families each explored 60 of 64 combinations.
The broad startup/playback/dialog family explored 60 of 324 combinations;
a subsequent 12-state family exhausted the startup/dialog recombination and
reproduced its adopted winner. Other finite families were exhausted. One initial
creature-type return probe failed object-identity reproduction and was excluded.
Two artifact-resistance states failed compilation because a surviving
jump skipped a declaration initializer; they are excluded from successful
counts. A legal declaration-scope correction compiled but lost 5.3464 points
and was rejected. Only the separately reproduced, neutral Dispel return was
adopted in that function.

Local manifests, candidate results and evidence outputs are in
`build/goto-audit/` (initial workspace), `build/goto-followup/`,
`build/goto-more/`, `build/goto-residuals/`, `build/goto-integration/`,
`build/goto-after-merge/`, `build/goto-next/`, `build/goto-completion/`,
`build/goto-extra-20260909/`, `build/goto-saturation-20260909/`,
`build/goto-saturation2-20260909/`, `build/goto-saturation3-20260909/` and
`build/source-families/`. These are scratch artifacts; source-specific
conclusions live beside the affected functions. The isolated audit added no new inline keywords,
forced-inlining directives, inlining pins, dummy operations or volatile
surrogates. Canonical helpers keep their declarations and
inlining status; newly reconstructed helpers are ordinary members or free
overloads. The unattested forced-inline player-selector copy is removed. The serializer restoration also removes five existing inline-depth
pins; none were added or moved into the restored helpers.

## Adopted forms

The first two passes removed 124 statements:

| Replacement | Removed | Functions and source evidence |
| --- | ---: | --- |
| Canonical helper calls | 32 | Path queries; six victory checks; local-player selection; army merging and attack direction; obelisk, black-market, town and generator serialization; computer-action policy; tactical last-action, spell-necessity and ranged-attack checks; shooter rejection; sacrifice-window artifact return |
| Structured loops and switch `continue`/`break` | 36 | Reverse corpse scans (12), obstacle placement (6), current-pass retries (5), Capitol/human scans (2), sound trim (1), slider dispatch exits (5), sell-creature rollover arms (5) |
| Direct returns | 17 | Campaign consume exits (6), text-widget zero exits (6), DirectDraw blit exits (3), binary-diff search exits (2) |
| Conditional scopes and switch-arm placement | 19 | Luck/morale guards (4), bottom/world views (2), Clover bonus (1), slider decrement/increment arms (2), artifact quantity wording (1), adventure options (3), game-type help (2), main-menu help (1), system-options outer dispatch (3) |
| Completion, exit and redraw flags | 20 | Playback loops (6), dimension-door/scuttle dialogs (5), combat-options dispatch (9) |
| **Total** | **124** | **52 functions** |

The dispatcher and playback pass adds these 49 removals:

| Functions | Removed | Adopted source form |
| --- | ---: | --- |
| `DoAdvCommand` | 9 | Guarded movement loop, inner event-loop break and landing scope; canonical `HideRoute`, flight and water-walking helpers |
| `show_creature_spell_error` | 11 | Positive initial scope, direct target-rejection returns and spell-switch breaks |
| `UpdateGrid`, `DrawWallAt` | 2 | Canonical computer/controlling-side helpers and ordinary wall `if`/`else` |
| `CDPlayLobby::connect` | 1 | Existing ordinary `GetConnectionSettings(0, 0)` |
| Scholar and town events | 5 | DC-named `ScholarAwards` fallback state; direct end-game call/return |
| `get_spell_work_chance` | 1 | Direct Dispel success return |
| Mouse input and turn-duration chat | 2 | Position-handled flag and positive display scope |
| `NextBinkFrame` | 2 | Positive video/frame readiness guard |
| Windows message pump | 2 | Outer event loop with peek-dispatch `continue` and iconic pump |
| `EarlySetup` | 4 | Two explicit head-tested loops |
| `EventWindowHandler` | 3 | Per-answer stores and forward returns |
| `DisplayVCWinLoss` | 5 | Campaign artifact `if`/`else` formatting and shared announcement tail |
| RMG treasure policy and terrain repair | 2 | Policy `if`/`else` and outer gap-loop `break` |
| **Total** | **49** | **17 functions** |

The final search adds these 25 removals:

| Functions | Removed | Adopted source form |
| --- | ---: | --- |
| `split_armies` | 6 | Scoped calculation with early breaks and existing arrangement calls |
| `damage_message`, combat-results handler | 2 | Wiped-out result and existing dialog exit flag |
| Dragon City event | 1 | Guard the AI appraisal before the shared creature-bank event |
| `LODFile::pointAt` | 2 | Restored ordinary `getDataPtr` helper |
| `SummonElemental` | 4 | Nested picker loops with explicit exhaustion and chosen-hex propagation; canonical `GetHexIndex` |
| `SummonBoat` | 1 | Water-search result flag |
| Multiplayer widget handler | 2 | Original modem/direct failure cleanup and exit stores |
| Monster quick view | 1 | Detail-view result flag preserving construction scopes |
| `StampObject` | 1 | DC `mustCover`, references, coordinate/height locals and canonical map accessor |
| Artifact capacity and equipping | 3 | Component-fit result and head-tested slot search with separate explicit-slot validation |
| Recruitment handler | 1 | Shared unsigned-char abort result |
| First-player selection | 1 | Canonical ordinary `GetLocalPlayerGamePos`; removed forced-inline copy |
| **Total** | **25** | **14 functions** |

The most useful distinction was between replacing a copied helper's exit and
restoring the helper itself. `GetLocalPlayer` with a direct caller return scores
84.5588%; calling the existing ordinary `GetLocalPlayerGamePos` preserves 100%.
VC6 expands that helper even though its definition follows the caller.

Likewise, `should_attack_now` had treated its first scan as caller source and
attributed the residual to register allocation. Dreamcast line 864 calls
`is_last_action`. Restoring that call raises 86.6781% to 94.2671% and removes
the scan's success label. The helper's existing inline status is unchanged.

`cast_spell` calls the restored ordinary, const `spells_not_required` member.
Its early returns expand into the same shared assignment block that the copied
body had represented with `healing_only_done`; the caller remains exact.

`NextArmy` provides the complementary loop result. Five back edges resume the
same pass without advancing its counter. A nested `while (1)` with `continue`
reproduces all 674 retail bytes, as does a nested `for (;;)`. The former comment
claiming that a structured loop necessarily rotates was not supported by the
compiler controls and has been corrected.

The ranged-attack calculation is a second strong helper control. Its old note
claimed that two jumps into a shared quotient return were needed for exactness.
Dreamcast instead calls `get_simple_attack_effect`, `IsIncapacitated` and
`cannot_attack`. All eight combinations of restoring those existing boundaries
preserve 100%, including the fully structured caller.

The six black-market, town and generator serializers remove all remaining
failure labels in `game::Load` and `game::Save`. Canonical `clear`, `resize`,
indexing and element I/O now live in the ordinary helpers evidenced by
Dreamcast. Their early returns preserve one caller cleanup boundary each;
there are no copied container bodies or new inlining controls. The combined
family improves Load from 63.4030% to 76.9004% and Save from 80.2448% to 96.5761%.

A switch may need **more ordinary source statements** to produce fewer artificial
joins. `TSellCreatureWindow::SetRolloverText` gives each arm its original
`strcpy`/`sprintf` and ends with `break`; VC6 then merges the appropriate copies.
This removes five gotos and restores 100% from 90.2612%, while retaining
`GetArmyName`. Similarly, Dreamcast's dialog exit flags preserve exactness in
both dimension-door handlers where duplicated direct exits lose 16–18 points.


`show_creature_spell_error` shows why coupled scopes matter. Replacing all eleven
jumps with false returns scored only 68.3889%. A positive initial scope, direct
returns from target rejection and ordinary switch breaks together reproduce
100%, up from 92.3889%. Its CFG, instructions and named 14-call stream agree.

The old `Process1WindowsMessage` comment claimed that its top-tested peek
back edge proved source goto. An outer event loop with `continue` reproduces
all 170 bytes and its import decisions, including the exact expansions in
`GameTime::Delay` and `delayTil`. A nested `while (PeekMessageA(...))` does rotate
and hoist the import, losing 16.7692 points in the pump and 19–23 in its callers.
This is evidence against that nested form, not against structured loops.

The Complete campaign artifact messages also admit ordinary `if`/`else` source.
Giving each special case its own `strcpy`, followed by the existing victory
announcement/dialog tail, removes five jumps and raises 94.9521% to 97.3784%.
A text-ID selector reaches 95.1482%; a pointer plus explicit found flag is neutral.
No nullable string pointer is used as an inferred success flag.


`LODFile::pointAt` is another exact helper recovery. DC line 431 calls
`getDataPtr`; reconstructing that ordinary member and its PC seek behavior
replaces two copied failure labels while preserving all 171 caller bytes.

`StampObject` requires the complete source model. The DC `mustCover` result,
object reference, coordinate and height locals, two object-type lookups and
canonical `NewfullMap::cell` call reproduce 100%, up from 90.4313%. The old
unattested release-VERIFY budget carrier is removed. The unused intersection
result and coordinates are explicit DC calculations, not invented padding.

`equip_artifact` reaches 100% from 93.2051% by keeping exhaustion's return
inside a head-tested loop and putting explicit-slot validation in an `else`.
Changing only the loop had missed that coupled scope. Its component-capacity
predicate keeps 92.9185% with a separate fit result and outer `continue`.

First-player setup calls `GetLocalPlayerGamePos` at DC line 4495. Restoring
that ordinary helper removes an unattested forced-inline copy, its declaration
and its success goto. The helper's shared selected-result scope preserves the
exact retained body and both exact expanded callers. Using its earlier direct
returns instead loses 5.25 points in setup; a break-and-clamp form also lowers
`GetLocalPlayer` and the retained helper. This is why helper source, retained
body and each expansion must be measured together.

## Measured limits and negative controls

These are limits of particular source families, not proof that the remaining
gotos existed in the original C++. Some negative controls are now superseded
by the successful helper or scope restorations above; they remain useful
evidence against replacing every goto mechanically.

| Function | Structured probe | Control score | Probe score |
| --- | --- | ---: | ---: |
| Adventure options handler | Direct consume returns | 100% | 87.4684% |
| `advManager::GetSoundId` | Direct invalid returns | 96.9031% | 94.5074% |
| `get_ranged_attack_value` | Direct quotient returns | 100% | 88.1132% |
| `border::Main` | Direct zero returns | 94.9505% | 91.7822% |
| Combat options handler | Direct consume returns | 83.3598% | 81.7140% |
| `combatManager::IsWinner` | Direct winning returns | 100% | 81.9178% |
| `combatManager::HexIsBlocked` | Direct zero returns | 100% | 75.6098% |
| `show_creature_spell_error` | Direct false returns | 92.3889% | 68.3889% |
| `iconWidget::Main` | Direct zero returns | 95.7040% | 89.5668% |
| `NewfullMap::Load` | Direct failure returns | 56.7217% | 53.5994% |
| `ResourceManager::GetBitmap816` | Direct cached-result return | 94.5542% | 91.6626% |
| `hasMultipleAdjSimilarSpans` | Direct false returns | 100% | 99.7458% |
| `slider::Main` | Direct base calls/returns | 100% | 89.6667% |
| System options handler | Direct consume returns | 94.3957% | 92.3189% |
| `CSaveGameEdit::IgnoreKey` | Direct return, retaining `GetKeyState` | 100% | 97.5397% |
| `armyGroup::GetArmyLuck` | Break from all terrain-switch arms | 100% | 78.6737% |
| `advManager::DrawShroud` | Combined lookup guard and `else` | 100% | 47.7198% |
| `CreditsWait` | Switch completion flag | 100% | 99.0393% |
| Intro playback | Combined event condition and break | 100% | 84.6629% |
| `CongratsWait` | Combined event condition and break | 100% | 73.4633% |
| `PlaceLargeObstacle` | Break, then negative-ID guard | 100% | 83.0899% |
| `PlaceLargeObstacle` | Negative-ID guard inside retry loop | 100% | 93.7079% |
| `PowEffect` | Inverted frame-count continue guard | 96.2927% | 96.2378% |
| Multiplayer widget handler | Duplicate exit-flag/return tail only | 97.4932% | 96.4714% |
| `GetBuildingInfo` | Combined custom-building guard | 100% | 97.7551% |
| `townManager::Main` | Eleven per-arm popup bodies | 90.2738% | 73.3704% |
| Resource-trade update | Decimal format in both conditional arms | 88.5391% | 86.8941% |
| Campaign handler | Shared exit flag | 84.4576% | 83.7571% |
| System options handler | Full exit/redraw-flag rewrite | 94.3957% | 85.1339% |
| Main menu | Set update flag before quit confirmation | 93.1746% | 92.2451% |
| `slider::Main` | Direct handled-message return after break recovery | 100% | 99.9877% |
| `CheckSetMouseDirection` | Direct rejection return | 97.6434% | 93.7273% |
| `DoAdvCommand` | Guarded decrementing do/while | 83.3621% | 80.0299% |
| `EarlySetup` | Conventional for scans or found flag | 95.3801% | 94.2515% |
| `get_spell_work_chance` | Legal artifact selector plus resistance returns | 88.5071% | 83.1607% |
| Victory/loss validation | Town-validation result flag | 90.0315% | 89.2426% |
| RMG zone constructor | Bounded selected-town break | 100% | 98.5294% |
| Adventure-map hover | Generic-help result flag | 100% | 94.4944% |
| `townManager::Main` | Shared building-popup flag | 90.2738% | 87.0077% |
| Swap manager | Combined skill cases, right-first selection | 84.0502% | 83.4984% |
| Recruitment handler | Duplicated abort routing tail | 99.0924% | 95.0161% |

Several costs have a specific compiler explanation. Neutral/default terrain
arms collapse VC6's compressed selector table when written as plain breaks.
Direct invalid returns in `GetSoundId` enable a branchless constant selection.
The terrain-ring predicate differs only in which duplicate return block receives
three branches. A tiny score loss can therefore represent a real branch-target
difference. None of these findings justifies converting every goto mechanically.

## Remaining-site dispositions

Every remaining owner received the Dreamcast dossier, assembly blocks and
inline clues plus retail summary, structure and candidate-source views.
Named calls and helper boundaries were reviewed separately. The six RMG
rows were retired when the RMG cleanup removed those gotos; the counts in
this section predate that. Repeated labels are separate statements,
identified by their origin below.
The table was checked against the pre-cleanup inventory, including
repeated-label counts: **27 forward and four backward jumps**, with no
syntactically terminal return targets.

The newest source families start at `22f8b0fd`, with replay and bolt controls
reproduced after the adopted playback/placement edits. Earlier independent
site controls remain relevant and are retained beside the newer combined
scopes. All identified evidence-backed source models in this pass were tested;
none of the remaining candidates preserves the current score. These bounded
failures do not prove a minimum possible count or an original goto spelling.
The table records the remaining reconstruction questions precisely enough to
revisit when new source, lifetime or compiler-state evidence appears.

| Function | Remaining site and origin | Disposition |
| --- | --- | --- |
| [`TAdventureMapWindow::ProcessHover`](../../src/Game/adventuremapwindow.cpp) | `hero_rollover` (Hero locator) | Explicit locator cases score 94.3090% vs 100%. Fully structured selected actions with bool/byte/int results score 70.2472%; preserve DC GetHero-before-GetTown order and the shared hero action. |
| [`TAdventureMapWindow::ProcessHover`](../../src/Game/adventuremapwindow.cpp) | `town_rollover` (Town selector) | Moving town cases or using a shared town-action result scores 70.2472% vs 100%; all result widths change the retail dispatch layout. |
| [`TAdventureMapWindow::ProcessHover`](../../src/Game/adventuremapwindow.cpp) | `generic_help` (Default help) | Generic-help results reach 94.4944% vs 100%; the full selected-hero/town/generic partition reaches 70.2472%. Both independent and combined models lose. |
| [`combatManager::Main`](../../src/Game/command.cpp) | `process_action` (Received combat action) | Received-action flags score 81.5489%; a do/continue scope scores 86.8449%, against 97.6611%. Both preserve CMessageKill destruction before the common action and skip local ownership/Berserk checks. |
| [`oldmain`](../../src/Game/kb.cpp) | `runGame` (Campaign replay restart) | While/do replay scopes with play/menu results score 59.9903..60.0568% vs 78.4499%. Moving the video aftermath inside for/while/do replay scopes with bool/byte/int play/skip results gives 59.0584..59.7480%. Both restart paths and player-save lifetimes are covered. |
| [`oldmain`](../../src/Game/kb.cpp) | `runGame` (Campaign continuation restart) | While/do replay scopes with play/menu results score 59.9903..60.0568% vs 78.4499%. Moving the video aftermath inside for/while/do replay scopes with bool/byte/int play/skip results gives 59.0584..59.7480%. Both restart paths and player-save lifetimes are covered. |
| [`TMultiPlayerWindow::OnWidgetDeselect`](../../src/Game/multiplayerwindow.cpp) | `return_to_main_menu` (Cancel to main menu) | An owned menu action scores 88.8147% vs 98.1199%; preserve existing exit/dialog/cleanup order. Selective menu results reach 89.3733% (Cancel) or 87.9836% (Join/both); combined success/menu scopes also lose. |
| [`TMultiPlayerWindow::OnWidgetDeselect`](../../src/Game/multiplayerwindow.cpp) | `exit_dialog` (Successful Host) | An owned successful exit scores 94.2507% vs 98.1199%; retain OnHost and the shared result tail. Shared success flags reach 97.6022% for Host alone and 97.9836% for Search/both; width, lifetime and actual-helper-result controls stay lower. |
| [`TMultiPlayerWindow::OnWidgetDeselect`](../../src/Game/multiplayerwindow.cpp) | `check_host_join_screen` (Failed Host) | An owned host/join-screen check scores 91.2643% vs 98.1199%; keep this distinct failure route. Grouping Host/Join while retaining their calls gives 96.9836% or 93.6403%; result/cleanup combinations also lose. |
| [`TMultiPlayerWindow::OnWidgetDeselect`](../../src/Game/multiplayerwindow.cpp) | `return_to_main_menu` (Join from host/join screen) | An owned menu action scores 88.8147% vs 98.1199%; menu/host/result combinations also lose. Selective menu results reach 89.3733% (Cancel) or 87.9836% (Join/both); combined success/menu scopes also lose. |
| [`TMultiPlayerWindow::OnWidgetDeselect`](../../src/Game/multiplayerwindow.cpp) | `exit_dialog` (Successful Search) | An owned successful exit scores 94.0872% vs 98.1199%; preserve OnSearch and the existing result tail. Shared success flags reach 97.6022% for Host alone and 97.9836% for Search/both; width, lifetime and actual-helper-result controls stay lower. |
| [`CSaveGameEdit::IgnoreKey`](../../src/Game/singleselectionwindow.cpp) | `ignore` (Shift-period rejection) | Direct return 97.5397%, do/continue 97.8413%, period fallthrough 97.8571%, against 100%. Rejection-default flags reach 93.6905%/94.1667%. Every form retains the live GetKeyState call. |
| [`combatManager::DoBolt`](../../src/Game/spells.cpp) | `done` (All bolts completed) | DC bComplete governs the draw pass. Inner break plus outer break/guard/continue scores 96.4526%; completed-arm ownership of the sole cleanup/reset/return reaches 97.6170%, against 100%. Reproduced after MirrorImage changed. |
| [`swapManager::Main`](../../src/Game/swapmgr.cpp) | `show_secondary_skill` (Left secondary-skill popup) | Separate left/right assignments plus a shared skill-requested flag score 71.6782%. Combined selector 80.3929%, conditional left/right 83.6259%/83.4984%, against 84.0502%; preserve DC constructor/helper order. |
| [`townManager::Main`](../../src/Game/townmgr.cpp) | `building_popup` (Hall popup) | An independently owned popup scores 86.6755% vs 90.2738%. DC arms reach the common popup; keep its string/window lifetime. |
| [`townManager::Main`](../../src/Game/townmgr.cpp) | `building_popup` (Mage Guild popup) | An independently owned popup scores 86.6195% vs 90.2738%. DC arms reach the common popup; keep its string/window lifetime. |
| [`townManager::Main`](../../src/Game/townmgr.cpp) | `building_popup` (Castle popup) | An independently owned popup scores 86.6774% vs 90.2738%. DC arms reach the common popup; keep its string/window lifetime. |
| [`townManager::Main`](../../src/Game/townmgr.cpp) | `building_popup` (Tavern popup) | An independently owned popup scores 88.4013% vs 90.2738%. DC arms reach the common popup; keep its string/window lifetime. |
| [`townManager::Main`](../../src/Game/townmgr.cpp) | `building_popup` (Dock popup) | An independently owned popup scores 88.6837% vs 90.2738%. DC arms reach the common popup; keep its string/window lifetime. |
| [`townManager::Main`](../../src/Game/townmgr.cpp) | `building_popup` (Marketplace popup) | An independently owned popup scores 88.4592% vs 90.2738%. DC arms reach the common popup; keep its string/window lifetime. |
| [`townManager::Main`](../../src/Game/townmgr.cpp) | `building_popup` (Silo popup) | An independently owned popup scores 88.6132% vs 90.2738%. DC arms reach the common popup; keep its string/window lifetime. |
| [`townManager::Main`](../../src/Game/townmgr.cpp) | `building_popup` (Blacksmith popup) | An independently owned popup scores 88.6379% vs 90.2738%. DC arms reach the common popup; keep its string/window lifetime. |
| [`townManager::Main`](../../src/Game/townmgr.cpp) | `building_popup` (Extra 1 popup) | An independently owned popup scores 88.5200% vs 90.2738%. DC arms reach the common popup; keep its string/window lifetime. |
| [`townManager::Main`](../../src/Game/townmgr.cpp) | `building_popup` (Extra 2 (Dungeon/Stronghold) popup) | An independently owned popup scores 88.6987% vs 90.2738%. DC arms reach the common popup; keep its string/window lifetime. |
| [`townManager::Main`](../../src/Game/townmgr.cpp) | `building_popup` (Special popup) | An independently owned popup scores 88.4172% vs 90.2738%. DC arms reach the common popup; keep its string/window lifetime. |

The eleven town-popup sites were tested individually as well as together.
All copied bodies score 73.3704%; popup-result flags with different widths,
lifetimes, polarities and plain/do/for dispatch scopes score 87.0077%, against
90.2738%. A post-switch normal-return scope reaches 76.1869% or 78.7779%.
These combined controls cover each of the eleven rows. Multiplayer likewise
has independent owned-action controls and combined menu/host/success models.
Missing Dreamcast helper attribution is not evidence against expansion;
these dispositions reject tested forms, not unobserved source possibilities.

## Isolated full checkpoint

`homm3 build` rebuilds affected units, regenerates labels/retail targets and
runs the gates. The checkpoint includes shared-header collateral across all
149 linked units. All 4,752 baseline row identities are unchanged; 4,732
current scores are unchanged and twenty improve from the original audit baseline:

| Function | Before | After |
| --- | ---: | ---: |
| `army::ValidPath` | 95.7377% | **100%** |
| `type_AI_spellcaster::should_attack_now` | 86.6781% | **94.2671%** |
| `game::Load` | 60.5547% | **76.9004%** |
| `game::Save` | 76.9208% | **96.5761%** |
| `army::do_attack` | 98.8868% | **99.9424%** |
| `recruitUnit::Update` | 94.1574% | **99.9898%** |
| Combat options handler | 83.3598% | **85.9186%** |
| Sell-creature rollover | 90.2612% | **100%** |
| Artifact-purchase update | 88.6580% | **89.2899%** |
| `DoAdvCommand` | 83.3621% | **84.9679%** |
| `show_creature_spell_error` | 92.3889% | **100%** |
| `EarlySetup` | 95.3801% | **99.5994%** |
| `EventWindowHandler` | 91.7323% | **99.3701%** |
| `DisplayVCWinLoss` | 94.9521% | **97.3784%** |
| `split_armies` | 97.7143% | **98.8238%** |
| `SummonBoat` | 91.1018% | **91.5769%** |
| `SummonElemental` | 93.4375% | **99.0144%** |
| Multiplayer widget handler | 97.4932% | **98.1199%** |
| `StampObject` | 90.4313% | **100%** |
| `hero::equip_artifact` | 93.2051% | **100%** |

The final search raises eight current scores and lowers none. Across the
isolated worktree follow-ups, eighteen improve. One existing historical gap
needs explicit separation from current-score changes:
`DoAdvCommand` starts with CUR 83.3621% and MAX/HIST 94.3953%. Editing its own
source resets MAX; the final CUR/MAX is 84.9679%, while HIST retains 94.3953%.
This pass improves the current implementation but does not recover that older peak.

Removing the obsolete selector declaration temporarily lowered three shared-
header consumers. These were real VC6 code-generation shifts, not changed
retail targets or an accepted loss of the canonical helper:

- Recruitment's DC lines 538/542 contain a `sprintf` in each availability arm.
  Restoring both calls raises `update` from the collateral 94.1574% to 99.9898%.
- Initializing `do_attack`'s secondary target before the reset call, as retail
  does, and retaining an explicit final `else` raises 98.8868% to 99.9424%.
- Name-entry's DC line 1824 calls ordinary `OnNameChange`. That missing member
  owns the player lookup, focus reset, preference stores and widget refresh.
  Capturing the text before loading the window receiver restores `OnKeyPress`
  to 100% while retaining `hide`, `getText` and `OnNameChange`. Passing the
  accessor directly remains at 99.8868%; all four header consumers were scored.

Linked exact functions increase from **4,059 to 4,064**. Linked fuzzy match
increases from **96.28% to 96.38%**; executable matched bytes increase from
**96.02% to 96.11%**. Relative to the final search's baseline, these changes
are 4,062 to 4,064 exact, 96.37% to 96.38% linked fuzzy, and 96.10% to 96.11%
executable matched. Older serializer scores quoted in source comments belong
to earlier implementations, not the recorded audit baseline.

The score report compares with `function_reloc_diffs=none`; exactness claims
here use that project's metric. Strict named-call review also checks the actual
helpers. `StampObject`'s six differently named calls resolve to folded POD
`_Construct`/`_Ucopy`/`_Ufill` bodies, verified byte-for-byte against retail
(9/47/38 bytes). `equip_artifact`'s unlabeled call is its raw x86 self-call.
These label differences do not justify changing the recovered source types.

The evidence establishes source simplification without current-score regressions.
Non-exact functions retain documented residuals; this is not a claim that all
executable behavior has been validated through gameplay.

## Integration with the helper cleanup

The combined checkpoint includes destination `e4650642` and audit `dd2b4c97`.
The C++ sources merge without conflicts. The generated status files are
regenerated from the combined sources; both branches' historical peaks remain
available through the build's Git-history recovery.

Relative to the destination, all 4,752 row identities remain: **18 current
scores improve and none decrease**, with exact functions rising from 4,057
to 4,061. The full build passes, at 96.38% fuzzy and 96.12% executable matched.
All 118 remaining gotos and the destination's 236 remaining inlining pins are
preserved. No new helper forks or inlining controls resolve the merge.

The destination's canonical map accessor, string I/O members, saved-header
reset and popup ownership changes are retained. Against the isolated audit,
13 current scores rise and 16 fall; those are separate from the destination
comparison. The movement includes `DoAdvCommand` at 80.8250% (destination
77.1728%, audit 84.9679%), `game::Load` at 78.2645% (destination 64.2804%, audit
76.9004%) and `army::do_attack` at 99.9040% (destination 98.8868%, audit 99.9424%).
The earlier isolated percentages describe their own compiler context.

One integration-specific loss was recovered: `CEnterNameEdit::OnKeyPress`
initially scored 99.8868%. A new 12-state family (six distinct objects)
reproduces 100% with the canonical `GetText()` call passed directly to
`OnNameChange`. The separate text local that was exact in the isolated tree
now changes two stack-slot operands. Every sibling keeps its score; retail
CFG, instructions and the eight named calls agree in the adopted result.

## Further structured reductions

Starting from merged checkpoint `2f737f67`, twelve new finite source families
exhaust **217 successfully scored states and 146 distinct objects**. Each
family checks the owning TU's complete score vector and reproduces its
retained objects. Together with the isolated audit and integration family,
the search comprises 116 families, 1,028 scored states and 869 distinct objects
summed within their separate contexts. These counts include parent controls.

The follow-up removes **20 more gotos in eleven functions**, from 118 to 98.
Seven additional functions and two additional files are cleared. The remaining
inventory has 86 forward jumps, twelve backward jumps and eleven jumps whose
label syntactically begins a terminal return.

| Function or group | Removed | Retained source form |
| --- | ---: | --- |
| Army-group luck and terrain-description helpers | 6 | Default `break`, per-arm adjustments and returns; preserve out-of-range town behavior |
| `combatManager::IsWinner` | 3 | Canonical `army::Is` calls, first-scan result, guarded opponent scan |
| `combatManager::HexIsBlocked` | 2 | Ordinary `DoorCanBeLowered`, const `hexcell::HasArmy`, positive bridge guard and outer `else` |
| `combatManager::automate_catapult` | 1 | Selected-target result before fallback selection |
| `advManager::DoTreasureDialog` | 2 | Choice result with the gold arm first and the separate explicit-gold return |
| `oldmain` | 2 | Scored-campaign result and picker cancellation `break` |
| `NewfullMap::Load` | 2 | One breakable failure scope around seer and event loading |
| `ResourceManager::GetBitmap816` | 1 | Positive allocation result before cache insertion and return |
| `fillTreasureGroup` | 1 | Clear the failed selection after the final deletion, then use its existing loop exit |
| **Total** | **20** | **11 functions** |

The missing drawbridge helper illustrates why helper recovery precedes exit
rewrites. DC line 4711 calls `DoorCanBeLowered`; its const-this record and
lines 4675/4680/4686 prove the current-side check and two `HasArmy` calls.
The latter's own const-this record corrects the existing accessor declaration.
Restoring these canonical boundaries is neutral, and the structured caller
reproduces all 128 retail bytes without a new inline declaration or pin.
Likewise, `IsWinner` restores five original `army::Is` calls and the first
scan's failure result. Its fully structured source reproduces all 188 bytes.

Partial switch recovery also matters. The neutral terrain cases still need a
separate compiler destination in this context, but that does not require every
other arm to retain a goto. Moving the actual bonus into its arm and allowing
default to break removes three luck jumps without changing either caller.
The morale helper admits three removals and a small improvement. Keeping one
additional good-town join reaches 93.9282%; this independently reproduced
alternative is preserved in MAX/HIST, while the greater reduction has CUR
93.1409%. The caller's own source hash is unchanged. Its final CFG still differs
from retail; neither candidate is a claim of function closure.

The earlier direct-return failures in map loading did not prove the failure
join needed a goto. A `do { ... } while (0)` scope preserves the short read,
seer lifetime, event calls and one failure return. Both this form and an
exhaustive `for (;;)` scope retain 56.7217%; either individual direct return
falls to 53.5994%. In the bitmap loader, the positive allocation guard is
neutral while moving both cache insertions into one shared action loses the
retained pair constructor.

All 4,752 score identities and historical peaks survive the full checkpoint.
Relative to `2f737f67`, 4,748 current scores are unchanged and four improve:

| Function | Before | Current |
| --- | ---: | ---: |
| `army::do_attack` | 99.9040% | **99.9424%** |
| `armyGroup::get_morale_description` | 93.0566% | **93.1409%** |
| `advManager::DoTreasureDialog` | 83.0357% | **94.4643%** |
| `oldmain` | 77.4155% | **78.4499%** |

The attack improvement is shared-header compiler collateral from the restored
const/accessor declarations. Exact functions remain 4,061; the full build
passes at 96.38% fuzzy and 96.12% executable matched. The 236 inlining pins
are unchanged. Existing historical gaps remain explicit: editing `oldmain`
resets MAX from 78.9421% to 78.4499%, and editing `getBitmap816` resets MAX
from 97.6325% to its unchanged CUR 94.5542%; HIST preserves both earlier peaks.
Those resets are not current-score losses caused by these rewrites.

Final retail review proves exact instructions, CFG and call streams for
`IsWinner` and `HexIsBlocked`. Catapult selection retains its 59-block CFG,
four named calls and six scratch-register instruction differences. Treasure
choice now retains the seven-block CFG and all nine named calls; register
homes remain different. Map loading, bitmap loading and `oldmain` retain
existing inlining and frame residuals and are not described as closed. The
RMG fill's only named-call mismatch is its existing pointer-vector insertion
alias (`TRmgObject*` versus the retail `widget*` label); its source type is
kept and all eight call positions remain. The insertion body's 521 bytes
match retail 0x54d120 after masking its two call operands; both operator
new/delete targets also agree, confirming the folded template alias.

Remaining limits are specific, not a proof of a minimum goto count. All eight
town-popup result/lifetime alternatives reproduce the same 87.0077% result,
below 90.2738%. Witch-hut refusal flags and text selection lower its match.
The explicit campaign replay-loop variants fall to 59.9903--60.0568%, so the
two backward restarts remain. RMG entrance policies and individual fit returns
also scored lower; the later RMG cleanup adopted those structured forms anyway.
These rejected forms are recorded beside their functions; none justifies
hiding the remaining joins in invented helpers or macros.


## Source scopes and spell routing

Starting from `2359d5a4`, twenty finite families exhaust **221 successfully
scored source states and 125 distinct objects**, counted once per family
context. The multiplayer family covers all 72 combinations over two batches;
its 24 objects are distinct across both batches. Together with the preceding
audit, the recorded search covers 136 families, 1,249 states and 994 objects.
These counts include reproduced parent controls, not independent fixes.

The pass removes 31 jumps in twelve functions. Nine functions and six files
are cleared; the remaining 67 statements comprise 61 forward and six backward
jumps, with three labels syntactically beginning a terminal return.

| Function or group | Removed | Retained source form |
| --- | ---: | --- |
| `get_spell_work_chance` | 7 | Separate canonical artifact calls, corrected switch routing and shared hero resistance; header `IsMindSpell` |
| `border::Main` | 3 | Negative inactive-widget arm with dispatch in `else`, positive mouse-hit and selected scopes |
| `iconWidget::Main` | 5 | Positive mouse-hit and selected scopes, direct zero exits and ordinary `setPalette` |
| `searchArray::FindCombatPath` | 3 | Direction index propagates the successful scan through ordinary breaks |
| `downgradedCreatureType` | 3 | One breakable lookup failure scope |
| `combatManager::CastSpell` | 2 | Guarded redraw loops and separate exhaustion checks for Quicksand/Land Mine |
| Multiplayer widget handler | 2 | Connection-failure result with original cleanup order |
| System-options handler | 2 | Preference-change result and positive accepted-command scope |
| Main-menu handler | 1 | Confirmation result preserving the existing update assignments |
| `TTradeResourceWindow::Update` | 1 | Ordinary `ComputeTradeRatios` and its three recovered output locals |
| `CheckSetMouseDirection` | 1 | One failure scope containing the separate quick/computer guards |
| `ValidateVictoryLossConditions` | 1 | Direct final return for a valid loss-condition town |
| **Total** | **31** | **12 functions** |

The widget results refute the earlier claimed return-merging limit. In
`border::Main`, merely replacing each goto with a return had scored 91.7822%.
The positive selected scope first restores 100%; the negative inactive-widget
scope then removes the last goto without changing any of the 461 retail bytes.
Reversing the outer polarity instead gives 76.7079%. The icon handler reaches
99.9639% with all five jumps removed and its original palette-helper call.
Its 756-byte body differs only in the EDX-versus-ECX operand used to copy the
widget id at `+0x113` and `+0x117`; all relocation references agree. It is not
reported as byte-exact.

The trading-post boundary also resolves a misleading earlier local analysis.
Dreamcast line 1208 calls `ComputeTradeRatios`, and lines 1210..1213 read its
ratio and denomination outputs. Only the maximum output is unused in this
caller. Restoring all three output locals and the complete ordinary helper
removes the formatting join at unchanged 88.5391%; all five header consumers
were measured. Keeping only the copied arithmetic had hidden that boundary.

The spell-work result required correcting behavior before interpreting scores.
Retail's compressed spell tables at `+0x418/+0x45c` and creature tables at
`+0x494/+0x4b8` establish each destination. Resurrection rejects undead without
the damage-high test; Bless falls into the shared Fortune/Misfortune/Slayer
damage test; Precision shares Forgetfulness's shooter test. Stone uses the
Troglodyte pair, while Poison uses the living trait and Gargoyle pair. The
arrow-tower rejection is independent of the siege trait. Green/Red/Azure
Dragons reject levels through three, Gold through four, and Black Dragons and
Magic Elementals reject all levels. Diamond Golems take the normal path.

Mind immunity is the creature trait **or** the hero's Badge of Courage, and
hero resistance runs after every non-rejecting creature arm, including default.
The old body had inverted the trait and limited resistance to Dwarves. These
facts are established by retail control flow and corroborated by DC 505..507
and 564..565. Separate original artifact calls plus corrected scopes raise
88.5071% to 95.8839%; the header-defined `IsMindSpell` call raises that to
96.6018%. Its unsigned-byte signature and header boundary come from DC
`SpellDefs.h:345..346`; the recovered header definition uses `inline`, while
the palette and trade-ratio helpers remain ordinary functions. All 95
spell-header consumers were checked; no new inlining pin is introduced.

The native spell fixture imports the actual function, accessor and enum
values. It covers all 150 creature ids with a resistance-bearing hero, all 81
spell ids, pendant checks, undead/living/shooter restrictions, dragon levels,
Orb precedence, clamping and beneficial spells. Three deliberately wrong
variants must fail: inverted mind immunity, Dwarf-only resistance and the
Black-Dragon/Diamond-Golem substitution. This checks recovered behavior;
VC6 under Wine remains the matching verdict.

Two parser issues had obscured the controls. VC6 `.bss` records an allocated
size without file payload; `creaturetype.obj` has a 19,204-byte `.bss` in a
7,563-byte object. The CodeView reader now skips only uninitialized-section
payload bounds, while truncated initialized data still fails. The family
identity reader now handles anonymous namespaces defined in `.h` as well as
`.cpp`, stripping only the path/nonce and preserving basename, type and full
signature. This fixes the `TAutoStrPtr` reproduction control without changing
byte scoring. The failed earlier controls are excluded. The focused parser,
source-label, family and spell tests pass (34 tests).

The full build preserves all 4,752 identities, historical peaks and
`CUR <= MAX <= HIST`. Relative to `2359d5a4`, 4,748 current scores are unchanged:

| Function | Before | Current |
| --- | ---: | ---: |
| `get_spell_work_chance` | 88.5071% | **96.6018%** |
| `border::Main` | 94.9505% | **100%** |
| `searchArray::FindCombatPath` | 90.2669% | **92.2920%** |
| `iconWidget::Main` | 95.7040% | **99.9639%** |

Exact functions increase from 4,063 to 4,064. The full build passes at 96.40%
fuzzy and 96.14% executable matched. The baseline's 221 inlining pins remain
unchanged. The recovered helpers and source scopes do not imply closure of
the remaining non-exact callers.

Final contribution checks compare the actual extents and named relocations:
all 461 border bytes agree after relocation masking, and the icon differs only
at `+0x115` and `+0x118`, the register operands described above. The border's
linear assembly view also decodes embedded selector-table data as instructions;
its apparent two-row discrepancy is absent from the byte and CFG checks.
All three cursor calls and all 54 trading-post calls agree. The spell-work,
multiplayer and system-options call views flag only shifted self-references
to their switch tables; their actual helper call sequences agree.

Pathfinding's six differently named references are independently confirmed
folded template bodies: its pointer copy is the same 37-byte body as the
retail int copy, both empty vector destructors match the three-byte
`type_artifact` body, and both pointer insertions match the 521-byte
`widget*` body. Code and callee references agree in each comparison. The
main menu retains its existing extra string-cleanup delete call; the large
spell dispatcher retains earlier inlining/frame differences. Neither is
reported as closed.

The limits at that checkpoint are recorded at the affected functions. Mirror-image
result flags reach 99.9696%: only two initial ValidHex failure branches choose
the final return instead of retail's earlier return. Positive placement and
else scopes do not recover those destinations. Guarded large-obstacle picking
with positive placement reaches 97.7528%, below the exact join. Full town-loss
failure scopes fall to 87.4352..87.7111%, while its single final success return
is neutral. Multiplayer menu-result combinations reach at most 97.5668%, and
replacing the system-options outer widget-code switch falls to 85.1339%.
These measured alternatives do not establish a minimum possible goto count.

Integration also retains `ba9d07f2`'s native market-artifact pointer, ordinary
market-count helper, artifact accessors and `SetupNewTrade` boundary. The C++
and header changes merge without conflicts. Against that destination all four
improvements above remain and no current score falls; all historical peaks
from both branches survive. Its already accepted artifact-handler change from
90.6792% to 81.9322% is the only current-score difference from the isolated
goto result, with the fenced peak retained in HIST. The combined full build
passes at 4,064 exact, 96.40% fuzzy and 96.13% executable matched, with 220
remaining inlining pins. Both native market checks and the spell oracle pass
against the combined source. The trading-resource helper remains ordinary
and its update stays at 88.5391%.

## Completion pass

Starting from `06f2f4f7`, 25 finite source families exhaust **306 successfully
scored states and 235 distinct objects**. Unchanged parents, opposite-corner
controls and retained candidates reproduce. Every selected TU's complete
score vector is checked. The cumulative recorded search is 161 families,
1,555 successful states and 1,229 distinct objects, summed within their
separate compiler contexts; these counts include controls and rechecks.

The six-part Dreamcast/retail evidence pass was refreshed for all 37 owners
of the pre-pass 67 statements, with named-call and inlining reviews added.
The ordinary terrain helpers are reviewed through their emitted description
callers. The intro and five RMG owners have no older Dreamcast counterpart;
their retail code remains authoritative.

| Function | Removed | Adopted source form | Unchanged score |
| --- | ---: | --- | ---: |
| `choose_melee_target` | 1 | Separate positive defensive scope before common commit stores | 91.6697% |
| `applyLuckMagicTerrain` | 1 | Neutral-town return inside the existing ordinary helper | Caller 92.3623% |
| `drawShroud` | 2 | One breakable cloud scope followed by the star fallback | 100% |
| `PowEffect` | 1 | Positive attack-threshold arm with `else continue` | 96.2927% |
| `HillFortWindowHandler` | 1 | OK arm owns the existing message stores and forward return | 91.9430% |
| `hasMultipleAdjSimilarSpans` | 1 | Initial all-matching scan returns false directly | 100% |
| `slider::Main` | 1 | Widget-state handled result after the inner switch | 100% |
| System-options handler | 1 | Default widget command returns consumed directly | 94.3957% |
| **Total** | **9** | **Eight functions; six functions and three files cleared** | |

Each winning COFF function contribution equals its unchanged parent after
masking relocation bytes, and every relocation's offset, kind, symbol and
raw addend agrees. Function-local switch data is included. The production
objects after formatting and comments reproduce those same contributions.
This is stronger than the project's relocation-name-insensitive score alone.
No helper body is pasted into a caller, no inline declaration is changed,
and no inlining control or release-budget operation is introduced.

Several useful negative controls are superseded only in part. `drawShroud`'s
combined positive guard still loses 52.2802 points, but separate exits from a
single scope preserve all 584 bytes. A direct slider-state return still loses
0.0123 points, while the handled result preserves all 1,184 bytes. The initial
ring scan admits a direct return; either later return changes which duplicate
false epilogue receives the branch. The earlier all-or-nothing failures did
not establish that every site had to remain.

Named-call review keeps existing non-exact residuals explicit. `DoCombat`
expands `CCombatInitMsg`'s destructor into three string cleanup calls where
retail retains it. `oldmain` still expands ordinary multiplayer/load-picker
and drawing helpers that retail calls; the canonical source calls are already
present. Morale description retains an extra string `_Eos` call, town dispatch
expands string `_Tidy`/`_Eos` calls, swap dispatch retains an extra `sprintf`,
and terrain repair expands one coordinate constructor retained by retail.
These are function-matching work beyond the bounded goto investigation.
Self-relative switch-table offsets are data references, not missing helpers.
The logging calls reach retail's folded empty `ret` body at `0x5bc690`;
`DoBolt`'s sine/cosine references still have unclaimed CRT labels. Unchanged
score or aggregate call count alone is not used to declare these functions
closed.

The full `homm3 build` passes for the adopted source context: all **4,752**
CUR/MAX/HIST triples are unchanged, **4,064** functions are exact, linked
fuzzy match is **96.40%**, and executable matched bytes are **96.13%**.
All **220** existing inlining pins are preserved. Integration with later
workspace changes is checked separately against the incoming baseline.


## Final integration and newly introduced PCX sites

The combined tree includes destination `dab178a0`. Its Victor-library work
introduced two additional gotos after the original inventory. Both received
the Dreamcast/retail evidence pass and independent source-family controls.
The palette reader has no Dreamcast counterpart; `loadpcx` has only the older
public API stub, so retail governs both bodies.

The palette reader replaces `copyPalette` with a positive header-fallback
scope after the extended-palette read. All seven states (unchanged parent,
do/for read scopes, bool/byte/int fallback results and the positive scope)
emit one identical object. The loader replaces `copyRow` with a bool result:
nibble, indexed and completed RGB rows set it before the common copy; partial
RGB planes retain their `continue`. A byte result is identical. An owned
nibble copy scores 76.6737% and moving nibble to the indexed fallthrough scores
53.9655%, against the retained 78.4456%.

Both adopted functions preserve their incoming instruction/data bytes and
all relocation kinds, symbols and addends: **315 bytes/eight references** for
the palette reader at 92.5688%, **1,204 bytes/23 references** for `loadpcx` at
78.4456%. These two exhausted families add twelve successful states and four
distinct objects. The full recorded search therefore contains **163 families,
1,567 states and 1,233 distinct objects**, including controls and rechecks.

The two newly introduced sites are also removed, leaving the same **58**
survivors from the original inventory at that checkpoint. Its Markdown
disposition table was checked against the integrated source, including
repeated-label counts; the later pass below removes four of those sites.
The integration full build passes with **4,764 unchanged CUR/MAX/HIST triples**,
**4,073 exact functions**, **96.38% linked fuzzy match**, **96.38% executable
matched bytes**, and **218 existing inlining pins**. The additional functions,
units and two removed pins belong to the incoming workspace work; this audit
introduces no inlining controls or function-score loss.

## Further shared-action scopes

A fresh full checkpoint at `b843a75d` supports six new finite families over
six remaining owners. All **22 successful states and 19 distinct objects**
are exhausted, with unchanged-source/opposite-corner controls and retained
objects reproduced. These are new switch-break and enclosing-scope models,
not reruns of the earlier direct-return/flag families. The cumulative record
is **169 families, 1,589 successful states and 1,252 distinct objects**, summed
within their contexts and including controls.

The Dreamcast dossier, assembly blocks and inline clues, plus retail summary,
structure, candidate-source, named-call and inlining views, were refreshed
before the probes. The following four removals preserve each full function
contribution, including local data and every relocation kind/name/addend:

| Function | Removed | Retained source form | Bytes / references | Score |
| --- | ---: | --- | ---: | ---: |
| `CampaignWindowHandler` | 2 | Breakable dispatch scope before common message stores | 621 / 43 | 84.4576% |
| `GetBuildingInfo` | 1 | Separate Extra/Special tests in one `for`/`break` scope | 824 / 22 | 100% |
| `advManager::do_event_witch_hut` | 1 | Learning returns after `GiveSS`; rejection arms share an ordinary dialog tail | 424 / 20 | 100% |

Campaign `do` and `for` scopes are identical. Moving only the selected-campaign
fallthrough also works but leaves the keyboard goto, so the full scope is
retained. Both building-description guard polarities are exact with `for`;
`do/while(0)` gives 99.9864%, and switch fallthrough gives 98.0918%. The former
combined predicate remains at 97.7551%; it was not a general limit on sharing
the custom-description action.

The witch-hut result preserves the separate human guards and visit-before-
decision order. Moving the no-skill arm into an early return also keeps this
function exact, but lowers `monsters_sell_out` from 100% to 99.9517%. The nested
form avoids that collateral. Its prior refusal flags and text selector were
substantially worse; no new helper or inlining control is needed.

At that checkpoint the other three owners retained their gotos. A plain Holy Ground switch break,
with or without explicit default, lowers the morale-description caller from
93.1409% to 91.4420%. Independent multiplayer scopes for success and menu
exits lower 98.1199% to 87.2752% and 77.3978%. Enclosing the sound rejection
paths in one failure scope preserves their intended terrain-switch bypass,
but lowers 96.9031% to 24.7668% or 23.8079%, depending on local lifetime.
These losses are recorded beside the functions and none is adopted.

That checkpoint contained **54 sites**, including four backward jumps and
two terminal-return joins. All three changed functions are now goto-free;
one additional file is cleared. The remaining-site table is checked against
the new inventory, including every repeated label. These results still do
not establish a minimum possible goto count.

The adopted full `homm3 build` passes: all **4,764 CUR/MAX/HIST triples** are
unchanged from `b843a75d`, including **4,074 exact functions**. Linked fuzzy
and executable matched bytes both remain **96.38%**; all **216** incoming
inlining pins are preserved. Production objects after formatting reproduce
the three verified contributions, and its Markdown table covered all 54
remaining statements exactly once. The later pass below supersedes those
dispositions for the removed sites.

## Search arms, switch exits and completion results

The final source-scope investigation starts from `22f8b0fd`. Its 45 finite
families exhaust **248 successfully scored states and 151 distinct objects**,
including four replay/bolt rechecks after the adopted source changed their
TU context. Unchanged-source and opposite-corner controls reproduce, as do
retained candidates; no compiled state fails. The cumulative recorded search
is **214 families, 1,837 successful states and 1,403 distinct objects**,
summed within separate contexts and including controls and rechecks.

The Dreamcast/retail evidence pass was refreshed for all 28 pre-pass owners.
The following **23 removals** leave the 31 statements individually assessed
above. None requires an invented helper, false inline declaration, new
inlining control, dummy operation or release-budget adjustment.

| Function | Removed | Adopted source form | Compiled bytes / references | Unchanged score |
| --- | ---: | --- | ---: | ---: |
| `advManager::GetSoundId` | 2 | Trigger/object switch and terrain switch are opposite arms; switch breaks reach the invalid tail | 1504 / 101 | 96.9031% |
| `army::SetLuck` | 1 | Clover switch in a single do scope; neutral towns continue | 224 / 7 | 100% |
| `army::SetMorale` | 2 | Holy switch scope and full Evil Fog conditional scope | 316 / 13 | 100% |
| `armyGroup::GetArmyMorale` | 2 | Holy switch scope and full Evil Fog/elemental scope | 460 / 17 | 96.5625% |
| `armyGroup::GetArmyLuck` | 1 | Clover switch scope with neutral continue and original default | 240 / 7 | 100% |
| `applyMoraleMagicTerrain` | 1 | Ordinary helper keeps the good-town adjustment after a do/continue switch | 2108 / 126 | 93.1409% |
| `combatManager::PlaceLargeObstacle` | 1 | Matching pick arm owns placement and return | 264 / 9 | 100% |
| `advManager::DoCombat` | 1 | Remote completion continues from a do scope, destroying the wait dialog before aftermath | 5444 / 220 | 98.5379% |
| `game::ValidateVictoryLossConditions` | 2 | Failed town-team checks continue from one validation scope | 1791 / 5 | 90.0315% |
| `EarlySetup` | 2 | Found result with the original two explicit head-tested scans | 1251 / 122 | 99.5994% |
| `CreditsWait` | 1 | Normal frame in switch default continues the playback loop | 1032 / 57 | 100% |
| `ShowBorderedMovie` | 1 | Event-local done result checked after the switch | 248 / 17 | 100% |
| `CongratsWait` | 2 | Normal frame in switch default; key/mouse breaks leave playback | 884 / 52 | 100% |
| `TRmgZone::TRmgZone` | 1 | Chosen result gates the existing selected-town fallback | 208 / 1 | 100% |
| `combatManager::MirrorImage` | 1 | Valid fit arm owns the single placement/animation action and return | 1032 / 15 | 100% |
| `TSystemOptionsWindow::WindowHandler` | 2 | Do scope shares confirmation and command translation | 1526 / 96 | 94.3957% |

The byte counts are complete compiled COFF function contributions, including
local switch data and alignment; the morale helper is measured through its
emitted description caller. Each selected production contribution equals
its unchanged parent after masking relocation bytes, with exact agreement
in every relocation offset, kind, symbol and raw addend. Production objects
after formatting and evidence-comment edits reproduce these contributions.
Every selected TU's complete score vector is checked as well.

These results explain why the earlier negative controls were insufficient.
Obstacle and mirror-image placement inside the successful search arm preserves
the early failure destinations; post-search positive placement did not.
Keeping the CD scan headers while adding a found result is neutral; the older
flag probe also rewrote the headers. Evil Fog needs its conditional inside
the exit scope, while Holy Ground needs only the switch. A switch break for
sound rejection preserves the terrain bypass only when terrain is in the
trigger test's else. Remote aftermath and town validation use continue from
a single do scope, while the earlier break forms changed their emitted CFGs.

The old mirror-image note treated DC line 4650's search-to-placement transfer
as a reason to retain a source goto. The owned placement arm preserves that
transfer, the failure dialog at DC 4657/4659 and every compiled byte. The
line-table transfer does not require a particular C++ keyword.

The playback edit also changes four operand bytes in unchanged-source
`oldmain`: EDI and EBX exchange their two saved stack homes at `+0x129c`,
`+0x129f`, `+0x1373` and `+0x1376`, with corresponding restores paired. Its
78.4499% score is unchanged. This is reported as preserved scores and exact
changed-function contributions, not identical code throughout every TU.
Existing helper-inlining residuals listed above remain explicit.

The full `homm3 build` passes with all **4,764 CUR/MAX/HIST triples unchanged**
from `22f8b0fd`, **4,074 exact functions**, **96.38% linked fuzzy match** and
**96.38% executable matched bytes**. The incoming **216 inlining pins** are
preserved. The current-source inventory and the 31-row disposition table
agree exactly, including repeated labels.


Integration with `3423ece1` retains its native creature-bank tables, canonical
level-reader boundary and shared creature enums. The combined full build
preserves **all 4,764 incoming CUR/MAX/HIST triples**. Its **4,073 exact
functions**, **96.39% linked fuzzy match**, **96.38% executable matched bytes**
and **216 inlining pins** are
unchanged from that destination. The incoming bank improvement and three RMG
current-score changes remain as recorded there, with their MAX/HIST values
preserved; the goto changes introduce no additional score loss.

All 16 adopted contributions still reproduce their original control bytes,
relocation names and addends in the combined tree. The surviving RMG fit and
entrance-policy bodies also keep their code and references/addends after
normalizing only the anonymous-namespace path/nonce. The integrated inventory
still contains 31 statements, and its disposition table covers each one.
