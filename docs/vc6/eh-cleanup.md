# The EH cleanup transcript — a wall class the three solvers cannot see

*Opened 2026-08-14. Tool: `homm3.vc6._eh`, surfaced by `homm3 vc6 diagnose`
as the `eh signal` line and routed ahead of `predict-inline`.*

## What the signal is

A `/GX` function that owns anything destructible carries a **state variable**
at `[ebp-4]`. `mov [ebp-4], N` says "a throw from the region that follows
enters unwind-map entry N". The ordered list of those immediates is therefore
a **transcript of the function's object lifetimes**, and it sits in `.text` on
both sides — no compile, no model, no inference.

That makes it orthogonal to everything else in this area:

| solver | reads |
|---|---|
| `predict-inline` | the out-of-line CALL multiset |
| `why-branch` | the CFG |
| `why-reg` | register bindings |
| **the EH transcript** | **object lifetimes / which regions can throw** |

None of the first three notices that retail's body opens one **more** cleanup
region than ours — i.e. that retail constructs a temporary we never wrote, or
that a call we constant-fold is a call retail could throw from.

## Matching catch structure does not prove the try entry point

PR #199 closes `game::NewMap(const char*, ...)` at `0x004c0520` by moving
path-buffer construction before `try`. Only `TGzFile` construction, the
stream-based `newMap` call and stream lifetime remain inside the typed
`TOpenFailure` catch. The string operations, filename and helper calls are
unchanged. Against the current Complete profile this raises 99.38% to 100%
(all 262 bytes), with no regression among the other 293 `game` rows.

The committed investigation explains the missed case. `dd05dd894` classified
the zero-state store as compiler bookkeeping after comparing instructions,
returns and the catch/funclet graph. `61a852c33` recorded stream-scope and
success-return variants, but retained path preparation inside the protected
region. These controls did not test where that region starts. The comment's
claim that this was not an unrecovered source action was stronger than the
evidence. Moving the try entry lets VC6 reuse the already-zero EAX for its
state store instead of materializing zero separately.

When only an EH-state store differs, inspect the **first protected statement**
and the preparation preceding object construction, as well as lifetime ends,
catch types and unwind maps. Equal CFGs, calls and catch graphs do not establish
equal protected instruction ranges. Test meaningful scope boundaries before
classifying the residual as compiler-state noise; do not add dummy operations
or artificial cleanup scopes.

### Other explicit try/catch bodies below 100% MAX

Audit snapshot after merging #199 (`2e1b91c80`): game scores are from the fresh
VC6 comparison; editor scores are their committed ledgers, not new editor
measurements. The inventory covers authored C++ `try` bodies in configured game
and editor sources and headers. It excludes generated/runtime/STL exception
machinery without an authored try body. The header-defined
`SavedGameHeader::Load` is already 100%.

| Image | Function | VA | MAX | Scope review |
| --- | --- | --- | ---: | --- |
| Game | `game::TransmitSaveGame` | `0x004cafd0` | 97.4264% | Filename/preparation already precede the narrow `TGzFile` open/write catch; first instruction mismatch is later in transfer-init construction. |
| Map editor | `TArtifactsDlg::_insertItem` | `0x00404e90` | 90.5556% | Nested catches roll back inserted list/slot state; recorded residual concerns component-iteration loop layout. |
| Map editor | `ResourceManager::Open` | `0x004dbe40` | 99.9737% | Outer error conversion and inner archive cleanup have distinct scopes; the game copy is exact. No equivalent path-preparation error established. |
| Campaign editor | `TCampaignScenarioMap::TCampaignScenarioMap` | `0x0040a1f0` | 99.9062% | Version preparation already precedes try; recorded residual is the stream wrapper's stack slot. |
| Campaign editor | `loadCampaign` | `0x00413600` | 94.5946% | Source records three retail protected-state ranges; buffer construction precedes the first read catch. Temporary/inlining differences remain. |
| Campaign editor | `TGzInflateBuf::TGzInflateBuf` | `0x00425700` | 93.4988% | Nested bool catches restore consumed magic bytes; buffer and zlib setup already precede them. Other image copies are exact. |
| Campaign editor | `ResourceManager::Open` | `0x00444ea0` | 99.9737% | Same shared source as the map-editor row; no new scope fix claimed. |

For `TransmitSaveGame`, the fresh comparison has 122 matching CFG blocks,
63 matching branches, 101 matching call entries and 172 matching references.
Its first difference is at caller offset `+0x31a`, in the later
`CGameTransmitInitMsg` construction, rather than the compressed-file try block.
The other rows are investigation leads, not claims that catch movement will
improve them. PR #199's available Mac `game` comparisons also preserve all 77
banked pairs; this wrapper's exact Mac comparison remains unavailable because
an anonymous TOC literal is unresolved.

### Follow-up reconstruction of the seven rows

Targeted VC6 comparisons on 2026-11-03 measured the following six rows at 100%:

| Image | Function | Recovered difference |
| --- | --- | --- |
| Game | `game::TransmitSaveGame` | Dreamcast's `pConfirmMsg` initialization before the transfer-init message and named `iReturn`; both destroy-player messages are full-expression temporaries passed directly to the send call. |
| Map editor | `TArtifactsDlg::_insertItem` | An explicit find/break/increment loop preserves the retail fall-through exit and back edge, with the existing iterator and predicate helpers. |
| Map editor | `ResourceManager::Open` | The call at `Open+0x57` targets the 17-byte cdecl `std::_Construct<int>` at `0x004de4d0`; recover that linked copy's claim. |
| Campaign editor | `ResourceManager::Open` | Placement incorrectly folded two archive finders referencing different members of the same table. Include relocation addends in folding identity to retain the table's proven extent. |
| Campaign editor | `TCampaignScenarioMap::TCampaignScenarioMap` | Construct the borrowed stream wrapper before `try`: retail initializes its frame slot before entering protected state 4, and its try covers states 4..14. |
| Campaign editor | `loadCampaign` | Raw first-field read, early difficulty-bool capture, explicit version-mismatch increment/continue and canonical string `empty()` calls recover the retail expansion and lifetime decisions. All 39 unwind predecessors and three protected ranges agree. |

These are measured candidate results from targeted VC6 comparisons.
The artifact loop's older compact spelling was borrowed from a different Loki
function (`ObjectPaletteWnd.cpp:84`); it was not native evidence for this body.
The resource fixes change target identification, not the shared Open algorithm.
The map-editor refresh also exposed a manifest conflict: a legacy folded data
alias estimated alignment 4 while its section-backed aliases proved 8. Reuse
that unambiguous observed alignment for the legacy alias; keep concrete section
alignments unchanged.

The seventh row, campaign `TGzInflateBuf`, also reaches 100%, with both the
game and map-editor copies remaining exact. All three trusted Loki assertions
are retained. The missing source model was consistent `traits_type::eof()`
use across `_getC`, both constructor magic checks, `_mustGetC` and `underflow`.
Changing only the checked-reader predicate had recovered game exactness while
moving the campaign copy to 88.46%; treating producer and callers together
closes both. The helper is the inherited stream contract, already used by the
deflating half and compatible with native -1 comparisons. Native bytes do not
uniquely distinguish a literal from this fully expanded helper.

Loki's second assertion belongs inside the successful gzip branch: the flag
test at `0x081d338a` skips to owner release at `0x081d3781`, bypassing the
source-buffer assertion at `0x081d33b7`. Restoring that scope alone is
byte-neutral in VC6; it remains a trusted source fact. See
[inliner.md](inliner.md) for the combined model's inline explanation.

Native evidence also restores `TAutoArrayPtr`'s original `_m_bOwns`/`_m_ptr`
fields and empty exception specifications on its pointer constructor, `get`
and `release`. These corrections were byte-neutral in the preceding gzip
comparison. The ownership field's CodeView primitive 0x20 remains ambiguous
between unsigned char and lowered bool; the bool control was byte-neutral and
the existing byte declaration is retained.

## A catch continuation can look like an unmatched function

Before reconstructing a frameless queue entry, check incoming jumps and the
parent's exception table. `basic_string<char>::_Copy` at `0x404bd0` originally
ended at its first forward jump in the inventory. The catch at `0x404c29`
was correctly recognized as compiler code, but its continuation at `0x404c50`
still appeared as an independent game function. It uses the parent's EBP,
EBX and ESI without initializing a frame.

FuncInfo `0x648070` names TryBlockMap `0x6480a0` and HandlerType `0x6480b8`,
whose handler is `0x404c29`. That handler returns `0x404c4a`; six bytes restore
EBX and ESI before falling into the same continuation reached by the main
path. The final `ret 4` ends at `0x404cd8`. Correcting the inventory to one
264-byte function lets adventuremapwindow's existing Dinkumware `_Copy`
COMDAT match all instructions, including the catch. `BASIC_STRING_COPY`
identifies the emitted char specialization; it does not create a body.

## The rule, byte-measured

**VC6 emits a cleanup chain only for a region that can THROW.** Measured on
`Bitmap816::~Bitmap816` (`src/ResourceManager/bitmap816.cpp`), reading `maxState` straight out
of the object's `.xdata$x`:

| TU / class input | `maxState` |
|---|---|
| body `if (map) delete[] map;`, `~TPalette24() throw()` | 3 |
| body emptied | 1 |
| `<new>` included, `~TPalette24() throw()` | 1 |
| `<new>` included, `~TPalette24()` **without** `throw()` | **2 = retail** |

Two independent inputs, each a fact about retail's TU:

1. **Can the body throw?** VC6's `<new>` declares
   `void __cdecl operator delete(void*) _THROW0();`. The implicit declaration
   does not, and **`NEW.H` does not either** — it declares only the placement
   forms. With a throwing `operator delete`, the whole-body region needs the
   full `{p24, p16, base}` chain; with the nothrow one it needs none.
2. **Can a member's destructor throw?** A `throw()` on `~TPalette24` erases the
   region that its own call would otherwise need, collapsing the map to one
   entry.

A nothrow-visible `operator delete` is therefore a fact about the TU's
include set, not a declaration to write by hand. Any standard C++ header
reaches `<new>`; a TU that includes none needs `#include <new>`. The
hand-written `__declspec(nothrow) void __cdecl operator delete(void*)`
redeclarations were removed on 2026-09-26: in sample, font, seerhut,
bottomviewsubwindow, dxplay and `ai_combat.h` another header already supplied
`<new>`; bitmap16, bitmap24 and cspriteframe now include `<new>`. Every VC6
object stayed equivalent (code, data, relocations and symbols, modulo VC6's
`$L`/`$T` counters); cspriteframe alone gains the `-defaultlib:libcpmt`
directive that every standard header carries.

## Provisional C linkage can erase the whole cleanup frame

The retail-only resource reporters at `0x559510` and `0x5599e0` originally
had bootstrap `extern "C"` declarations despite using C++ strings and streams.
Their callers prove `__fastcall`, not C linkage. With the pinned `/GX` profile
and unchanged bodies, replacing those declarations by ordinary C++ linkage
restores the `fs:[0]` registration and exception-state stores in both bodies.
The scores rise from 89.3910% to 94.1438% and 86.9559% to 92.7882%.
Argument passing remains fastcall; the emitted COFF names change, so refresh
claims and delinking with a full build before comparing.

This is a measured declaration effect, not grounds to remove genuine C ABI
boundaries. Restoring EH alone does not solve every inline boundary: ordinary
string assignments with the message body pasted into each reporter give
78.49% / 72.05% without pins. Recovering the shared ordinary
`report_missing_resource(caller, typeName.c_str(), resourceName)` boundary then
makes both reporters 100% with all thirteen inline-depth pins removed. Retail
evaluates the type-name pointer before constructing the message stream; the
helper's short-lived stream also recovers the natural stack reuse without an
artificial caller block. The eight-state assignment/helper family reproduces
all eight objects; both `operator=` and the one-argument `assign` work at these
call sites. The retained source uses ordinary assignment.

## Retail publishes the answer — the funclets are data

Do not infer the map; read it. Our side: `.xdata$x` holds `maxState` at +4 and
points at the unwind map, whose entries are `(toState, action)` pairs; the
actions are the `$L…` funclets in `.text$x`, each an
`mov ecx,[ebp-0x10]; add ecx,<off>; jmp ~T` naming the subobject it cleans.
Retail's side: the funclet group sits under `<Class>_<fn>_unwindNN` labels in
`build/gen/symbol_names.csv`, and the second push of the EH prologue is
`<group>+<n>`, the handler thunk just past the last funclet.

The disposable comparison-object pass now canonicalizes this representational
difference. It rewrites VC6's direct handler-label relocation to retail's
last-funclet owner plus size only after proving the associative COMDAT, exact
EH prologue, final ten-byte handler thunk, unchanged resolved target, and an
equal retail addend. A different cleanup size or topology is deliberately not
normalized. See `homm3.build.test_eh_handler_normalization` for the negative
controls.

Worked example — `Bitmap816`:

```
0x6285a0  8 B   mov ecx,[ebp-0x10]; jmp ~resource        \
0x6285a8  0xb B add ecx,0x34;      jmp ~TPalette16        > CONSTRUCTOR: 3
0x6285b3  0xe B add ecx,0x250;     jmp ~TPalette24       /
0x628600  8 B   mov ecx,[ebp-0x10]; jmp ~resource        \  DESTRUCTOR: 2
0x628608  0xb B add ecx,0x34;      jmp ~TPalette16       /  (no p24 funclet)
```

The destructor's missing 14-byte funclet **is** the `mov [ebp-4],1` vs our
`,2`. One immediate; the cause is two lines of TU input.

## A funclet's frame offset for an object the body never stores (2026-12-07, lane OD)

An object whose constructor and destructor are inlined and touch no member
(MFC's `CWaitCursor`), or a temporary held in registers, has no home in the
body, yet its unwind funclet still names a frame offset (`lea ecx,[ebp-X];
jmp ~T`). The body's bytes do not depend on X, so the function scores 100
while its `.text$x` section, and through it its `.xdata$x` tables, differ
from retail's: `link-diff` then counts them under `code-exact` and the
unplaced tables under `data-absent`.

X comes from a first layout of the scope's locals that looks like the
`/Od` one (homm2's 16-bucket rule, behavior catalog E1): every local of the scope
(register-only or not, used or dead) is entered in a 16-bucket table keyed
by `name_check(name) % 16` (`homm3.verify.bss_order.name_check`, the
front end's identifier hash), the table is walked in ascending buckets,
newest entry first within a bucket, and X is 4 plus the sizes of the
locals walked ahead of the object (with or without a try block). Locals of nested blocks are not
in the table; a `for` variable is (VC6 scope). Measured on scratch units:
an `int` or pointer named into bucket 0 moves a `CWaitCursor wait` (bucket
1) down by 4, the same local in bucket 15 or in a nested block does not; of
two names in wait's bucket the one declared later is walked first; renaming
`wait` alone moves only its own funclet, and handle shifts (`homm3 vc6
states`' `HOMM3_VC6_HANDLE_SHIFT`, k = 0..14) move nothing.

The campaign editor has five such sections (2026-12-07), all with the
tree's local names:

| function | object | retail X | ours | bytes walked ahead, retail / ours |
| --- | --- | ---: | ---: | --- |
| `TCampaignDoc::loadScenarioMap` | `wait` | 0x30 | 0x10 | 44 / 12 |
| `TCampaignDoc::exportScenarioMap` | `wait` | 0x28 | 0x10 | 36 / 12 |
| `TCampaignDoc::OnRefreshScenarioMaps` | `wait` | 0x0c | 0x04 | 8 / 0 |
| `TCampaignDoc::OnExportScenarioMaps` | `wait` | 0x0c | 0x04 | 8 / 0 |
| `TScenarioOptionsStartingHeroDlg::getOptions` | two temporaries | 0x1c, 0x2c | 0x18, 0x28 | one 4-byte local more in retail |

Every campaign editor build has retail's offsets in all five functions (AB
2.0's h3camped, SoD 3.0, the German and Buka 2000 links, the Polish 2002 and
Buka 2003 recompiles), and the compiler states do not move them: IL handle
shifts k = 0..63 (uniform, and at five positions for CampaignDoc), the
leftover phase flag 0/1 and C1XX heap pads 0..10240 all leave both units'
offsets as they were (2026-12-07). So the source decides.

`getOptions` is solved by structure: its else branch names the scenario
reference before reading the map, as the crossover dialog's does, and the
two temporaries take retail's offsets with the body unchanged. The four
`CampaignDoc` functions have no such evidence; their fit is a flagged lever
([levers](../cleanup/levers.md), "Fitted local names for CampaignDoc's
wait-cursor funclets"). Two cautions from it: a local added to an outer
scope also moves the funclets of nested-scope objects (they are laid out
below the outer scope's total), so a fit there renames rather than adds;
and an added local can change register allocation (a buffer pointer local
moved OnExportScenarioMaps' registers), so every candidate is compiled and
compared, not only its funclets.

## Catch scopes can explain an apparent inliner wall

The two variadic artifact-mask builders (`0x44c720`, `0x44c830`) reached
100% from 22.16% / 32.15% after reconstructing `try { ... } catch (...)`
around their loops, calling `va_end` on both exits, and using
`mask[index] = true`. `va_end` emits no Win32 instructions.

Retail FuncInfo at `0x649538` / `0x6495a0` has one try-block covering
states 0..2, with a null type descriptor identifying a catch-all handler.
The handlers at `0x44c7e7` / `0x44c907` rethrow. The second
`__CxxThrowException` call was source-level catch behavior, not compiler
residue from expanding `bitset::_Xran`.

Restoring the catch alone takes the 19-bit builder to 67.91%, with
`_Xran` expanded but `basic_string::assign` expanded too far. Subscript
assignment supplies the matching nested call boundary. Without the catch,
subscript and `set` are byte-identical. Inspect the retail try-block map
before attributing the entire missing EH frame to an inliner budget.

The diagnostic now distinguishes an empty EH transcript from an unreadable
function. One side having no frame must still report the difference. Its
negative control uses the builders' old no-frame shape against retail's
catch transcript and verifies that EH evidence precedes inline suggestions.

## A nested scope can remove cleanup stores without changing the EH transcript

In `type_artifact_quest::doProposalDialog` (0x56fbc0), the returned string
outlives the resource vector. Enclosing only the vector, its population loop,
and the dialog call in a nested block removes three vector-field zero stores
after deletion. VC6 also stops reserving EBX for zero and restores retail's
ESI/EDI saves. The active TU build reproduces the probe body exactly and raises
MAX from 75.2353% to 89.8471%; all twelve CFG blocks retain their branch targets.

Flattening that scope is the negative control and restores the old bytes.
The order of construction and destruction, string lifetime, and emitted EH
state transitions remain unchanged. Named mutable/const strings and aggregate
resource initialization are byte-identical controls within the nested scope.
Thus matching the EH transcript alone does not settle the lexical scopes.
The Complete quest has no Dreamcast counterpart; the nested scope is a
retail-supported hypothesis, not a recovered source fact.

## Reading a divergence

`diagnose` reports two kinds.

- **COUNT** — different lengths. Retail-longer means a statement (or a
  throwing call) we never wrote; retail-shorter means an extra lifetime of
  ours, or a callee retail's TU proved nothrow (the `<new>` case above).
- **ORDER** — same multiset, permuted. The unwind-map entries were allocated
  in a different order: a declaration-order or statement-order fact.

The signal is best-effort and deliberately conservative — **three** guards,
and the third one is the one that matters most:

1. no `fs:[0]` prologue ⇒ suppressed (an FP constant halved into the frame
   reads as `mov [ebp-4],0x3ff00000`);
2. any value outside `[-1, 0x1000]` ⇒ suppressed (the slot is a plain local);
3. **the state store's source need not be an immediate.** When VC6 CSEs the
   constant 0 into a register the store becomes `mov [ebp-4],ebx`. Those are
   counted as region boundaries with an OPAQUE value, and when the two sides
   have the same number of stores and either side has an opaque one, the row
   is suppressed rather than judged.

Guards 1 and 2 removed 10 of 25 raw candidates. Guard 3 removed a further 6 —
including a divergence this document's first draft got **wrong** (below).

## Tree-wide, 2026-08-14 (9 rows)

| % | size | kind | row |
|---|---|---|---|
| ~~97.1049~~ **EXACT** | 961 | COUNT | `viewarmywindow:??0TViewArmyWindow@@QAE@HHHE@Z` |
| 95.7583 | 399 | ORDER | `campaignbrief:??1TCampaignBrief@@UAE@XZ` |
| ~~94.3114~~ 97.3638 | 2260 | COUNT | `bottomviewsubwindow:??0TBottomViewTown` |
| 90.9329 | 1021 | COUNT | `ai_combat:?choose_melee@type_AI_combat_data` |
| 86.8447 | 2248 | COUNT | `quickherowindow:??0TQuickHeroWindow` |
| 74.7874 | 968 | COUNT | `armygrp:?get_luck_description` |
| 67.5649 | 2140 | COUNT | `armygrp:?get_morale_description` |
| 50.4577 | 3778 | COUNT | `game:?Load@game` |
| 27.9354 | 2725 | COUNT | `game:?Save@game` |

Every remaining COUNT row is retail-longer by exactly the pattern the rule
predicts. Three worth naming:

- **`TViewArmyWindow(int,int,int,E)`** — base `[reg,2,3,2,4,2,5,2,6,2]`,
  retail `[0,1,2,3,2,4,2,5,2,6,2]`: retail opens ONE region we do not, and it
  is the second `std::string` MEMBER's construction. Retail CALLS
  `basic_string::basic_string(const allocator&)` at both `+0x6c` and `+0x80`;
  our compile calls the first and **inlines the second**. That is what
  `budget ÷ sites-remaining` predicts, since the quotient GROWS along the site
  list, so the later of two identical sites is the one that gets expanded.
- **`TBottomViewTown`** — retail's transcript carries a state `15` between our
  `14` and `16`: one extra region, i.e. one construction we do not make. That
  is the same deficit the site-count work measured as "+3", located exactly.
- **`TQuickHeroWindow`** — retail has an extra `14` reset (`…,15,14,16,14,0`
  against our `…,15,16,14,0`): a throwing statement between two regions that
  our compile expanded away.

## The signal converted — four rows worked, three landed (2026-08-14)

| row | before | after | what the transcript named |
|---|---|---|---|
| `armygrp:?get_luck_description` | 74.7874 | **82.5689** | a whole extra lifetime: a branch-local `std::string` where retail returns the literal into the NRV |
| `quickherowindow:??0TQuickHeroWindow` | 86.8447 | **90.7834** | an extra reset per if-arm: `push_back(new …)` in each arm, not a shared pointer pushed once |
| `bottomviewsubwindow:??0TBottomViewTown` | 94.3114 | **95.6295** | a state store that moved: copy-initialize the `std::string`, do not default-construct and assign |
| `bottomviewsubwindow:??0TBottomViewTown` (again, off the line table) | 95.6295 | **97.3638** | not an EH finding: `game::GetCurrTown`, see `docs/matching/dc-line-tables.md` |
| `viewarmywindow:??0TViewArmyWindow@@QAE@HHHE@Z` | 97.1049 | **100.0000** | the missing region is one free inline candidate site away — and that site is the post-Dreamcast version gate (below) |

Two of the three landings were **invisible to every other lens**, and that is
the finding worth keeping:

- On `TQuickHeroWindow` the edit changes the object's call multiset by
  **nothing at all** — VC6 tail-merges the two arms' `push_back` sequences
  back down to a single `vector::insert` — so `predict-inline`, a CALL diff
  and the score itself had no way to point at it. Only the unwind map did.
- On `TBottomViewTown` the divergence was not a COUNT at all but the
  **position** of a store: retail's `mov [ebp-4],5` sits after the whole
  `strlen`/`_Grow`/`rep movs` block, ours sat before it. Read transcripts
  POSITIONALLY — which instructions each store sits between — not just as a
  multiset. `diagnose` reports COUNT/ORDER; the positional read is yours.

Method that worked three times: **compare the two state sequences with their
neighbouring calls attached** (`grep -E ': call |\[ebp - 0x4\]'` over
`homm3 sema disasm` on both sides, then `diff`; the default listing carries
the callee name on the call row). The call names localize the store; the
store localizes the statement.

Check the named Dreamcast calls with `homm3 dreamcast asm <selector> --blocks`
to corroborate lifetime boundaries. The earlier call analysis confirmed
`TBottomViewTown` reaches `basic_string`'s **constructor** (plus the
`allocator<char>` temporary of the `const _A& = _A()` default argument) and no
`operator=`.

### What the remaining rows now say

- **`ai_combat:?choose_melee`** `[0,1,-1]` vs `[0,1,0,-1]` — the missing reset
  is not a statement: retail CALLS `type_monster_vector`'s copy constructor at
  both local-copy sites and takes one of the two teardowns out of line, while
  our compile expands both one level further (down to `std::vector`'s copy
  ctor and to inline `operator delete`). Inline depth, not lifetimes.
- **`armygrp:?get_morale_description`** — the one extra region is the inlined
  `std::bitset<N>::_Xran()`: retail CALLS the out-of-line
  "invalid bitset<N> position" thrower at `0x434ad0`, we expand the whole
  `basic_string` + `out_of_range` + `_CxxThrowException` sequence at the
  `test()` site and that string temporary is the extra lifetime. Every other
  lifetime in that 2140-byte body already matches.
- **`campaignbrief:??1TCampaignBrief`** (ORDER) — destruction order is
  identical; only the unwind-map INDEX assigned to each `NewSMapHeader`
  sub-object differs (retail `0x2c0→2, 0x2d0→3, 0x20→4, 0xa0→5`, ours
  `0xa0→2, 0x2c0→3, 0x2d0→4, 0x20→5`). Retail numbers the derived class's own
  members before the base's; we interleave. That is a `game.h` layout/ctor
  question and the row's bigger residual is a callee-saved role swap
  (`ebx`↔`edi`) anyway.
- **`game:?Save`** — retail opens **44** more regions than we do and has 55
  conditional branches against our 24. The transcript agrees for its first 13
  stores and then we skip retail's 13/14/15. This is not a wall, it is an
  unfinished body, and the transcript measures how unfinished: 44 object
  lifetimes.
- **`game:?Load`** — 80 stores against retail's 81, i.e. the lifetimes are
  essentially right while the body is over-inlined (97 conditional branches
  against 72). Opposite diagnosis to `Save` on the same pair of functions.

### The recurring shape behind the COUNT rows: we inline one level deeper

Once the lifetime bugs are out, every remaining row in the table is the same
divergence in the same direction — **retail stops one inline level earlier
than we do**: `basic_string::assign` (luck), `_Tidy` (`TQuickHeroWindow`),
`bitset::_Xran` (morale), `type_monster_vector`'s ctor/dtor (`choose_melee`),
`strstreambuf::strstreambuf` vs `basic_ostream`'s ctor (`TBottomViewTown`).
Per `docs/vc6/inliner.md` that is the `budget / sites-remaining` allowance
being too large, and the site-count probe quantifies the deficit per row —
with `Widgets.capacity()`-style FREE candidates (cb ≤ 0x28, no bytes emitted):

| row | extra free sites to flip | result |
|---|---|---|
| `viewarmywindow:??0TViewArmyWindow@@QAE@HHHE@Z` | +1 | 97.1049 → **100.0000, LANDED** |
| `bottomviewsubwindow:??0TBottomViewTown` | +2 | ~~95.6295 → 97.4523~~ **97.3638 → 98.8631** (re-measured after the GetCurrTown landing; still +2, flat at +3) |
| `armygrp:?get_luck_description` | +4 | ~~82.5689 → 90.1916~~ **82.5689 → 95.1557** (re-measured 2026-08-15; still +4, and the probe must be a USER-DEFINED inline — `armygrp_clamp(0,luck,3)` registers, `basic_string::size()`/`capacity()` do not) |

**The first row is landed and EXACT** (2026-08-14); the padding is not what
landed it. `docs/matching/dc-line-tables.md` is the instrument that answered "which
candidate site does retail's source have here that ours does not": the
Dreamcast **line/addr table** attributes every run of DC instructions to a
source line, and the DC build of a compiland is an OLDER REVISION of the same
file — so retail's post-DC edits are exactly the code with no DC line of its
own, and that is where a site retail has and we do not must live. On
`TViewArmyWindow(int,int,int,unsigned char)` it is the elemental/version gate
(`dc 0x19148c` line 284 hands `traits->townType` straight to the portrait
builder — the gate does not exist there), spelled as a call to a free
predicate. The same table separately showed the three `Influence[i] = -1`
stores are a counted `for` loop, which VC6 unrolls back into retail's three
stores and which recovers retail's EDX. 97.1049 → 99.9352 → 100.0000.

**Placement is itself a bound, and on `get_luck_description` it halves the
search** (2026-08-15). The same four probes score 95.1557 in the clover arm
and in the devil block, but **80.5000** in the halfling arm, after the tail,
or split 1/3, 2/2, 3/1 across clover+halfling. The four sites are therefore
at or before the Rampart gate, which EXCLUDES the halfling arm — one of the
two post-Dreamcast blocks the line table had allowed — and leaves the clover
arm as the only place they can live. Two real in-window sites are landed
(`is_base_elemental` in the clover gate, `town::HasBuilding` in the Rampart
gate) and both are byte-flat, which is what a threshold this sharp predicts.

The other two rows are still padding-only — a measurement, not a spelling.
The deficit is a measured per-row integer, and the line table is now the way
to spend it. Note the placement rule from `inliner.md` §5.9 still
applies: a site helps only if it is at or after the divergent site in the
tuple stream, except where the divergent site is at index 0 or in the
member-initializer prologue, where any site in the body raises the divisor.

**How far the table actually gets you, seven rows in (2026-08-14).** The
survey in `docs/matching/dc-line-tables.md` says which of three answers a row gets,
and it is worth knowing before spending a round:

* the divergent site is a statement the Dreamcast build spells differently
  and retail's bytes AGREE with the DC spelling → the table names it
  outright. That is what closed `TViewArmyWindow` and what moved
  `TBottomViewTown`/`TBottomViewHero` (`game::GetCurrTown`/`GetCurrHero`);
* the divergent site sits inside a POST-Dreamcast block → the table bounds
  the search negatively and no further. `TBottomViewTown`'s remaining +2 is
  somewhere in sixteen source lines of quantity text, `get_luck_description`'s
  +4 in its clover and halfling arms;
* the row has NO post-Dreamcast region at all (`TBottomViewKingdom`) → the
  missing site MUST be a differently-spelled statement, and the table
  enumerates the candidates. Refusing one of them (`memset`, whose intrinsic
  expansion is not retail's four stores) is the asymmetry rule working, not
  a dead end.

## Correction, same day — `[N,0,N+1,0,…]` is NOT a cleanup-count divergence

The first draft of this document named a second recurring shape:
`[N,0,N+1,0,…]` on retail against `[N,N+1,…]` on ours, on
`type_combat_sub_window` and (sides reversed) `TCombatOptionsWindow`, and read
it as "the side that emits resets is the side whose intervening statements can
throw". **That reading was an artefact of guard 3 not existing yet.** Both
sides emit exactly the same number of regions; the side that "looked" to be
missing its resets was simply spelling them `mov [ebp-4],ebx` off a CSE'd
zero. With guard 3 both rows drop out of the table entirely, and neither has
any EH divergence at all. The lesson generalises: **an EH state store sourced
from a register is still an EH state store**, and any transcript comparison
that only greps immediates will manufacture COUNT divergences on precisely the
functions where the constant-zero CSE fired.

## Two negative results — do not re-measure these

1. **The body's site count does not reach a member-initialiser expansion.**
   On `TViewArmyWindow(int,int,int,unsigned char)` the row is **97.1049 at
   +0, +1, +2, +3, +5 and +8** probe sites appended to the body, while the
   *sibling* overload in the same TU moves 88.7021 → 87.0343 → 83.1490 —
   so the probes reach the compiler and simply do not reach this decision.
   The implicit member-construction prologue is accounted separately from the
   body's site list.
2. **The constant-zero CSE is downstream of the inline, not a wall of its
   own.** `TViewArmyWindow(int,int,int,E)` shows it directly: inlining the
   second string constructor adds three more zero stores
   (`[esi+0x84]/[esi+0x88]/[esi+0x8c]`), and *that* is what tips VC6 into
   parking 0 in EBX (`xor ebx,ebx`, then `push ebx` / `mov [ebp-4],ebx` /
   `mov [esi+0x94],bl`) where retail writes the immediate every time. This
   one survives the guard-3 correction, because it is read off the CALL
   structure and the store count, not off the state values. It does NOT
   transfer to `type_combat_sub_window` on this evidence — that row's
   transcripts agree once opaque stores are counted, so its recorded
   constant-zero verdict stands unchanged.
