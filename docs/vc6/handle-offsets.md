# Handle offsets as constraints on the original translation units

A function that is sensitive to the period-64 handle numbering
([handle period](handle-period.md)) is exact only for some residues of the
number of declarations ahead of its relevant handles. The original source had
one such number, so the residues at which a sensitive function is exact are a
constraint on the original translation unit: every sensitive function of a
unit has to fit the same story. This page records the measured residues for
all three images and what they say (lane TS, 2026-12-05, tree 615018541).

## Method

For each unit, the IL is captured once and replayed through the trace shim at
declaration offsets k = 0..63 (every handle of the unit raised by k, as k
declarations at the top of the source would; [unstable state](unstable-state.md)).
The phase flag is left as captured: a declaration edit cannot give a function
that is not first in its unit phase 0. Every distinct assembly is scored with
the build's objdiff, so the numbers are the ones the ledger banks.
`homm3 vc6 compile-m UNIT --score` measures the same axis together with the
phase and callee-order axes.

Offsets are relative to the tree: k = 0 is the current source, k = 21 means 21
handles more ahead of the relevant handles, and k = 43 is the same as 21
handles fewer. Handle costs per declaration are in
[handle order](handle-order.md) §2 (a typedef 1, an enumerator 1, a prototype 1
plus one per parameter, a struct 9 plus one per member).

Units swept: every unit with a ledger row of MAX at or above 90 that is not
exact, every unit of the count-sensitive table
([link layout](../reference/link-layout.md#count-sensitive-functions)), and
the editor units with an exact row whose CUR has dipped: 69 units. In 51 of them no
function varies over the 64 offsets; their residuals are source. Those units:
game advmgr, ai, ai_player, artifact, bottomviewsubwindow, castle,
combatresultswindow, exec, mainmenu, overview, puzzlewindow, recruit,
resourcemanager, rmg_terrain, rmg_voronoi, search, seerhut, smackmgr, spells,
town, townmgr, tradpost, viewarmywindow, viewwrld, winmgr; h3maped
ArtifactsDlg, artifact, BlackBoxPropsContentsPage, cspriteframe, DIBSection, FindDlg, GameMap, GameMapHeader, Generator, GUIGameObject, Hero,
HeroPropsGeneralPage, MainFrame, MapEditWnd, MapView, objecttype, random_object_placer,
rmg (every non-exact row of the editor's random map generator), rmg_terrain, rmg_voronoi, TimedEvent, Town; h3ccmped CampaignDoc,
EditCrossoverScenarioOptionDlg, MainFrame, ScenarioPropsStartingOptionsPage.
`executive::CallManager`, `town::initialize_spells` and the editor's
`makeArtifactComponentMask`/`makeArtifactSlotMask` from the count-sensitive
table no longer vary at all.

## The functions that vary

| image | unit | function | k=0 | exact at k | other classes (score: k) |
| --- | --- | --- | ---: | --- | --- |
| game | army | `army::do_attack(army*, int)` | 100 | 0..11, 14..34, 36..45, 47..51 | 99.96: the rest |
| game | campaignbrief | `TCampaignBrief::TCampaignBrief` | 99.78 | - | 99.96: 45 |
| game | command | `combatManager::GetCommand` | 100 | 0..16, 38, 40..63 | 99.95: 17..37, 39 |
| game | customcampaign | `t_crossover_options::getText` | 95.31 | - | 95.95: 60..62 |
| game | events | `advManager::DoCombat` | 100 | 0..31, 34..55, 58..63 | 99.62: 32..33, 56..57 |
| game | events | `advManager::monsters_sell_out` | 100 | 0..1, 3..63 | 99.95: 2 |
| game | game | `game::TransmitSaveGame` | 99.98 | 9..29, 42..45, 49..51, 53, 57..59 | - |
| game | hero | `hero::GiveArtifact` | 100 | 0..5, 25..63 | 99.91: 6..24 |
| game | initialize | `initialize_game_data` | 90.14 | 21..22, 27..29 | 97.04: 20, 23..26, 31..32, 37..46; 96.06: 47..49; 94.07: 33..35; 63.19: 36; 26.16: 30 |
| game | kb | `oldmain` | 89.13 | - | 89.13 (other bytes): 43..47; 89.06: 6..42, 59..63 |
| game | philai | `AI_enter_town` | 100 | 0..5, 17..63 | 99.97: 6..16 |
| game | rmg | `type_random_map_generator::writeMapHeader` | 99.99 | 1..4, 13..16, 37..47, 55..56 | - |
| game | rmg | `type_quest_creature_def::generate` | 100 | 0..2, 14..63 | 99.73: 3..13 |
| game | sacrifice_window | `type_sacrifice_window::create_artifact_widgets` | 100 | 0..4, 7, 10..17, 19..63 | 99.59: 5..6, 8..9, 18 |
| game | singleselectionwindow | `CEnterNameEdit::OnKeyPress` | 100 | 0..25, 31..57, 61..63 | 99.89: 26..30, 58..60 |
| game | singleselectionwindow | `CEnterNameEdit::OnKillFocus` | 100 | 0..27, 58..63 | 99.87: 28..57 |
| h3ccmped | Campaign | `TCampaign::_TImpl::importText` | 100 | 0..3, 13..15 | 99.99: the rest |
| h3ccmped | ScenarioPropsSheet | `TScenarioPropsSheet::TScenarioPropsSheet` | 100 | 0..15, 18..29, 39..49, 51..63 | 99.98: 16..17, 30..38, 50 |
| h3ccmped | CampaignMapWnd | `TCampaignMapWnd::initialUpdate` | 90.41 | - | 89.00: 10..14 |
| h3maped | MapDoc | `TMapDoc::TMapDoc()` (MAX 100, CUR dip) | 96.29 | 6..10, 15, 18 | - |
| h3maped | TileVRuler | `TTileVRuler::TTileVRuler` | 100 | 0..5, 10, 14..27, 40..52, 57..60, 62..63 | 99.63: the rest |

`CEnterNameEdit::OnEnter` also has two assemblies (k = 31..60 differ) but no
ledger row to score.

## Joint constraints per unit

A unit with one sensitive function has no internal constraint beyond that
function's window. Where a unit has several, the exact rows must stay exact:

| unit | offsets that keep every exact row exact | non-exact row that fits |
| --- | --- | --- |
| events | all but 2, 32..33, 56..57 | none needed |
| singleselectionwindow | 0..25, 61..63 | none needed |
| army | all | `do_attack` at 0..11, 14..34, 36..45, 47..51 |
| initialize | all | `initialize_game_data` at 21..22, 27..29 |
| rmg (game) | 0..2, 14..63 | `writeMapHeader` at 1..2, 14..16, 37..47, 55..56 |
| game | all | `TransmitSaveGame` at 9..29, 42..45, 49..51, 53, 57..59 |
| Campaign (h3ccmped) | 0..3, 13..15 | none needed |
| MapDoc (h3maped) | all | `TMapDoc()` at 6..10, 15, 18 (top of the source; see below) |

Every unit with a non-exact sensitive row therefore has a single consistent
shift; no unit needs different shifts for different functions. The offset
axis is a uniform shift, though, and most of these functions' relevant handles
are not created in one place (where they are: [state impact](state-impact.md)
§4). A real edit is uniform for a function only when it lies ahead of all of
that function's relevant handles.

**Across units.** A shared header edited by d handles moves every includer
whose relevant handles follow it. `initialize_game_data`, `do_attack` and
`TransmitSaveGame` all accept d = 27 (and `hero`, `philai`, `events`,
`sacrifice_window` keep their exact rows there), but `GetCommand` (exact only
at 0..16, 38, 40..63) and the `CEnterNameEdit` pair (0..25, 61..63) do not, so
such a d must come from a header that `command.cpp` reads behind `cmbtmgr.h`'s
`wallTargets` (or not at all) and that `singleselectionwindow.cpp` reads behind
its relevant handles.

## What each window says

**`initialize_game_data`.** Its 22 relevant handles are created in `town.h`
(`town::included_buildings` at the class, the two externs) and by the file
statics of `initialize.cpp`, which follow the includes directly, so any
declaration count change in the chain ahead of `town.h:496` is a uniform
shift: `va.h`, `terrain.h`, `town.h`'s head and its chain (`town_type.h`,
`armygrp.h`, `abstractfile.h`, `artifact_type.h`, `creature_flags.h`,
`spellschool.h`, `spelleffect_type.h`, `struct.h`, `message_record.h`,
`videogamestate.h`, `terrain_type.h`). The last flip: exact at 9eded0bbe,
90.14 at 06a3b86be, which replaced `message`'s invented anonymous union
(`extra`/`m_extraText`) by Dreamcast's plain `int extra` (type 0x4821). That
edit is evidenced, so the original had other declarations here that the tree
lacks, 21..22 or 27..29 handles of them (or 35..37 or 42..43 fewer in total).
The Dreamcast census (`homm3.analysis.native_census`) lists one undecided
Dreamcast record in these headers: `TCreatureType::kNumAlignedCreatureTypes`
(1 handle). Restoring the union on today's tree was measured (2026-12-05):
it costs 9 handles (front-end high-water 253 against 244), gives `do_attack`
100, leaves `initialize_game_data` (90.14), `TransmitSaveGame` (99.98) and the
`TCampaignBrief` constructor (99.78) where they are, and drops the exact
`AI_enter_town` (99.97) and `create_artifact_widgets` (99.59), as their
windows predict. At 9eded0bbe the union fitted `initialize_game_data` and
`TransmitSaveGame` (both 100; `do_attack` 99.96), so no state of the tree had
the three agree on it: their common residue +27 is not this header's count.
Not restored. Open.

**`army::do_attack`.** Measured with real compiles: 9 typedefs at the top,
after the includes, or directly above `do_attack` (line 1736) all give 100;
27 directly above it gives 99.96. The window is set by string literals created
after line 1736 (`CheckLuck`'s `"goodluck.82m"`, [state impact](state-impact.md)
§4), so every declaration, local and block in `army.cpp`'s bodies ahead of
`CheckLuck` counts as well as the headers. **Closed by source (2026-12-11,
lane OU):** the body itself was not SoD's. Written as the /Od SoD 3.1 build
has it (0x47e6e0: a `special` bool declared first, one reassigned `hex`
local, the frame-row if / else-if chain, direct `group` / `index` marking of
the target and the stack behind it; the invented `markForEffect` helper
gone) no handle shift reaches retail any more (two classes, best 99.98), and with Complete's `get_owning_side()` at the self-marking
site it is exact (an inline getter's result not advancing the rotation).
Later campaignbrief header work (9e9686046, three inline forwarders in
`customcampaign.h`, which `game.h` reads) moved `goodluck.82m` out of the
window again (+20; the /Od `LoadResources` and `initialize` forms then -6).
**Closed by source again (2026-12-11, lane OA):** `range_attack()` and the
splash loops of `range_attack(army*)` in their /Od SoD 3.1 forms (0x47cd30
equal at /Od, also Mac-exact; 0x47c4a0's hex as one conditional expression
and nested tests instead of `continue`s) put it at 0x1762c, exact at
-28..+1 and -44..-30. Measured costs on the way: three named locals +3;
each `if`/`else` pair of assignments replaced by one conditional expression
-2 (two loops, -4); the five `continue`s and the tail's early `return`
replaced by nested tests -2 in all. Statements, not only declarations,
move the count.
`kb.h`'s six constant enums turned into `#define`s (lane OT3, for the
`TCampaignBrief` constructor) put it at 0x175f3 (99.96). **Lane OA2
(2026-12-11):** every army.cpp body ahead of `CheckLuck` brought to its /Od
SoD 3.1 form where retail stays exact (283 -> 294 /Od-exact army
functions; only Complete's own changes remain: `GetObstacle`'s index
argument, the `ScrollTo`s, `GetName(numTroops - dead)`, `GetNumFrames(0)`,
`get_owning_side()`). Measured per change: the two sample early returns +2,
`add_aura`'s nested tests -1, `animate_missile`'s conditional expression -2
and its `const` 40 +1 and unguarded loop -1, `SetLuck`/`SetMorale`'s empty
disqualifier arms +3 each, `WalkTo`'s two `attributes` locals +2, the
Gorgon's reused `stares` (no `dead`) -1, `DrawToBuffer`'s `selected` +1,
if/else `drawX` +2, two number-box constants +2, the count and effect
flags read without reusing `x` -1, the missile switch's two SoD arms +2;
moves, reorders, braces, breaks for returns and `+=` cost 0. Net 0x175ff,
one short of the window (0x17600..0x1760b, 0x1760d..0x1762d). The SoD form
of `get_clockwise` (parameter reassigned) is contradicted by retail (best
99.98 at every offset) and is not used. Closed with one flagged lever: a
`bool scrolled` result local in `animate_missile`'s flight loop (fly.cpp's
spelling of the same pair), goodluck.82m at 0x17600, exact at +0..+11 and
+14..+34: no margin below.

**Update, 2026-12-13.** Restoring `inputManager::MAX_NUM_MESSAGES` and
`font::MAXFONTPAL` alongside the message allocator and graphics cache
changes puts the literal at 0x16c8c with `scrolled`. That is residue 12,
where `do_attack` drops to 99.96%. Dreamcast lines 1335–1336 test
`ScrollTo` directly. Removing the temporary restores all 103 Complete
functions in army.cpp and raises SoD's `animate_missile` from 90.71%
to 96.83%. The debug game calls `UpdateScreen` directly.

**`game::TransmitSaveGame`.** Mostly literals first used in its own body; the
window (21 of 64 residues) is reached by any count change ahead of line 8622
of `game.cpp`. Open.

**`TMapDoc::TMapDoc()` (h3maped).** Exact in the ledger (MAX 100); CUR fell to
96.29 at 25b471bf8 (measured by compiling each commit's source and headers:
a4644cb41 100, 25b471bf8 96.29). That commit made `editor/GameMap.h` include
`artifact_type.h` and retired the editor's own `kNumArtifacts` and edition
counts. The function's relevant handles are split: `_afxPchNil` comes from
the precompiled MFC headers (`stdafx.h`), the two `TMapDoc` vftables and
`TGameMap::TClient`'s from the sources behind it. Real compiles with typedefs
placed directly behind `#include "Editor/stdafx.h"` give 100 at +3..7, 12 and
15 (all 63 counts tried), which is the window for any edit in `MapDoc.cpp`'s
own include chain. The same sweep on each commit's own tree gives -1..7, 12,
15 at a4644cb41 and 1..9, 14, 17 at 25b471bf8: the commit moved the unit by
-2 handles modulo 64 (the old `GameMap.h` declared `enum { kNumArtifacts =
144 }` and `enum { kNumRoEArtifacts = 127, kNumABArtifacts = 129 }`, 5
handles, and did not read `artifact_type.h`, about 150). Undoing it alone
gives +2 today, outside the window. Whether the original `GameMap.h` read `artifact_type.h` is
not known either way. Loki's `TMapDoc::onPlacingRiver(bool, unsigned int,
unsigned int)` and `onPlacingRoad` (4 handles each) are undecided native
records of this class; Windows routes those updates through private
`TRiverMap`/`TRoadMap` bases (RTTI), so they are not adopted on count alone.
Open; flagged as an exact row with a CUR dip.

**`type_random_map_generator::writeMapHeader`.** Mostly literals in its own
body, so the whole of `rmg.cpp` ahead of it counts; `generate` (exact, safe
-50..+2) rules out +3..13. The other non-exact rows of both images' random
map generators do not vary. Open.

**`TCampaign::_TImpl::importText` (h3ccmped).** HIST 100; its ledger CUR has
alternated between 100 and 99.9866 with header churn since 2026-11-29.
2026-12-12 (lane FY2): exact again. Its ten relevant handles are all made in
headers (`basic_string::npos`, `TAllocationFailure`'s message and vtable,
`akCampaignMapTraits`, `TImportTextFailure`'s vtable, the five label strings
of `CampaignEditorText.h`), so no body of `Campaign.cpp` counts, and it is the
only function of the object that varies (`compile-m`, 64 offsets). The
project's `_MBCS` (+430 handles on top, i.e. -18) had taken the unit out of
its window (then +5..+7 or +16..+41 at the top; +5..+7 or +16..+18 ahead of
the strings alone). `Campaign.cpp` now reads `bitset_iterator.h` behind
`Campaign.h` instead of ahead of `campaignmap.h`: `akCampaignMapTraits`
stands 137 handles lower and Campaign.h's symbols 28, and the state is exact
for -4..+7 handles at every point ahead of the strings. The header's place
has no other trace in the object (same sections, function order and RTTI
groups), so retail's bytes of this one function are what decides it; the
orders measured are beside the function.
2026-12-19: 99.99 again since 2026-12-14; exact once `Campaign.cpp` stopped
reading `campaignmusic.h` (16 handles between `akCampaignMapTraits` and
`TImportTextFailure`'s vtable, read since 2026-12-18 for one invented
constant). The windows above are that tree's; the same removal puts the
map's RTTI group in retail's place (the constructor's note).

**Not reachable by a count:** `TCampaignBrief` constructor (best 99.96),
`t_crossover_options::getText` (95.95 at -2..-4; a MAX lead if a
natural edit of that size turns up), `oldmain`, `TCampaignMapWnd::initialUpdate`.

**Not the build's precompiled header** (lane OY, 2026-12-11). Developer
Studio's one `.pch` per project, reused by a source whose includes it
prefixes, shifts that source's own symbols by exactly +1 handle when
another source wrote it ([runtime link](runtime-link.md), "What a reused
`.pch` changes"), and no other way; none of the windows above contains
+1. Measured on the real objects: `campaignbrief`, `hero`, `game`, `kb`
(and `rmg`, whose profile is `/YX` already) on `/YX` reading a `.pch`
another source wrote of their first 1, 4 or all includes, `events` of 1 or
all, leave `TCampaignBrief` (99.82), `GiveArtifact` (99.91),
`TransmitSaveGame` (99.98), `oldmain` (93.22), `writeMapHeader` (99.99) and
`monsters_sell_out` (99.95) where they are, and every other function of
those units exact. `/Yu`, which could load another source's header set,
reverses an object's `.bss` ([data layout](data-layout.md) rule 6) and
these six objects' `.bss` follow the walk in retail, so they did not read
one that way.

## Margins of the exact rows

A header edit that moves a unit by an amount outside these windows breaks the
row (CUR only; the MAX rule applies):

| function | safe shifts |
| --- | --- |
| `GetCommand` | -24..+16 |
| `DoCombat` | -6..+31 |
| `monsters_sell_out` | -61..+1 (not +2) |
| `hero::GiveArtifact` | -39..+5 |
| `AI_enter_town` | -47..+5 |
| `create_artifact_widgets` | -45..+4 |
| `OnKeyPress` | -3..+25 |
| `OnKillFocus` | -6..+27 |
| `type_quest_creature_def::generate` | -50..+2 |
| `TTileVRuler` constructor | -2..+5 |
| `TScenarioPropsSheet` constructor (h3ccmped) | -13..+15 |
| `TCampaign::_TImpl::importText` (h3ccmped) | +0..+3 at the top (+13..+15; also +24..+26 behind `akCampaignMapTraits`, -21..+15 behind `TImportTextFailure`'s vtable) |

## Open items

Each is a precise target for whoever finds the declarations the original had:

* `initialize.cpp` chain ahead of `town.h:496`: +21..22 or +27..29 handles.
* `army.cpp` ahead of `CheckLuck`: +8..11, +26..27, -16..-13 or -5.
* `game.cpp` ahead of `TransmitSaveGame`'s literals: +9..+29 (and other windows above).
* `MapDoc.cpp` behind the precompiled header: +3..7, +12 or +15.
* `rmg.cpp` (game) ahead of `writeMapHeader`'s literals: +1..2, +14..16, +37..47 or -9..-8
  (keeping `generate` exact).

Lane EL (2026-12-05) saw the game rows above move with header enumerators
alone: `campaignbrief.h`'s nine `ECompleteDifficultyId` members moved
`army::do_attack`, `hero::GiveArtifact`, `create_artifact_widgets` and
`CEnterNameEdit`'s handlers; `window.h`'s two `TStatus` members moved the
same family before them and none after them (rows in
[link layout](../reference/link-layout.md#count-sensitive-functions)).
Counted with handle order §2 (an enumerator is one handle), nine handles
ahead in `campaignbrief.h` and two in `window.h` are points on the k axis of
those units; the measured windows above predate both.
