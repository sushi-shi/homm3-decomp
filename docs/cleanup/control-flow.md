# Control-flow cleanup

This pass follows the HoMM1 `docs/reconstruction-debt.md` goto review and
HoMM2 commit `96352ca0cd444903742e4f2184d4a7668c828578` (move assignments
before their conditions). Counts are review inputs, not evidence of source
defects. Preserve operations, helper calls, lifetime boundaries and native
interfaces; verify the authored change with its configured retail compiler.

The starting revision is `eb0115861`. The earlier H3
[goto audit](../reconstruction/goto-audit.md) records prior probes, including
`CSaveGameEdit::IgnoreKey` direct-return and PCX shared-copy variants. Those
results belong to their stated compiler contexts, and are not overwritten
by this review. The worktree and generated experiments
are on the NVMe filesystem at `/tmp/homm3-cleanup-flow-20261102`.

## Reviewed candidates

The final cleanup retains four assignments moved before their conditions in
`hasMultipleAdjSimilarSpans`, which stays MAX 100%. The worker's game-only
comparison also kept `_setTriggerMask` at MAX 100% after replacing its
nested-search goto with a direct return. Integration rejected that replacement:
the complete `h3maped` comparison lowered the function's source-owned MAX
from 100% to 98.72%. The original goto is restored before publication.

The rejected forms supplied no new native source fact that justified changing
the existing code shape merely to lower a source-construct count. The editor
loss is an authored-source change, not unchanged-source CUR noise. No helper,
declaration, ABI, scan order, or sentinel changes are retained.

| Trial, not adopted | Starting MAX | Trial MAX | Disposition |
| --- | ---: | ---: | --- |
| `TObjectType::_setTriggerMask`: direct return from the nested search | 100% (`h3maped`) | 98.72% (`h3maped`); game remains 100% | Restored at integration; the game-only worker result did not cover the editor. |
| `CSaveGameEdit::IgnoreKey`: direct return instead of shared `ignore` label, keeping `GetKeyState` | 100% | 97.54% | Restored; reproduces the historical failed form in the current context. |
| `loadpcx`: give the nibble case its own `memcpy` and `break` | 100% | 84.17% | Restored; the single shared row-copy body remains. |
| `victorReadPcxPalette`: select the header read with `colors != victorPcxExtendedColors` | 100% | 98.12% | Restored; preserve the accepted extended-palette transfer. |
| `TOverviewWindow` constructor: assignment followed by a separate field test | 99.56% | 93.19% | Restored; the new test adds another vector-index operation. |
| Same constructor: Windows unconditional assignment/add, Mac-only comparison and fallback | 99.56% | 95.73% | Restored; source operation simplification changes compiler expansion context. The documented Windows assignment remains, not an equality test. |

Percentages are rounded measured/projected MAX values in the named contexts.
The trigger-return trial was initially banked in the worker's game report;
the integration editor result supersedes that acceptance. The other rejected
forms were restored before the worker checkpoint. `mark_AI_puzzle` was inspected
but not edited; its guarded alignment read remains a separate lead.

| Owner | Evidence and intended cleanup |
| --- | --- |
| `TObjectType::_setTriggerMask`, Windows `0x00514a60` | The first matching bit assigns `_m_triggerLoc`, then the existing `found` label only reaches `return *this`. A direct return preserves the game match but loses the editor match; retain the existing join and sentinel. |
| `TRmgTerrainPainter::hasMultipleAdjSimilarSpans`, Windows `0x005b6810` | The ring traversal updates a direction modulo `TILE_DIR_COUNT` before comparing with the start. Put each update before its condition; preserve wrap and final-run order. |
| `victorReadPcxPalette`, Windows `0x006043d0` | An accepted extended palette bypasses the header read. Preserve marker validation, the 16-color fallback, positive-handle condition, close/free behavior and conversion ordering when replacing the shared-copy jump. Retail-only library reconstruction. |
| `loadpcx`, Windows `0x00603e00` | The nibble decode jumps to the indexed row copy; complete RGB planes also reach that copy while partial planes continue the enclosing loop. Preserve all three paths and the top-of-function C local declarations. |
| `CSaveGameEdit::IgnoreKey`, Windows `0x0057cfe0` | Period returns ignored in both shift states, but the existing `GetKeyState` call must remain. A source simplification must not silently remove that external call. |
| `mark_AI_puzzle`, DC `0x115838` | The assignment occurs only for a nonnegative player. Any separation must preserve that short circuit and the `-1` to zero fallback. This helper is expanded by Windows callers. |
| `overview.cpp` generator listing | Windows assigns `CREATURE_GENERATOR_1` before the test; Mac compares. This is a documented platform difference, not permission to fix the Windows behavior by replacing `=` with `==`. |

## Validation

Commands and trial output live under ignored `build/cleanup-flow/`:
`first-compare.log`, `second-compare.log`, the overview native evidence pass,
and the source inventory. The source report remains separate from historic
[goto-audit](../reconstruction/goto-audit.md) counts. The worker's six-unit
game comparison reported no MAX movement: its two edited functions remained
100%, and the four restored trial owners retained their starting MAX.
`homm3 status update --write-readme` required a fresh all-unit fast report
after bootstrap; that game report was banked and README regenerated. These
are historical worker results, not complete cross-image validation.

Both changed shared TUs compiled under the pinned `h3maped` profile, but the
worker's partial editor delink failed with `overlapping data manifest
definitions` and missing unrelated header carriers. The coordinator's complete
editor build resolved that coverage gap and exposed `_setTriggerMask`'s
100% to 98.72% source-owned MAX drop (`build/cleanup-land.log`). Landing was
stopped before push, and the original goto restored. The four terrain-scan
condition cleanups remain. No manifest or gate was weakened.

During the worker trial, `homm3 mac build objecttype rmg_terrain` completed.
Seven of its nine available scored pairs are exact; 21 emitted pairs have unresolved references
and 13 claims lack full-TU bodies. Neither edited function received an
available score, so this is a compiler check, not a claim of their Mac byte
identity. No Mac manifest was added or changed.

The final goto total is **31**, unchanged from this pass's starting tree.
The worker's intermediate inventory of 30 was scoped to its direct-return
trial and is superseded by the integration veto. Four assignment expressions
were removed from conditions in the terrain scan.

## Remaining game goto leads

These are explicit follow-up leads, not claims that every retained jump is
necessary. Editor sources are reviewed by the separate editor lane.

| Source | Remaining operation requiring evidence before restructuring |
| --- | --- |
| `adventuremapwindow.cpp` | Hero locator controls and switch cases share hero/town rollover tails; default and out-of-range controls share generic help. Preserve each control range and the final rollover broadcast. |
| `objecttype.cpp` | The terminal first-trigger search join stays: its direct-return replacement was game-exact but lowered the editor to 98.72%. |
| `command.cpp` | Catapult target selection shares order emission. Remote combat action dispatch crosses the `CMessageKill` lifetime before common processing; preserve its destructor point. Existing local comments record prior structured probes. |
| `kb.cpp` | Campaign transitions re-enter `runGame` after setting game-over/start-event state. Recover the enclosing restart loop without repeating preceding campaign UI. |
| `events.cpp` | Auto-combat restores copied hero/army objects before joining `combatFinished`; the alternative path performs normal combat setup. Preserve both ownership and music/draw state. |
| `spells.cpp` | Lightning completion exits nested drawing loops before split generation and reaches shared cleanup. Preserve the cleanup and frame updates. |
| `swapmgr.cpp` | Left/right skill cases set side and index, then share the native skill-description/dialog scope. Keep that common helper path and its lifetime. |
| `townmgr.cpp` | Building-specific switch arms join one popup tail. Review case fallthrough and which cases bypass the popup before moving common work. |
| `soundmgr.cpp` | Driver-open retries, emulated-device handling and sample-rate fallback converge on a driver-result join. The exact current function has documented earlier structured alternatives; do not discard those findings. |
| `rmg_terrain.cpp` | A nested terrain-gap scan exits both loops when direction wraps. Preserve completed gap accounting and the later gap-selection phase. |

No artificial booleans, dummy operations, inlining controls, or source spelling
changes solely to steer compiler state are introduced by this pass.

## Bare blocks (lane C3, 2026-12-04)

`homm3 debt` row `bare-blocks`: 246 sites at the start, 127 after the pass,
each kept one with a `config/reviews/debt.tsv` row (a lone `{` site is named
by its first statement line). Every removal was gated by object identity
against the previous tree in each image that compiles the file; a changed
object was kept only where every changed function measured at or above its
MAX.

Removed (119): VC6 for-scope blocks around loops that re-declare their index
(the index is declared once before the loops: VC6 6.0 leaks a `for`
variable into the enclosing scope), plain scopes, and read scopes
`{ T v; f->read(&v, sizeof v); x = v; }`, which are the inline
`readValue<T>(f)` reader (customcampaign bonus readers, seerhut quest
loaders, `CGameHeaderInfoMsg::read`, `readVictoryCondition`).

Kept with a reason row:

| Kind | Sites | Reason |
| --- | ---: | --- |
| RAII scope | 76 | a modal window, DC, GDI selector, file or resource pointer (or the editor's `TPrimarySkills` array) is destroyed at the block's end, before the following code; the destructor point is in retail's object |
| case-arm scope | 8 | the arm's declarations follow guard `break`s, so later case labels must not jump past their initialization |
| EH region / local static | 7 | editor scopes whose removal changes the unwind tables or a local static's scope-numbered decorated name |
| Dreamcast lexical scope | 1 | `TSingleSelectionWindow` team headings (DC lines 2126..2143) |
| separate locals | 2 | `TNewMapDlg`'s two `CRect rect` scopes |
| flagged lever | 31 | a `FLAGGED FOR CLEANUP` note above the block gives the measured removal score of the exact function it keeps (seerhut quest loaders and writers, `readVictoryCondition`, `SCampaign::save`, the rmg object writers, `createWaterZoneIsland` 73.96, `TAdventureMapWindow`'s icon columns 98.49), or names a helper lead without a native boundary (rmg neighbourhood bounds) |

Lane RF (2026-12-04) settled the three blocks left to the matching lanes
and one flagged lever: the `TSingleSelectionWindow` flag-icon loop's block
went (object identical); `paintPoint`'s frame scope went (game
99.62 -> 99.09, a non-exact function's natural form; h3maped's exact copy
is identical); the editor's `initializeTraitsTable` primary-skill block
(`TPrimarySkills` has a destructor) and the prologue page's `{ BITMAP bm;`
block (its CDCs and selectors deselect the bitmaps before `SetBitmap`) are
RAII scopes.

The artifact and creature quest loaders read their list lengths with
`readValue<unsigned char>`. Mac reads one byte and immediately zero-extends
it in each loader (for example 0x166c00..0x166c14 and 0x1679a0..0x1679b4).
The two quest writers use `writeValue<unsigned char>` for their quest tag
and their final byte, returning the final write count. The six former
staging blocks are gone. All six Windows functions remain byte-exact.

In `mark_AI_puzzle`, Mac 0x147f94..0x147fb4 selects the player's alignment
or the sentinel -1 before testing that sentinel. Splitting the assignment
out of the condition preserves the guarded lookup and the Windows caller
`AI_attempt_puzzle_guess` remains byte-exact.

The quest guard reads its quest type through `readValue<unsigned char>`
and passes that value to the factory. Mac 0x1698f8 and 0x169948 load separate
byte slots in that order. The map reader reaches 100% on Mac (98.44%
previously). The savegame reader also reads its visited byte through the
value reader and returns nothing (lane GM2): its only caller ignores a
result, and the two reader temporaries then share the dead argument home as
retail's [ebp+8] and [ebp+0xb] do. Windows is exact for both readers (the
staged byte with a returned count measured 94.14%); Mac 98.33%.

Six further staging scopes were removed from the victory reader, campaign
writer and base quest writer. Mac 0x0d951c..0x0d9568 reads the three town
coordinates into separate byte slots. The victory-condition formats with
larger scalar fields use `lhbrx` or `lwbrx`. Windows remains 100% with
the typed readers. The campaign writer stores its filename length with
`stwbrx` at 0x099734 and its four 16-bit field sites with `sthbrx`.
The corresponding little-endian writes measure 99.99% on Windows.
The base quest writer passes its deadline to the by-value little-endian
writer (lane GM2): the parameter takes retail's dead argument home, where
the staged function-scope local measured 99.22%. Windows is exact for it
and for the eight derived writers that expand it.

Five RMG object writers now emit their reserved short through the same
by-value little-endian writer as the map trailer and campaign fields.
Mac stores each encoded scalar directly into its output slot (e.g.
0x230738, 0x2315b0, 0x231a34, 0x231ae8, 0x231bf4 and 0x250028).
The full-TU CodeWarrior objects emit those store instructions. The
five object writers, map writer and campaign writer are exact on Windows.
The map writer's byte result matters: returning the comparison directly
measured 96.18% in game and 97.62% in the editor.

The key tent setup and shipyard search have ordinary loop locals. Removing
the artificial scope measures 99.77% for game key tent setup. The island
painter and its level map retain a real lifetime boundary: both native
destructors run before the second pass writes the obstacle mask.

RMG's neighborhood scans clip the lower and exclusive upper bound of each
axis independently, in place: Mac river placement takes X/Y minima, then X/Y
maxima, while water-zone repair takes Y first for both pairs. Recovered
point, level and scan lifetimes remain in the caller; the five artificial
scopes are gone. Lane RM2 (2026-12-04) removed the per-axis helpers
(`getNearbyStart`/`getNearbyEnd`) an earlier pass had put under those
thirteen rectangles: they have no native boundary, and in
`repairWaterZoneBorders` both Windows images refute them (they pack the four
limits onto the min/max argument slots, frame 0x7c against retail's 0x84).
The rectangles are `max(c - r, 0)` and `min(c + r + 1, extent)` again; the
generator's scans read the extent through `getWidth()`/`getHeight()` (what
gives retail's frame in the repair, and CodeWarrior's better score in
`markBorderObjectArea` and `openConnectionPath`), the map's own scans read
the members (`openPathPatch` 74.35 against 50.65 on Mac). Both
whole-rectangle probes (by value and output reference) introduced a call in
the editor that retail lacks. With `isPassable()` restored in the repair's
first scan (Mac materialises the predicate) the repair scores 99.95% in the
game (was 99.54%) and its editor code is retail's (99.99%, was 99.41%; the
rest is one unnamed call target). The river and patch bodies stay exact.

The treasure group initializes its first position once and clears the
failed selection when its third fit fails. The targeted game stays exact;
the editor scores 97.84% and the Mac pair rises from 22.12% to 55.76%.
