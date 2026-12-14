# VC6 SP3 behavior catalog — the model's spec and test corpus

Historical experiment filenames below refer to the searches recorded here.
Per-function behavioral fixtures have been retired, as have generators for
completed matches; their last versions remain in Git history. New matching
uses VC6/retail comparison and the JSON runner. Keep any targeted behavioral
diagnostic under ignored `build/`, rather than maintaining a mock game suite.

This document is the specification the `vc6` predictors are built against and
**the model's test corpus**: every behavior below carries a stable ID, its
in-tree evidence pointer, a status, and a `probe:` field. A landed probe is an
**oracle case** — a standalone TU under `scripts/homm3/vc6/probes/` that
reproduces the behavior against the real pinned compiler in ~5 seconds, so the
claim never has to be re-litigated from the match tree. Behaviors a single TU
cannot reproduce say so explicitly and why; several also record the *measured
failed reductions* so nobody re-burns those hypotheses.

Profile under test: **VC6 SP3 `CL.EXE`, `/O2 /Ob2 /Oy- /Op /ML /Gr /GX /GR-
/D_WINDOWS`**, LINK 6.00.8447 with `/OPT:REF` (+ evidence of ICF), Dinkumware
STL. Sibling corpus: **MSVC 4.2 `/Od /MT /Gr /G5 /Ob1 /QIfdiv`** with 39 `/O2`
TUs. Compiled sources: the `Residual (`/`EXACT` blocks across `src/*.cpp`,
`config/units.toml`, the dated block in `config/match_baseline.tsv`,
`.agents/skills/match/SKILL.md`, homm2's `docs/patterns/*` + `docs/msvc42-*`,
and attempt-1's `docs/compiler-toolchain.md`.

## Running the oracle

```sh
nix develop .#build --command python3 -m homm3.vc6 oracle all --all   # everything
nix develop .#build --command python3 -m homm3.vc6 oracle inline --all # a* probes
nix develop .#build --command python3 -m homm3.vc6 oracle a06 --all    # one probe
```

Subsystems: `inline` = `a*`, `reg` = `b*`, `state` = `c*`, `flow` = `d*`,
`all` = everything; any other token selects by probe-stem prefix. rc 0 = all
selected probes PASS; rc 1 = any FAIL/ERROR (gate semantics — the runner's
FAIL path is negative-controlled). Scratch and `.asm` listings land under
`build/vc6/probes/`.

Each probe declares its expectations in its header as machine-readable
directives the runner greps from the source:

```
// CATALOG: A1 A2                    ids reproduced
// FLAGS: /O2 /Ob2 ...               cl flags (runner appends /c /FAs)
// EXPECT-ASM[(scope)]: <regex>      DOTALL search (whole listing / one PROC..ENDP)
// EXPECT-NOT-ASM[(scope)]: <regex>  must not match
// EXPECT-COUNT-ASM(scope): <n> <regex>   exactly n matches
// EXPECT-SAME-ASM: <scopeA> <scopeB>     normalized instruction streams equal
```

Matching runs over the *filtered* listing (comment lines dropped, inline `;`
comments stripped, PROC/ENDP boundary lines reduced to bare markers), so
`[\s\S]{0,N}` windows measure instructions, not comment text. Probe statuses:
PASS / FAIL / UNCHECKED (no directives; compiled for human reading) / ERROR.

Status legend for catalog entries: **explained-lever** (the source-side handle
is known and byte-proven), **open-residual** (observed, not yet predictable).
Probe verification date for every PASS below: 2026-08-09, 23/23 probes, 65
checks, against the pinned SP3 CL under Wine.

---

## 0. Flag-level ground truth (the model's fixed inputs)

| ID | Fact | Evidence | Status | probe |
|---|---|---|---|---|
| 0.1 | `/Ob2` (not `/Ob1`): auto-inlining *with* unconditional emission — `heroWindow::BroadcastMessage` pair: both out-of-line bodies exist in retail AND their loops are inlined into `WidgetSet`/`ClearStatus` in the same TU | `config/units.toml:21-24` | closed | `a01_single_site_extern.cpp` (both halves: expansion + kept extern copy) |
| 0.2 | `/Gr`: retail's free functions are fastcall (`Random` takes ecx/edx) | — | closed | implicit in every probe (`@@YI` fastcall mangling, args in ecx/edx) |
| 0.3 | `/Oy-` and `/O2` (not `/O1`/`/Od`): `IsMember` keeps an EBP frame; frameless `GetNumArmies` proves the frame is *conditional* | — | closed | none (needs retail contrast; the conditional frame is visible across probes: `b21` framed, `a01` frameless) |
| 0.4 | `/Op` engine-wide: `fdiv` against the pool constant, int→double through memory, CRT `sqrt` (FP intrinsics off); all-TU sweep left every exact function exact | `units.toml:25-29`, `src/Game/ai_tactical.cpp:1549` | closed | none dedicated; `d16` corroborates the scope: /Op does NOT disable the *string* intrinsics |
| 0.5 | `/GX`: `sample` ctor `0x566da0` carries a full `fs:[0]` frame; the "first no-EH TU" inference was RETIRED | `units.toml:43-50` | closed | none (image-level; probes compile under /GX) |
| 0.6 | `/GR-` for game TUs: none of 252 recovered vtable starts has a COL pointer; no `__RTDynamicCast` family | attempt-1 `docs/compiler-toolchain.md:125-133` | closed | none (image-level) |
| 0.7 | Dinkumware, **not** STLport (CLOSED 2026-08-07); `<bitset>`/`<vector>` from the pinned toolchain suffice | SKILL.md:158-160 | closed | none (toolchain identity) |
| 0.8 | `/Gy`: `/O2` hands C2 `-Gy` ([driver-passes.md](driver-passes.md)), so every function is its own COMDAT (each game object carries one `.text` section per function) and LINK's `/OPT:REF` drops an external body no retained code references. A missing out-of-line copy therefore does not prove `static` or `inline` (A4) | `llvm-objdump -h build/objdiff/base/philai.obj`; the ten helpers of A4 | closed | none |
| 0.9 | Mixed object generations in the retail link: Rich header shows C++ build **8447 for 145 objects**, **8168 for 26** — independent corroboration for the stale-CL-generation residual class (F1) | attempt-1 `docs/compiler-toolchain.md:6-8` | closed | none (link-level) |

---

## A. Inlining — `/Ob2` budget and emission rules

### A1. Single-call-site inlining is unconditional and size-independent
`AppInit`→`WinMain` ≈300 B inlined; applies to *statics AND externs*.
- evidence: SKILL.md:101-107
- status: explained-lever
- probe: `a01_single_site_extern.cpp` (PASS — loop-bodied extern helper
  expanded at its one site, no `call`)

### A2. Extern linkage ⇒ out-of-line copy still emitted, in addition to the inline expansion
Byte-proven: `armygrp` accessor `0x44a460` (85 B, standalone body AND
expansion inside `GetMorale`, `src/Game/armygrp.cpp:486-497`); `AI_value_of_morale`
(30-B forwarder inlined and still emitted at `0x435830`,
`src/Game/ai_tactical.cpp:1163-1166`); `mouseManager::Reset` inlined into `Open`
with the copy at `0x50cc80` serving the external WM_ACTIVATE caller
(`src/Game/mousemgr.cpp:85-87`).
- status: explained-lever
- probe: `a01_single_site_extern.cpp` (PASS); also visible in
  `a04_auto_inline_off.cpp` (`open_`'s copy kept)

### A3. Static + single call site ⇒ body vanishes entirely
`/Ob2` inlines, and no copy is emitted (compile side; `/OPT:REF` handles the
COMDAT case). Byte-proven absences: `initialize.cpp`
`create_included_masks`/`create_building_masks`; `recruit`
`recruitUnit::UpdateCost`,
`TRecruitQuickWindow::TRecruitQuickWindow`; `strip`
`DrawNumber`/`DrawSelector`; `soundmgr` `SamplePlaying`/`ServeSampleStream`;
`findpath` `valid_move_adjacent`×2, `build_combat_path`, `mark_enemy`,
`check_enemy_armies`; `armygrp` `UpdateSplitArmy`, `SetRolloverText`,
`DamageGroup`; `exec` `executive::executive`.
- evidence: `src/Game/armygrp.cpp:156-158`, `src/Game/recruit.cpp:108-118`, `src/Game/findpath.cpp:136-140`
- status: explained-lever
- probe: `a02_static_single_site.cpp` (PASS — no `?helper` symbol anywhere)

### A4. Absence alone does not choose the linkage
A3 is the compile side only. The game is `/Gy` with `/OPT:REF` (0.8): an
external function that every caller expands is still emitted as a COMDAT, has
no reference left and is dropped at link, exactly like the `static` one. So
`static` is not needed to reproduce an absent free function, and retail's
absence cannot contradict a Dreamcast `S_GPROC32` record. What `static` does
change is the inliner's save gate ([inliner.md](inliner.md): a file-`static`
body is saved at any size, an external one only below 175), so a caller that
expands a large body is the retail evidence for `static` or `inline`.
- evidence: ten Dreamcast-global helpers that carried `static` for this
  reason (`set_town_help`, `set_hero_help`, `set_pyramid_help`, `add_item`,
  `ExitNormalDialog`, `SetDefaultSystemOptions`, `ShowStatus`,
  `SiegeMonsterToSiegeArtifact`, `IsValidHuman`, `UpdateTurnDuration`):
  external again, all eight units keep every function's bytes, and the only
  relocation to each emitted body is its own `.debug$F` record
- status: explained
- probe: `a02_static_single_site.cpp` (the `static` half of A3); member `inline` not probed

### A5. Size arithmetic validates the rule
Retail `FindCombatPath` is 1927 B against the DC body's 1082 + absorbed
callees 212+72+140.
- evidence: `src/Game/findpath.cpp:136-140`
- status: explained (arithmetic over retail bytes)
- probe: none (needs image-level context — the check is against retail sizes)

### A6. Inline cost is calibrated by the callee's SOURCE body/locals — the sharpest datum
`initialize.cpp` `create_included_mask`: the two const locals and the repeated
slot-0 store reproduce retail's /Ob2 cost estimate — `initialize_game_data`
expands exactly four copies (rows 0/1/3/2) and calls the other five; drop any
of them and the inliner expands five or six (measured 2026-08-07). The
duplicate store is optimized away; no byte of the body changes.
- evidence: `src/Game/initialize.cpp:288-295`
- status: explained-lever; quantized. The single best calibration target for a cost model.
- probe: `a06_inline_cost_calibration.cpp` (PASS) — standalone reduction at
  the measured budget edge: baseline 9-site caller = 7 expansions + 2 calls; a
  dead pre-loop store (~4 emitted instructions) collapses it to 1 expansion +
  8 calls — the estimate shift is wildly disproportionate to the byte delta,
  proving source-side accounting. **Refinement the reduction adds:** three
  const locals folded into the loop head shift *nothing* (EXPECT-SAME-ASM
  verifies the emitted bodies are instruction-identical, and the counts hold)
  — in isolation the cost lives in the extra *statement*, not in const-local
  declarations per se.

### A7. The budget cuts both ways — caller-score coupling
`soundmgr::ConvertVolume`: factoring the duplicated arms into a helper
improved it in isolation but shrank it under budget, so it inlined into
`MemorySample`/`ModifySample` — `ModifySample` **100 → 57.3**. Longhand
restored both callers. Current state (`src/Game/soundmgr.cpp:121-128`): the
retail-exact smaller body still falls under OUR budget; a scoped
`#pragma auto_inline(off)` pin is carried — our budget and retail's disagree
at this size point.
- evidence: SKILL.md:92-100
- status: lever explained; **budget calibration vs retail OPEN**
- probe: `a06_inline_cost_calibration.cpp` (PASS — demonstrates the
  size→decision coupling standalone; the retail-vs-ours calibration itself
  needs retail bytes)

### A8. Depth-2 budget stop — `ai_combat::simulate_combat`, 46.8%
Retail inlines `get_fastest_speed` but leaves its inner `get_total()` as a
real call — budget stops at nesting depth 2 — while our SP3 CL inlines
`get_total` too. Mitigated by splitting the speed values; the attacker still
over-inlines.
- evidence: `src/Game/ai_combat.cpp:960-967`
- status: open-residual
- probe: none (the stop is retail's, diverging from our CL; a standalone TU
  only shows our side. Note from `a05`: `inline_depth(1)` cannot pin a
  depth-2 leaf either — the one-pass inliner folds leaves into callers'
  stored bodies bottom-up, measured on an f→g→h chain)

A concrete proxy-expression control: in `town::ApplySpecialBuildingEffect`
(`0x5bd8e0`), `!bitset[index]` keeps the first Dinkumware bit-test call while
`bitset[index] == 0` expands it as retail does. `== false` emits the same exact
Windows body: 55 CFG blocks and 30 calls agree, raising 97.4786% to 100%.
All forms retain `operator[]` and the proxy conversion; no helper was bypassed.
The three-state whole-TU control produced two distinct objects and reproduced
both. This establishes an expression-sensitive inline decision for this proxy,
not a general rule for types with overloaded comparison or negation operators.

### A9. Budget runs out MID-function — `ai_combat::do_general_melee`, 94.8% (was 79.6)
`kill()` inlines twice; retail expands `get_total` inside BOTH copies; our
CL's budget runs out after the first, and every register downstream of the
surviving call renames. Callee-side probes rejected (no-local ternary,
unsigned-cast-free — identical; doubly-nested ternary 75.5). Caller-side:
hoisting `ratio` 94.79, moving `kill()` 89.30, folding ratio into the
argument 93.42.
- evidence: `src/Game/ai_combat.cpp:911-925`
- status: OPEN — cleanest evidence the budget is positional/sequential within one function
- probe: `a06_inline_cost_calibration.cpp` (PASS — standalone shadow: the 2
  surviving calls are the LAST 2 of 9 sites, i.e. sequential exhaustion; the
  retail-vs-ours exhaustion *point* still needs image context)

### A10. Depth-2 leaf calls survive inside an expansion
`armygrp` `0x44a460`: retail's expansion inside `GetMorale` leaves the bitset
members as depth-2 calls (`call set(0,1)` etc.) while the same source folds
all five to `or al,<bit>` out of line.
- evidence: `src/Game/armygrp.cpp:489-497`
- status: explained observation; direct depth-boundary test case
- probe: none (needs the bitset member context and retail contrast; cf. A8
  note on why depth pinning is not standalone-reproducible)

### A11. Over-inline that is NOT the single-call-site rule — `hero::SetSS`, 3.8%
PROVEN by `#pragma auto_inline(off)` around `GiveSS`: SetSS then 27/27 exact.
Adding a second live call site changed nothing (measured) — retail's GiveSS
simply carried more inline cost than the reconstruction; the residual is
under-reconstruction of the callee. Rejected: `signed char* pLevel` respelling
(costs GiveSS 100.0 → 73.4).
- evidence: `src/Game/hero.cpp:1080-1097`
- status: OPEN; hypothesis "callee reconstruction is cheaper than retail's callee"
- probe: `a04_auto_inline_off.cpp` (PASS — the *instrument* only: the pragma
  restores a real call; the residual itself needs the hero TU)

### A12. The AppCommand anomaly — the counterexample to A1
`kbwin::AppWndProc` 74.8 → 100.0 under the pragma stand-in. Retail's
AppCommand has THREE call sites in the image (0x4ec253, 0x4ec275, 0x4f7f59) —
two in another TU, so retail's compile saw the same one-call-site TU we do
and still did not inline it; the source-level reason is unidentified.
- evidence: `src/Game/kbwin.cpp:109-121`; SKILL.md:103-104
- status: OPEN — highest-value single unexplained inliner decision in the corpus
- probe: `a04_auto_inline_off.cpp` (instrument only, as A11)

### A13. Scoped `inline_depth` as the retail-shape instrument
`mousemgr::CheckUpdate` EXACT (block-scoped depth-0 around only the inner
`TCSLock` declaration; emits the byte-exact 25-B ctor COMDAT at `0x50d890`);
`ai_player::make_gift` (scoped depth-0 reproduces the called
`string::append` instantiation at `0x41b250`).
- evidence: `src/Game/mousemgr.cpp:583-588,620-622`, `src/Game/ai_player.cpp:381-394,457-459`
- status: explained-lever; strong evidence the true budget is lexically/positionally scoped
- probe: `a05_inline_depth_scope.cpp` (PASS — depth(0) pins `call ?mid` in
  one function while a depth(255) sibling in the same TU fully inlines)

The old `TSplitWindow` depth-0 `AppendSplitWidget` entry was a 98.40% local
maximum, not a source fact. It was removed after the Dreamcast dossier proved
thirteen ordinary `push_back` statements; the natural source is exact as of
2026-08-28.

### A14. Emission order of deferred bodies
VC6 defers the out-of-line copies of inline-expanded functions to the end of
the TU (retail: `initialize_game_data` FIRST at 0x4eb730, then the kept
statics in source order); the one-pass inliner needs every body before its
caller, so definitions keep DC source order.
The rule behind it (measured 2026-12-03 on the compiler's intermediate files,
[runtime-link](runtime-link.md), "The back end merges two streams by offset"):
the front end writes each body at its definition, and the back end walks that
stream in order, skipping an inline body until a compiled function has referred
to it. Under a precompiled header (`/YX`, `/Yc`, `/Yu`) the precompiled bodies
keep the offsets of their own stream and are merged with the source's by
offset, which moves header-inline bodies and header initializers down the
object or to its end.
- evidence: `src/Game/initialize.cpp:13-19`
- status: explained
- probe: `a03_deferred_emission.cpp` (PASS — an address-taken static defined
  FIRST in source is inlined at its call site and its kept body is emitted
  after both callers. Note: a plain extern's unconditional copy is NOT
  deferred — `a01`'s helper is emitted in place, so deferral is specifically
  about bodies whose emission was pending the referenced/inlined decision)

### A15. Leaf spelling is a GLOBAL variable — score the callee through the expansion
`ai_combat::get_total` ternary respell: out-of-line 83.6 → 100.0, and the
payoff is in ~12 INLINED copies (`get_area_value` 86.6→100,
`cast_area_effect` 86.0→97.4, `do_general_melee` 79.6→94.8, `adjust_army`
89.8→93.4, no other edit). `type_monster_data::take_damage`: both spellings
byte-identical out of line, but INLINED the parameter-as-return-value form
took `inflict_melee_damage` 97.0, `cast_area_effect` 97.4,
`cast_damage_spell` 94.2 all to 100.0 and `cast_chain_lightning` 71.9→79.7
with no call-site edit. Rejected: early return (97.06 — split exit duplicates
the epilogue); a `dealt` local (99.91).
- evidence: `src/Game/ai_combat.cpp:1364-1383`, `src/Game/ai_combat.cpp:206-224`
- status: explained-lever; the model must score callee spellings through the expansion
- probe: none (the observable is the delta across a dozen retail call sites;
  the *ternary merge mechanism* itself is probed standalone — see D8)

Another retained-body control is `advManager::get_treasure_data` (`0x49f040`).
A named unsigned index and a direct subscript both emit its exact 35-byte
body, but the direct subscript restores interleaved pool/cell loads in its
callers: `DoCustomArtifact` 98.2381 → 100 and `DoCustomSpellScroll`
97.4451 → 100. No caller edits or helper removals are needed. Three natural
forms produced three reproduced TU objects; naming the pool before the index
only partially recovered the artifact caller.

For `type_record_hide_boat`, Mac reloads the stored `m_currentBoat` before
reading each previous-state field. Using those member reads instead of the
constructor parameter restores `game::record_hide_boat` from 88.9253 to 100
without changing its source call or nested vector helpers. Member initializers
with the same reads reach 99.2701; body assignments match the Windows caller.
The three pointer/form variants produced three reproduced TU objects.
The ordinary CodeWarrior constructor matches all 32 native instructions after
relocation masking; this is shape evidence, not a linked Mac exact verdict.

### A16. Retail's inline copies of one body disagree with each other
`game::GetPlayerName` 99.5: retail's two copies disagree on registers; ours
agree — the tell that the difference is allocation order, not shape.
`initialize_game_data`: retail hoists in inline copy 0 (`lea eax,[8*eax]`)
and folds in copies 1 and 2 (`mov [8*eax + gHierarchyMask+0x160], ebx`) — one
loop body, two addressing decisions, no spelling can produce both.
- evidence: `src/Game/game.cpp:1982-1986`; `config/match_baseline.tsv` dated block, `src/Game/initialize.cpp:44-50`
- status: OPEN — proves per-expansion optimizer state
- probe: none (needs retail bytes; our CL's copies agree by construction)

### A17. Cross-jumping between two inline expansions — `army::ValidAttack`, 81.0%
Retail cross-jumps the two inlined `GetAdjacentCellIndex` bodies (WIDE_LOWER's
`cmp <dir>,6` mismatch jumps into WIDE_UPPER's `cmp <dir>,7` block); our CL
emits both copies. NOT reachable from source: different first tests, only the
second half common.
- evidence: `src/Game/path.cpp:151-158`
- status: open-residual
- probe: none (retail-only transformation; not reproducible by our CL on any spelling — that is the residual)

### A18. Miscellaneous inliner facts
- Budget *shifted* by an unrelated helper's parameter shape: `(low,value,high)`
  `armygrp_clamp` form shifts /Ob2's budget so the `set()` + four
  `operator[]` assignments match (`src/Game/armygrp.cpp:1143-1145`).
- Three plain calls budgeted: `hero::GetArcheryFactor` — retail inlines all
  three `IsWieldingArtifact` calls; only the recursion inside survives
  (`src/Game/hero.cpp:1542-1545`).
- Trivial ctor + single site: `DoDialog`'s `executive dialogExec = {0,0,0,0}`
  inline, no out-of-line body (`src/Game/exec.cpp:35`).
- Locate-side: 6 of 11 DC bodies in the `ai_player` threat-checker bracket are
  4–18-B accessors /Ob2 folds away without trace (`src/Game/ai_player.cpp:118-120`).
- `/OPT:ICF` suspected for `recruit::RecruitSliderCallback`; independent ICF
  evidence: `xstod.obj` `_Stof`/`_Stold` fold, but 19 groups of byte-identical
  bodies survive at 56 distinct addresses (attempt-1
  `docs/compiler-toolchain.md:101-108`).
- Map-editor stream readers (`src/Editor/GameMap.cpp`, `Hero.cpp`,
  `Town.cpp`, `Army.cpp`): a value-returning extraction helper
  (`T readValue(TRawIStream&)`) shares one extraction slot across reads and
  changes the caller's inline sites, so nested copy-on-write `get()` splits
  and container constructors expand where direct `T local; stream >> local;`
  reads leave them out of line. No native evidence shows the helper in
  h3maped; it is not a substitute for Loki's direct reads.
- A `(void)` cast on a discarded call result is not codegen-neutral:
  `TCappedObjectTypeInfoMap` (h3maped 0x41e98d) changes its insertion
  result-pair expansion with eleven `(void)insert(...)` casts.
- Two cast writes chained in one statement (`s << a << b`) and written as two
  statements compile differently: `TSecondarySkills::write` (h3maped
  0x44a301) scores far lower chained.
- `for (; (it = find_if(...)) != end; ++it)` and `for (;;) { it = ...; if
  (!(it != end)) break; ...; ++it; }` differ only in exit-block placement
  (`TArtifactsDlg::_insertItem`, h3maped 0x404e90).
- status: mixed
- probe: none (each needs its TU/link context)

---

## B. Register allocation

The modal residual class (~45 of 79 residual comments). Most B-entries are
divergences *between retail bytes and our CL's output*; a standalone probe can
only pin OUR CL's side, so `probe: none` below usually means "the phenomenon
is a two-compiler diff, not a standalone observable".

### B1. Whole-body ESI/EDI (or EBX) role swap, schedule otherwise identical
| Function | Score | Detail |
|---|---|---|
| `window.cpp:391` | 92.88 | retail pins centerX EBX / centerY EDI, ours reversed; 9/9 branches, 2/2 rets, schedule identical |
| `ai.cpp:387` | 96.4 | ESI/EDI swapped throughout; retail gives ESI to `enemy`, coalesces EDI across {enemy_hits, loop pointer} — "the allocator ranking the loop-heavy class first" |
| `ai_combat::cast_chain_lightning` | 79.7 | pure esi↔edi swap; retail parks `this` in edi at entry, ours esi + shrink-wrapped edi push |
| `ai_tactical:230` | 99.1 | retail: `this` esi, `our_hits` edi; ours swapped (start_enemy ebx in both) |
| `armygrp::GetArmyMorale` | 96.56 | mirror; retail homes `this` in EDI, shrink-wraps ESI |
| `ai_player::calculate_reserve` | 96.46 | retail ESI/EBX/EDI for {finish, dwelling, population}; ours ECX/EDI/ESI |
| `ai_combat::do_aftermath` | 79.73 | retail EDI/EBX for {defender, defeated hero}; ours opposite |
- status: open-residual (the flagship allocator class)
- probe: none (retail-vs-ours divergence)

### B2. `this` memory-homed vs promoted (frame size differs)
`iconwdgt.cpp:165` 72.0 (retail spills `this` to `[ebp-4]`, frame 0x5c vs
0x58, 21/21 flow agree); `iconwdgt.cpp:235` 86.4 (frame 0x24 vs 0x20; retail
burns EDI on the CSE'd literal 2, reloads `this` after each `Random()`);
`ai.cpp:974` 80.6 (retail parks `this` in EBX, spills across the inner loop,
RECYCLES EBX as the neighbour counter, ESI save shrink-wraps into
`SeedCombatPosition`'s inline).
- status: open-residual
- probe: none (retail-vs-ours divergence)

### B3. Counter/accumulator memory-homed vs enregistered
`ai_tactical.cpp:663` 85.6 (retail memory-homes the first loop's counter,
freeing ECX for `creatureId`); `cmbtmgr.cpp:944` 75.0 (retail carries `total`
in EBX and writes through to `[ebp-4]` after each ±500; ours spills `total`
outright); `smackmgr:430` 89.4 (retail homes x/w/h at -4/-8/-0xc, keeps y in
edi; ours registers x in ebx, spills w/h).
- status: open-residual
- probe: none (retail-vs-ours divergence)

### B4. Spill-to-parameter-slot / dead-parameter-slot coloring
`font.cpp:57` 78.3 (retail homes `width` in dead `c` slot [ebp+8]; declaration
order load-bearing, 24-permutation sweep run); `ai_combat::get_enchantment_value`
89.5 (retail spills `i` to the parameter slot, ours the opposite + loop-entry
`jmp`/reload rotation); `ai_tactical::get_blind_value`/`get_curse_value`
95.95/99.60 (retail colours combat value and priced value into the SAME dead
`enemy` slot — what one reused variable produces); `AI_value_of_morale` (the
running fraction lives in dead `caster` [ebp+0x18]); `path::ValidPath` 95.7
(retail stores to the dead `destIndex` slot; our CL dead-codes the same
parameter assignment — six spellings byte-identical, **NOT source-addressable**).
- status: open-residual (partly explained via the reused-variable spelling)
- probe: none (dead-parameter coloring needs the exact parameter list + pressure of those TUs)

### B5. Frame-slot COLOURING of equal-size slots — by live range, not declaration
`ai_tactical::get_attack_skill_value` 99.0 (one scratch slot reused for both
int→double conversions in retail, ours takes a second; three naming variants
swept); `get_defense_skill_value` 99.9 (four 8-B double slots permuted —
hoisting declarations gives IDENTICAL output: **VC6 orders these by live
range, not declaration**); `get_curse_value` 99.9; `ai.cpp:492` 99.4 (eight
instructions in the second inlined `min_ref`; byte multiset identical — a
slot tie-break).
- status: open-residual (tie-break rule unknown)
- probe: none (needs the exact slot population of those frames)

### B6. …but plain integer locals ARE laid out first-declared-lowest
`ai_tactical::get_area_effect_value`: accumulators declared before the vector
and friendly-before-enemy because VC6 lays the frame's plain locals out
first-declared-lowest ([ebp-0x14] then [ebp-0x10]) and emits the zero stores
in that order — swapping the declarations swaps both and costs the match.
- evidence: `src/Game/ai_tactical.cpp:851-856`
- status: explained (hard rule; note the tension with B5 — doubles by live range, ints by declaration)
- probe: none — **two reductions measured 2026-08-09 and rejected**: with two
  loop-carried accumulators + a call, both stay in ESI/EDI (no homes at all);
  with five, VC6 homes an allocator-chosen subset (a1,a3) at -4/-8 — the
  declaration-order signal is erased because a standalone TU lets the
  allocator pick *which* locals to home. The rule is only observable in the
  original frame's pressure; re-verify in-tree via that function.

### B7. Register renaming cascade after a call-vs-inline change
`do_general_melee` (every register downstream of the surviving `get_total`
call renames); `get_area_value` 86.6/MAX 99.0 (retail keeps `defender` in
caller-saved ecx, reloaded after every call, freeing eax as divide-tail
scratch; the 99.0 MAX via begin()/end() costs six other functions the
`_M_start` CSE and is rejected); `cast_chain_lightning` 71.9 → 79.7 purely
from the inlined `take_damage` fix.
- status: open-residual (consequence of A9/B1 decisions)
- probe: none (cascade of a retail-divergent decision)

### B8. Constant/zero CSE into a callee-saved register vs materialize-at-use — bidirectional
Retail hoists, we don't: `mousemgr.cpp:155` 82.9 (retail: `push ebx; xor
ebx,ebx`, five+ reads); `ai_tactical::set_melee_attacks` 87.7 (retail reuses
the `rep stosd` zero in EAX; ours parks a second zero in ESI); `recruit:455`
98.0 (retail edx, ours eax). We hoist, retail doesn't:
`check_wall_archery_penalty` 70.7 (ours parks 0 in ebx for six zero
constants + hoists BOTH wall-mask dwords; retail writes immediates and ands
from memory); `iconwdgt.cpp:165` (ours CSEs 0 into EBX where retail compares
immediate); `findpath.cpp:462` 89.8 (retail's callee-saveds all spoken for →
load+`test`; ours hoists into free EDI → `cmp mem,edi` + rotated preheader).
- evidence: as cited per row
- status: OPEN class — bidirectionality proves it is an allocator-ranking output, not a spelling
- probe: `b08_zero_cse.cpp` (PASS — pins OUR CL's hoist side deterministically:
  one `xor eax,eax` serves byte/word/dword stores and two `cmp mem,reg`; in a
  leaf the zero takes EAX, the callee-saved choice appears under calls. The
  retail side of the class is a divergence and stays unprobeable standalone)

### B9. Signedness CSE for `-1` materialization
`-1` stores share one register (`or ecx,-1`, byte stores from cl) ONLY when
the byte fields are signed/plain char; unsigned char splits a
separately-materialized 0xff — the codegen itself is signedness evidence
(hexcell ctor). Concrete: `cmbtmgr::RemoveArmyFromGrid` — three −1 stores on
offsets 0x19, 0x18, 0x1a in that order, all from one `or bl,-1`.
- evidence: SKILL.md:108-111; `src/Game/cmbtmgr.cpp:690-693`
- status: explained-lever, used as a type-recovery oracle
- probe: `b09_minus1_signedness.cpp` (PASS — signed: one `or eax,-1` shared
  by the dword store and three `al` byte stores, no `255` anywhere; unsigned:
  separate `mov al,255` AND the dword store falls back to an immediate `-1`;
  source store order preserved in both)

### B10. Argument-chain tie-break
`game::GetName` 95.8 (retail eax→ecx chain, `lea eax,[this+0xcc]` slotted
between loads two and three; ours starts ecx, spends edx, lea earlier);
inherited by `GetPlayerName` 99.5 + three eax/edx/ecx swaps.
- status: open-residual — probe: none (retail-vs-ours)

### B11. Divide-result register
`hero::GetMobilityFrame` 90.4 (retail keeps the quotient in EDX for the sign
fix-up; ours moves to EAX and scratches with dead `movePoints` ECX; same
count); `GetManaFrame` 88.9 (same family + `xor ecx,ecx / setge cl / add
ecx,0x18 / mov eax,ecx` tail vs retail settling in EAX).
- status: open-residual — probe: none

### B12. Byte-width parameter re-read vs dword load; recompute vs spill-reload
`hero.cpp:1906` 98.4 (retail loads only the LOW BYTE for four mask tests and
re-reads on the else path); `hero.cpp:441` 96.5; `town.cpp:840` 81.2 (retail
re-reads the short parameter for both `cmp ax` tests). Recompute family:
`recruit:248` 90.8 (retail recomputes 29*monsterType at all three sites,
zero live in edx; ours materialises once, spills, reloads); `recruit:47` 86.0
(retail parks the product in ECX, `mov ecx,7` one slot later; 8 spellings
measured, post-increment-in-subscript 64.0).
- status: open-residual — probe: none

### B13. Rematerialization vs CSE of a global/member — the cached-member-local lever
Retail re-loads where we cache: `findpath.cpp:361` 88.0 (`gpGame` ×3),
`ai_tactical.cpp:386` 84.4, `misc.cpp:904` 91.2. **The lever (closed two
functions):** `get_speed_value` 82.4 → 100.0 by DELETING `long odds =
params.odds;` — the local creates a fourth long-lived pseudo, `this` loses
its callee-saved register, every `params.` reference becomes reload-then-
index. GENERAL SHAPE: a member cached in a local is not free; retail
re-loading a member repeatedly is evidence the source did not cache it.
`get_defense_boost_value` 96.2 → 100.0 by deleting BOTH `odds` and `index`
(dropping only one leaves 96.15). Counter-case (not monotone):
`ai_player.cpp:74` — naming `gpGame` loses from every position tried (89.3 /
85.8 / 85.8 / 93.0 / 83.5).
- evidence: `src/Game/ai_tactical.cpp:1756-1767`, `src/Game/ai_tactical.cpp:1295-1302`
- status: explained-lever with counter-case
- probe: none (the pseudo-crowding needs ≥4 long-lived candidates + member
  traffic of those bodies; a minimal TU leaves spare callee-saveds and the
  lever has nothing to crowd)

### B14. NAMING a value to steer pseudo-creation order → register preference
`ai_tactical` SpellCastWorkChance family — one naming closed eight functions:
`long creature_cast = creature_spell != 0;` bound to a name is created before
`side`'s pseudo and takes VC6's first-preference EAX (`xor eax,eax / setne al
/ push eax` at all eight sites); left inline it falls to DL/CL. Closed:
`get_damage_value` 93.2, `get_disease_value` 93.9, `get_misfortune_value`/
`get_blind_value` 96.6, `get_disruptive_ray_value` 97.7, `get_sorrow_value`
99.5, `get_forgetfulness_value`, `get_curse_value`. Counter-cases where naming
does not reach: `get_cure_value` 95.5 (un-naming identical at 95.4886),
`get_simple_attack_effect` 99.03, `get_attack_skill_value`, `ai_player` point
stores.
- evidence: `src/Game/ai_tactical.cpp:1380-1396`
- status: explained-lever; model rule "pseudo creation order = argument evaluation order unless a name hoists it"
- probe: none — **two reductions measured 2026-08-09 and rejected**: a
  free-function shape (flag + `side` + 3-arg fastcall sink) and a
  member-function shape mirroring `get_damage_value` both compile the named
  and unnamed spellings to IDENTICAL bodies (the small TU's scheduler
  converges them; in the member shape both normalize in EAX). The lever is a
  tie-break that only bites under the original TU's pseudo pressure —
  consistent with the corpus's own counter-cases. Orbit-local negative (E11).

### B15. Type-dependent homing eagerness — the char-local rule
`font.cpp:139-142`: naming the scanned character costs 10 points — `char c =
str[pos];` gets a stack home and a reload at every use (VC6 homes char locals
far more eagerly than ints); writing `str[pos]` at each use keeps the load in
`al`. 86.9 → 96.3 from that change alone; repeated at `font.cpp:317-320`
(load stays in DL + drops the redundant null re-test).
- status: explained-lever
- probe: none — **three reductions measured 2026-08-09 and rejected**: leaf
  compare/index shape, a 3-exit scan loop, and a scan loop with calls all
  keep the named `char` in a byte register (AL/BL) with the two spellings
  compiling identically. The eager homing needs the font TU's register
  pressure; orbit-local negative (E11).

### B16. Post-RA scheduling (identical byte multiset, transposed instructions)
`hero.cpp:1214` 98.0 (`cmp eax,-1` sunk one slot; the equipped loop's
identical copy already matches — scheduler, not source); `initialize.cpp:296`
93.9 (memcpy setup lea hoisted two slots); `town.cpp:901` 81.2 (prologue
order); `ai_player.cpp:74` 98.8 (one slot); `town.cpp:108` 99.8 (bonus copied
through `ax` vs `dx`).
- status: open-residual (scheduler model)
- probe: none (requires retail contrast; multiset-identical by definition)

### B17. Encoding-length feedback into allocation — `strip::DrawOwner`, 93.37%
Exactly 1 byte short of retail: our compile picks EAX for the base (`A1`
form, 5 B) instead of retail's EDX (`8B 15`, 6 B); EAX still holds `frame`
until the index chain's last `sub`, so the load sinks below it, the closing
broadcast schedule matches the pos==0 arm's, and the cross-jumper fires. The
pos==0 twin escapes only because its extra `codeY = 122` store keeps EAX live
across the base load, so EDX gets picked there. 20 spellings + all 24
preamble permutations measured.
- evidence: `src/Game/strip.cpp:121-166`
- status: OPEN, fully characterised — the best single end-to-end model test case in the tree
- probe: none (the phenomenon IS the 1-byte divergence vs retail)

### B18. Minimal encoding tie-breaks
`hero.cpp:2162` 99.5833 (commutative scale-1 SIB base/index swap;
pointer-arithmetic spelling byte-identical); `ai.cpp:1059` 98.5 (one
`and eax,0xff` retail keeps, six spellings all identical at 98.4697);
`ai_tactical:2096` 96.4 (byte-narrowed bit-26 test reproducible only at a
net −5.5; folded form kept as documented divergence).
- status: open-residual — probe: none

### B19. Strength reduction / induction-base choice
`smackmgr:430` (retail bases the rect pointer at `.Top`, ours `.Left`;
indexed `FrameRects[i]` bought 85.1 → 89.4); `set_melee_attacks`
(subscripting 69.70 — only the pointer spelling reproduces retail's
strength-reduced loops); `armygrp::Merge` 79.54 (retail keeps distinct
type/troop walkers, frame 0x8c vs 0x88; ours coalesces).
- status: open-residual — probe: none

### B20. Address reassociation can expose a flattened accessor — `VideoRealignBuffers`, exact
Retail adds `(pitch*y + 2*x)` before the map pointer. Pasted field arithmetic
remained at 88.92538% across term orders, indexing, casts, shifts and named
offsets. That did not establish a compiler ceiling: on 2026-09-10, calling
the existing `Bitmap16Bit::GetMap(x,y)` through the direct screen receiver
reproduced every instruction at 100%. Caching the bitmap receiver lost the
match; using its width/height accessors after the map call was byte-flat.

The 12-state interface/lifetime family produced eight distinct objects and
reproduced all eight retained candidates. Both exact candidates preserve the
direct receiver and canonical map call, with all 29 sibling scores unchanged.
The accessor is an existing Dreamcast-proven header member; the video function
itself has only a DC platform stub. The retail result supports the caller's
source hypothesis independently of the stub.

- status: explained-lever — restore the real accessor and receiver lifetime
  before attributing flattened arithmetic to a reassociation limit.
- evidence: `src/Game/smackmgr.cpp` at 0x5971f0, `include/ResourceManager/bitmap16.h`,
  the archived dialog-video source family; full VC6 build passed, five exact
  CFG blocks and zero instruction deltas.
- probe: full TU source family; no standalone reduction claimed.

### B21. Dinkumware `min`/`max` reference shape as an allocation constraint
`cmbtmgr::MaxOf`: retail's max arm homes both operands to the frame, selects
an ADDRESS with lea/lea and dereferences — what a const-ref-in/const-ref-out
select inlines to and neither a by-value helper nor an inline ternary
produces (both enregister; 93.3%). Same shape in `ai_tactical` (`lea &a / jl
/ lea &b / mov [eax]` = `_cpp_min`) and `ai_player.cpp:37`.
- evidence: `src/Game/cmbtmgr.cpp:771-777`
- status: explained-lever
- probe: `b21_minmax_ref_home.cpp` (PASS — both register parameters homed
  before the compare, each arm materializes the winner's address with `lea`
  and loads through it)

### B22. Aliasing obligations that are semantics, not allocation
`town::Deallocate` (char store aliases the char count → cannot stay in a
register; the entry test still uses the pre-loop hoist);
`cmbtmgr::RemoveArmyFromGrid` (byte store may alias the int behind `a` — only
the second block's register-local index folds its address);
`inputmgr::MouseMessageHandler` (`bufferBusy = 1` kills the `gpInputManager`
CSE; the guard chain above shares one load); `findpath.cpp:689` (may alias
the pointer member → base not kept).
- status: explained (the model needs an invalidation rule)
- probe: `b22_store_invalidation.cpp` (PASS — repeated pointer-derived load
  CSEs to one load when nothing intervenes; ANY intervening store forces the
  reload. Measured addendum from the reduction: a store to an *unrelated
  named int global* also invalidates the char-field CSE — VC6's invalidation
  is address-blind conservative, no type-based refinement)

### B23. `volatile` is not an admissible register-allocation lever
Earlier sweeps observed percentage gains from volatile locals and pointers,
but none established a real source qualifier. The source cleanliness gate
bans the qualifier at floor zero in the game and in both editors, and
`why-reg` deliberately excludes volatile mutations even when they would lower
its abstract instruction distance. Recover the real helper, type, lifetime,
aliasing obligation, or statement order.

A qualifier the original really carried is admitted only through a reviewed
row of `config/cleanliness/volatile_allowlist.tsv` (image, file, declaration,
evidence), and only when retail proves both:
- semantics: another thread (a CWinThread or `_beginthread` proc, a watchdog,
  a timer callback) or a modal loop really shares the object;
- codegen: retail keeps instructions or an order VC6 does not emit for the
  non-volatile object, shown by compiling both. VC6 does not schedule
  instructions across a volatile access and does not fold a volatile load
  into an ALU operand; it does both for an ordinary member. Other signs are a
  reload after a store with nothing between, a store a later store kills, a
  load repeated in a call-free loop, a read-modify-write split into load and
  store.
A score gain alone never qualifies. Admitted sites are reported on the
board's unratcheted `admitted volatile qualifiers` row; a row that admits no
site fails the gate. Admitted (2026-10-11): h3maped `TMapDoc::_m_bOwnsAutosave`
(autosave thread; four functions keep the volatile store/load order) and
`TMapEditorApp::_m_lastIdleTime` (watchdog thread; `_watchdog` loads it
unfolded, `OnIdle` and `Run` keep the store order).
- status: REJECTED as a codegen lever; admitted only with retail-proven
  semantics and codegen through the reviewed allowlist
- negative control: `test_reg_mutations.py` proves `why-reg` cannot offer it;
  `cleanliness/test_board.py` proves unreviewed, unused and evidence-less
  rows fail

### B24. Separate persistent globals from a deferred local aggregate — `VideoPlay`, exact
Retail stores both centered coordinates in `gSmackX`/`gSmackY`, then copies
them into the `POINT` needed after the playback loop. Computing the `POINT`
first kept `pos.x` in EBX and capped the row at 87.1912%; direct mutable x/y
removed the required POINT homes. The global-first source boundary reproduces
all 669 bytes and the retail EBX/ESI/EDI roles for x/width/height. It also frees
EBX for the zero shared by the loop tests.
- evidence: `src/Game/smackmgr.cpp` at 0x5972d0 and the six-state
  `generate-video-play-immediate-global-family.py`; 41 exact CFG blocks,
  27 matching branches, two returns and 14 agreed calls.
- status: explained-lever — preserve the persistent global stores separately
  from the local aggregate whose lifetime crosses the loop.

---

## C. Optimizer state sensitivity

### C1. Include-set / type-table population sensitivity — `initialize_game_data` (THE flagship)
A function's exactness depends on the COUNT of user-defined type definitions
and members visible in its TU, with no semantic change anywhere. Quantitative
record (byte-proven 2026-08-07/08, `config/match_baseline.tsv` ~741–927,
`src/Game/initialize.cpp:20-60`):
- One unused `struct probe_t { int a; };`: 100.0 → 96.09. An unused `enum` the same.
- 0..8-struct sweep: 100.0 / 96.09 / 96.09 / 26.18 / 97.04 / 94.07 / 100.0 /
  100.0 / 96.09 — NON-MONOTONIC.
- Post-terrain.h town.h 0..10 sweep: 100/100/94.07×3/100×4/94.07/94.07.
- Does NOT move it: blank lines, comments, typedefs, `extern int` (200-extern
  probe), bare forward declarations.
- Member population counts too: splitting `flags_00_11 : 12` into three named
  bitfields reads 26.1806 (bitfield deliberately not sliced).
- Enumerator POSITION irrelevant, COUNT matters (tail vs middle both 97.0370);
  `CREATURE_NOMAD` alone 96.09 → 26.18; +10 enumerators 97.04; +8 100.00;
  three `ESpellId` enumerators 96.09 → 90.16. Non-monotonic in both
  directions — MEASURE, DO NOT REASON.
- Mechanism (2026-10-08): handle values modulo 64 of the data symbols whose
  addresses the function uses select the live-range numbering in register
  allocation. Retail is the class at +13..+26 handles before `town.h:496`.
  See [handle-period.md](handle-period.md).
- Effects do not ADD: two change-sets each reaching 100.0000 alone COMPOSED
  read 94.0741.
- Values shown by this one row with no semantic change: 26.18, 90.16, 94.07,
  96.09, 97.04, 100.00.
- The delta is real codegen, not symbolization (unmasked `disasm --base`
  proof): copy 0 of `create_requirement_masks` byte-identical; copies 1/2
  differ (direct `mov [8*eax + gHierarchyMask+0x160], ebx` vs hoisted lea).
- Lever-header lottery (18 candidates, k=0..10): `<stdio.h>` first gives 7 of
  11 hundreds; 17 others 2–4; the honest include list 26.18 at k=0.
- A genuine model fix existed within the class: retail includes terrain.h (DC
  CodeView: funclets `$E439..$E467` at terrain.h:70-79; in 75 of the DC game
  compilands). Modelling it took 94.07 → 100.0000 honestly, ten funclets
  byte-identical to `0x4ebd10..0x4ec0de` + the `ctype<wchar_t>::id` guard.
  But the class did not close — the dummy-struct sweep still moves the row.
- status: OPEN — best-characterised phenomenon in the corpus. SKILL.md:141-156:
  no local spelling can fix this; suspect it when a header change moves an
  unrelated TU's exact function.
- probe: none (needs image-level context BY DEFINITION — the observable is
  exactness against retail as a function of the TU's include closure; a
  standalone TU has no retail reference and no honest closure to perturb)

### C2. Cross-TU coupling of the same state
Keeping the reconstruction-only dialog type source-private preserves
`initialize_game_data`'s exact optimizer population — a type's VISIBILITY,
not its use, is the input.
- evidence: `src/Game/armygrp.cpp:192-193`
- status: explained consequence of C1 — probe: none (same reason)

### C2b. SIGNEDNESS SELECTS THE CONSTANT-MULTIPLY LOWERING
VC6 emits `imul r32, r32, imm32` for a SIGNED multiply by a large constant and
expands the SAME constant into a lea/shift/add chain when the multiplicand is
UNSIGNED. Byte-proven on `hero::CheckLevel`'s LCG seed
(`SRand(level * 214013 + iLevelSeed * 156823 + 154079)`): retail emits
`lea ecx,[eax+2*eax]` (3x) / `lea edx,[eax+4*ecx]` (13x) / `shl edx,4` (208x) /
`add edx,eax` (209x) / `shl edx,8` (53504x) / `sub edx,eax` (53503x) /
`lea eax,[eax+4*edx]` (214013x) - SEVEN steps, far past any cost threshold an
`imul` would lose to - while the sibling `iLevelSeed * 156823` in the same
expression stays `imul ecx,ecx,0x26497` because that operand promotes from
`unsigned char` to `int`. Spelling only the first multiplicand
`static_cast<unsigned>(level)` reproduces retail exactly: 85.17 -> 87.13.
- SKILL: when retail expands a constant multiply into leas and shifts and your
  compile emits `imul` with the identical constant, the operand's SIGNEDNESS is
  the lever, not the constant's decomposition cost. Reordering the sum's terms
  and adding an `int` temp for the multiplicand are both BYTE-FLAT.
- evidence: `src/Game/hero.cpp:2390`, retail 0x4da709..0x4da731
- status: explained-lever
- probe: none yet (a two-line A/B in any TU would assert it)

### C3. Statement-order effects (semantically inert), measured sweeps
| Site | Sweep | Result |
|---|---|---|
| `town.cpp:108` | 4 orders of {creature, bonus, dwelling} | 99.78 / 96.84 / 89.16 / 84.98 / 84.98 |
| `ai_player.cpp:74` | all 36 declaration × assignment orders | 98.8 ceiling; plain byte assignment 86.9 |
| `recruit:455/497` | ctor store orders | `thisHero = _thisHero;` first reproduces retail's order but hoists the MonType2 load/store out of place → 95.8 (local-optimum trap) |
| `strip.cpp:138-151` | 20 spellings + 24 preamble permutations | 93.37 ceiling; 78.11 / 74.87 / 73.55 / 73.40; refutes "two stores give the scheduler slack" |
| `misc.cpp:817` | 5 spellings × 3 slots, then 9 permutations of four stores | 72.18 / 69.10 / 69.10; peak 72.18 |
| `ai_tactical:2467` | chained clear vs below-memsets vs subscripting | 87.73 / 84.86 / 69.70 |
- status: open-residual (the sweeps are the current instrument)
- probe: none (deltas are against retail bytes)

### C4. Chained-assignment order
`a = b = 0` stores b FIRST (window rect left/top); the reverse store order is
VC6's source fingerprint for the chained spelling (`src/Game/inputmgr.cpp:125-127`);
findpath's `water_walking = flying = -1` transcribed from retail's bytes.
- evidence: SKILL.md:123-124
- status: explained-lever
- probe: `c04_chained_assign_order.cpp` (PASS — one `xor eax,eax`, `+4`
  member stored before `+0`)

### C5. Construction phase is observable in the store schedule
`soundManager::soundManager` EXACT: `MP3Playing` in the member-initializer
list emits its byte clear BEFORE the derived vptr store; in the body it
schedules after and plateaus at 99.0312. `inputManager::inputManager` EXACT:
the 64-element clear before the vptr proves nontrivial member construction.
- evidence: `src/Game/soundmgr.cpp:157-160`, `src/Game/inputmgr.cpp:201-205`
- status: explained-lever
- probe: `c05_ctor_init_schedule.cpp` (PASS — init-list clear lands before
  the vptr install; body assignment after)

### C6. Aggregate initializer ≠ member-by-member
`armygrp::SplitArmy` EXACT (member-by-member in store order; the equivalent
aggregate initializer changes the store schedule and does not match);
`ai_player.cpp:78-80` (aggregate scores 89.3 but is structurally wrong —
retail read-modify-writes BOTH storage units, which an aggregate initialiser
never does).
- evidence: `src/Game/armygrp.cpp:289-291`
- status: explained-lever
- probe: none (not yet reduced; a bitfield-adjacent RMW shape is a candidate
  future probe)

### C7. Import-declaration form is per-TU state
`call [__imp__X]` needs a dllimport declaration; `call _X@N` thunk form needs
a plain declaration. The form is PER-TU (`timeGetTime`: kbwin IAT vs
button/misc/mousemgr thunk); a plain redeclaration downgrades dllimport and
dllimport-after-plain loses; declare file-locally where the thunk form is
needed.
- evidence: SKILL.md:115-119; `src/Game/mousemgr.cpp:579-580`
- status: explained-lever
- probe: `c07_import_decl_form.cpp` (PASS — both forms side by side in one
  TU: `call DWORD PTR __imp__timeGetTime@0` vs `call _timeKillEvent@4`)

### C8. Cross-family confirmation from homm2 (MSVC 4.2) — same class, better instrumented
From `docs/patterns/msvc42-tu-declaration-state.md` (+ raw `.tsv`) and
`docs/msvc42-optimized-nonlocal-islands.md`: an unused header-level `typedef
enum` changed 22 raw bytes of `font::GetCharacterWidth` (same size/frame/CFG/
relocs) and 11/3/2 bytes in three LATER functions while four earlier stayed
identical → a cumulative state consumed at particular later lowering
decisions. Unused one-member struct: icon2bc 1368 → 1372 B; typedef enum:
1368/89 → 1390/92, WIDGET `Main` 752 → 756; plain typedef alias neutral;
unused member-function declaration changed /O2 and /Od TUs; supplying the
in-class body changed further functions though never called. Exact
predecessor bytes do not imply neutral predecessor state (six-parameter copy
left 90 ctor bytes exact, changed later `Main` by 473 raw positions).
`__FILE__` path changed a string reloc + two raw bytes elsewhere. Include
presence and transitive surface matter; order only when it changes the parsed
surface. /O2 TU-cumulative register steering (`bitmap::CopyTo` exact alone,
89.59155 combined, restored by removing two redundant aliases). /Od TU-global
commutative parity flipped by bodying SIBLING functions
(`game::GetNumThievesGuilds` 92 → 100, `philAI::SetupRelativeHeroStrengths`
98.9 → 100, `ExperienceValueOfStack` 96 → 99). Non-local prologue effects
(`FlipIconToBitmap`). Negative results are orbit-local.
- status: cross-family evidence for C1's mechanism (different compiler)
- probe: none (MSVC 4.2 is outside this pinned toolchain)

### C10. A byte local's SIGNEDNESS decides whether it gets the recycled
### parameter home - and the DC type record is the oracle
`NewfullMap::readSpellScrollData` sat at 96.0056 with 26/26 blocks, 12/12
branches, 8/8 calls and every reloc agreeing; the whole gap was one frame-home
swap (retail `char_buffer` at the recycled `[ebp+0xb]` and `padding[3]` at
`[ebp-0x10]`, ours reversed) plus its single consequence - a byte sitting in a
whole dword slot lets VC6 read it `mov eax,[slot] / and eax,0xff` and then FOLD
`x ^= (x ^ b) & 0xff` into `and dl,0 / xor`, one instruction shorter than
retail's byte load plus literal xor/and/xor. Declaring the local `char`
instead of `unsigned char` - the Dreamcast type record says `T_RCHAR(0070)` -
closed the row to 100.0000 on that one word. Declaration ORDER does not reach
it: all six orders of the three locals, with `padding` hoisted to function
scope, are byte-flat.
BOUND, measured the same day: this is a PER-BODY lever, not a family rule.
`readResourceData` declares the same local `unsigned char` and is exact either
way. And a mechanical scan of the top 260 sub-100 rows at their banked MAX -
matching every DC `T_RCHAR`/`T_UCHAR`/`T_SHORT`/`T_USHORT` local against a
same-named declaration in our body - found ZERO further mismatches, so the
lever is exhausted for same-named locals and only survives where our body
renames the DC's.
- evidence: `src/Game/mapcell.cpp` readSpellScrollData note; scan `build/p36-sign.py`
- status: byte-proven, one closure
- probe: none yet (a c*-family oracle case would need a two-Read body)

### C11. Reading the DC LOCAL-SCOPE SWEEP: only an absent CONSTRUCT pays
The sweep (list every Dreamcast procedure-scope local, subtract the names our
body already uses) has a high false-positive rate, and the difference between
its hits is worth stating because it decides where to spend a measurement.
Every closure it produced in polish lane 36 came from a name whose CONSTRUCT
was absent, not merely its spelling: `Recalculate`'s seven per-iteration widget
ids (+11.2), `FizzleForwardX`'s three per-row pointer walkers and nine channel
locals (+8.7), `readScholarData`'s `scholar_info` POINTER (-> EXACT),
`readResourceData`'s `count` (-> EXACT), `SetRolloverText`/`QuickInfo`'s
`thisHut` and `DrawAdvObj`'s `Obj` (a container row addressed once instead of
subscripted twice).
The misses are all the other kind. A DC name our body carries under a
different spelling (`player`/`iThisPlayer` swapped, `this_generator` =
`mapGenerator`, `this_font` = `pFont`, `enemy_army_group` = `group`,
`slotAtt` = `slot`, MirrorImage's four loop counters shifted one step across)
is byte-inert by construction. Worse, a DC local can be DECLARED AND NEVER
READ in the Dreamcast body itself - `TTradeResourceWindow::Update`'s three
"Temp" locals and `THillFortWindow::Recalculate`'s `iBestHeroValue` group have
no instruction touching their slots - so before spending a build, grep the DC
disassembly for the slot. And a DC-proven SCOPE can lose: hoisting
`CreatureBankEvent`'s `artifact` record to the DC's function scope - the exact
shape that took `type_record_shroud::load` 84 -> 100 - costs 0.64 there.
- evidence: this lane's residual notes across 14 bodies
- status: methodology bound, measured
- probe: none (not a compiler behavior)

### C12. A member function's identifier spelling is TU state
`cspriteframe` (2026-10-06): with every flip/alpha parameter `bool` (DC `_N`
manglings), renaming only `CSpriteFrame::draw` changes the instruction
selection of later functions in the TU. `DrawSpellEffect`'s two blend loops
emit retail's dword `mov ebx,[s_div2mask]; and edx,ebx` / `and ebx,dword
[s_div2mask]` under the names `Draw` (DC's original), `drawz`, `drawA` or
`drawB`, but word-sized `and dx,word [s_div2mask]` under `draw` or `drawRle`;
`drawCreatureImpl` (93.70 <-> 95.88) and `drawAdvObjWithFlagAlpha` move with
it. Retyping `draw`'s two flags `unsigned char` (which changes the decorated
name) has the same effect. Removing `DrawSpellEffect`'s own `draw` call does
not, so it is not a call-site conversion. Treat a residual that flips with an
unrelated symbol's spelling as name-keyed compiler state, not missing source:
the project's normalized names cannot reproduce the original table.
The width follows the mask's `.bss` placement (2026-10-08): VC6 ANDs a
`unsigned short` global as `and r32,dword [g]` only when the object places
it on a 4-byte boundary, and as `and r16,word [g]` at 2 mod 4. Retail puts
`div2mask` at 0x6968a4 (dword ANDs) and `div4mask` at 0x6968aa (word ANDs);
renaming the TU's statics moved both masks to 2 mod 4 and every AND became a
word. `.bss` order is name-hashed ([data layout](data-layout.md)), hence the
name sensitivity. Which blend term VC6 schedules first also moved with TU
names in `cspriteframe`.

The map editor retains DWORD ANDs for `div4mask` at 0x5a991c, while the
game retains WORD ANDs at 0x6968aa. The shared source's four remaining
editor mismatches are ten mask-width instructions; the field remains the
native-proven `unsigned short`. Restoring the cropped-constructor `bool`,
native class declaration order and getters, local RLE constants, `TPixel`
and the encoders/renderers' `TOffset`/`TDstPixel` aliases preserves the
game's 14 exact functions but leaves those editor widths unchanged. DC
places the two file RLE constants on adjacent source lines 46/47, but its
symbol-record order does not order their definitions against the masks.
Loki likewise interleaves masks with RTTI and places known later local
statics before their file-scope inputs. Neither is evidence for reordering
those definitions, changing the mask type, or adding padding.

An unchanged-source compiler control also leaves the residual intact:
SP3, SP3 C1XX with RTM C2, and full RTM C1XX/C2 emit identical sprite
instruction/relocation listings and place `div4mask` at `.bss+0xe`.
The full RTM front end is the locally provenance-recorded 12.00.8168
C1XX (`4095e9e8...`); the repository's ordinary RTM overlay is intended
for C/zlib and still contains SP3 C1XX, so it alone is not a C++ RTM test.
No production profile changed. The editors' Rich totals do not uniquely
attribute this compiland: reviewed identical library sections can represent
several possible archive members.
- evidence: `src/ResourceManager/cspriteframe.cpp` DrawSpellEffect and drawTileShadow notes
- status: observed; the width is the global's placement, the order behind it unmodelled
- probe: none (needs the full TU)

### C13. The TU's first globally optimized function compiles differently
C2's global-optimizer driver leaves its phase flag (`.bssbe 0x9f120`) at 1
after every function; only the first function it optimizes in a TU starts
from the zeroed back-end state. With 0, branches whose compare has a constant
outcome (typically inside an inlined helper called with constant arguments)
are folded one stage later, which can change argument push scheduling.
`combatManager::show_creature_spell_error` (0x4922f0) is retail-exact only with
1; it lost that when two dynamically initialized statics were moved out of
`drawing.cpp` (3f0b03da3) and it became the TU's first function.
- evidence: [phase-flag.md](phase-flag.md)
- status: mechanism traced (driver stages, reader decision, probes)
- probe: `c13_phase_flag_first_function` (identical first/second bodies)

### C14. A phase-1 function can need the phase-0 assembly from source
`game::SetupDynamicStuff` (0x51bd50, 9692 bytes) stayed at 99.01 after its
statements were right. `homm3 vc6 compile-m overview --function 0x51bd50
--score` gave exactly two assemblies over every phase x offset state: the
current phase-1 one (99.0124) and a phase-0 one (99.9929 at all 64 offsets)
that already has retail's dwelling-loop allocation (`currTown` in esi, the
CSE'd 64-bit building mask spilled) and frame size. Retail is phase 1 (its
range and Dreamcast's overview.obj both open with the ten `terrain.h` mask
initializers), so the phase-0 allocation is a statement-independent class
that the retail source reached through variable births. Two ordinary source
facts reach it byte-exactly: the two button cleanup loops count with the
per-row `curButton` (rather than the shared `item`), and `int row = 0;` at
the declaration (the first-assignment birth of regalloc.md 6c, which also
fixes the two `[top + row]` SIB orders). Each alone stays at 99.99 / 99.02.
Mapping the counters by meaning (`curButton`, `curTextButton`) does not work
(99.01), so the mapping is a measured fact, not a naming rule.
Other ways into the same class, none adopted because they invent variables:
a named zero local used by one cleanup loop's init (any use if declared
before the early-return test), or a fresh counter in only the first or last
cleanup loop; the same variable in all three loops is a third class (98.63).
Flat: handle shifts by local typedefs at thirteen statement positions (the
function is offset-insensitive), declaration order of the scalars, and
declaration initialisers over their subsets. Method: run compile-m first,
then search source variants that reach the better class (a batch of
isolated compiles through `source_families` machinery scores ~4 variants per
12 seconds), and only then decide which variant is a natural spelling.
- evidence: `src/Game/overview.cpp` SetupDynamicStuff comment; compile-m table
- status: explained-lever (class reached; original spelling unproven)
- probe: none (needs this function's pseudo population)

### C15. Deleting duplicate extern declarations moves unchanged functions
`events` (2026-12-02): `include/Game/cmbtmgr.h` and `include/Game/hero.h` both declared
`extern unsigned char gbRetreatWin; extern unsigned char gbSurrenderWin;`.
Removing only the `cmbtmgr.h` pair changes no token of any function, yet the
exact `advManager::DoCombat` (0x4ad470) falls to 99.62% and its unwind
funclets lose their retail placement (link-diff code-absent +63); restoring
the pair restores 100%. In a second batch (drops from `advmgr.h`, `events.h`,
`hero.h`, `kb.h`, `philai.h`, `text.h`, `town.h`, `townmgr.h`),
`type_sacrifice_window::create_artifact_widgets` falls to 99.57% (code-absent
+165, its fifteen funclets) only when both halves of the batch are applied;
either half alone keeps 100%. That is a count, not a particular declaration:
the [period-64 handle effect](handle-period.md), reached by deleting
handle-consuming declarations above the function. It is CUR noise for an
unchanged function (its MAX holds), but it combines with any token change in
the same build: DoCombat's first measurement coincided with a rename inside
it, so its MAX reset to the dipped CUR. Build header-declaration cleanups
separately from renames, and check them with all-units builds of every image.
A header file counts by itself (2026-12-03): `enum hero_seqid` moved out of
`hero.h` into a header of its own that `hero.h` includes at the very place
where the enum stood, with the line numbers behind it kept, takes `events`'
exact `advManager::ReceiveHeroTownData` to 99.98%; the same enum appended to
the last header `hero.h` already reads ahead of that place changes nothing.
And writing an in-class inline body out of line shifts the count for every
reader of the header: `rmg.h`'s three constructors and one added destructor
declaration take `singleselectionwindow`'s `CEnterNameEdit::onKillFocus` from
100 to 99.87% (two locals swap stack slots), each sub-edit alone as well.

### C9. Measurement hygiene the corpus depends on (model-training caveats)
objdiff fuzzy gives partial credit for a differing displacement (a 97%
function can have every local mis-slotted); masked diffs hide immediates (the
IDC_ARROW and 0x54cc bugs); reloc-name-only rows on data are cosmetic; scores
against a broken build are void. CUR <= MAX <= HIST: MAX is the current
implementation's work frontier, while HIST exposes peaks lost across edits.
- evidence: homm2 `docs/patterns/INDEX.md:12-15`; SKILL.md:69-71
- status: doctrine
- probe: none (not a compiler behavior)

---

## D. Control flow / other

### D1. goto non-rotation and non-LICM (the stated lever)
A top-tested loop with ONE call site and no import hoist = retail source used
`goto`; while/for(;;)+break get rotated (duplicated condition) AND win the
import an LICM hoist (`kbwin::Process1WindowsMessage`). "VC6 does not rotate
or LICM goto flow."
- evidence: SKILL.md:88-91
- status: explained-lever, but REFINED by D2/D11 — the form, not the keyword, decides
- probe: `d02_loop_rotation.cpp` (PASS — the rotation half: `while (g)` gets
  the duplicated guard, two compare sites; see D2 for the goto caveat)

### D2. The loop-form lever is form-specific; the goto transcription is NOT always the unrotated one
`smackmgr::VideoPlay` 77.7 → 87.2, 27/27 branches: the wait loop MUST be
`while (1) { if (gSmackVideo == 0) break; … }`. Every other spelling —
`while (g)`, `for(;;)+if-break`, `do{}while(1)`, the explicit goto
transcription — lets VC6 rotate, duplicating the guard after VideoDrawRects
and jump-threading the VideoNeedsUpdate arms to the epilogue. Retail's loop
is unrotated: five back edges land on the single top test, which is why the
loop-invariant `xor ebx,ebx` sits inside the header.
- evidence: `src/Game/smackmgr.cpp:125-137`
- status: explained-lever that contradicts the naive reading of D1
- probe: `d02_loop_rotation.cpp` (PASS — `while(1)+break` stays top-tested
  with an unconditional `jmp` back edge; `while(g)` rotates) and
  `d03_goto_loop_duplication.cpp` (PASS — the literal `retry:` goto
  transcription gets its whole body TAIL-DUPLICATED/peeled, two copies of the
  stores and the call, while the equivalent `while(1)` form stays single-copy:
  direct standalone proof the goto spelling is not the unrotated one)

`CDPlay::FlushReceiveQueue` (`0x4976b0`) independently closes to 100%
from a current 71.2697% / banked 72.9438% with the same loop-form lever
(2026-09-06). Dreamcast proves the constructor, zeroed buffer size, Receive,
AllocSize, and the two-part bottom predicate. `do { ... } while (retry || ok)`
peels the first receive; `while (1) { ...; if (!retry && !ok) break; }` retains
one body. All 19 blocks, 10 branches and five calls match retail. Both forms
preserve the same helper calls; no caller-side duplication of AllocSize's
size guard or inline suppression is required.

The shared descending worklist search in `CreateRiver` (`0x548df0`) and
`BuildRoadCostMap` (`0x547880`) confirms this distinction inside an
auto-inlined helper. `while (1)` retains the midpoint calculation and
comparison at one loop header, with two unconditional back edges. The
`for (;;)` spelling, an initial midpoint followed by `while (first < last)`,
and a `for` with midpoint updates all duplicate the guard. Changing only
the loop form banks 76.5058% -> 79.8160% for the river and 75.6686% ->
81.8701% for the road. `while (true)` and moving the inserts into the loop's
exit arm are byte-identical to `while (1)`.

### D3. Restore the ordinary helper before diagnosing loop rotation — `VideoClose`, exact
The former hand-expanded resume/close sequence capped at 95.9231% and made
retail's three pause-count tests look source-inexpressible. Restoring the
ordinary `VideoResume`, sound-service, `CloseSmacker` and `closeBinkVideo`
calls recovers the natural inline decisions and all 225 retail bytes. Loop,
guard and goto spellings were valid negative controls within the flattened
body, but they could not model the missing helper boundary.
- evidence: `src/Game/smackmgr.cpp` at 0x5975f0; the retained helper bodies and
  ShowVideo's independent expansions.
- status: explained-lever — establish canonical call boundaries before
  treating optimizer control flow as a compiler ceiling.

### D4. Merged-return blocks — SOLVED as a source shape
`path.cpp` head, TU 75.97 → 92.13%, 1/8 → 6/8 exact in one edit:
```c
if (index < 0)  goto off_grid;
if (index >= 187)
off_grid:       return <fail>;
```
emits retail's `test/jl A; cmp/jl B; A: <fail-block>; B:` exactly — guard 1
jumps into the block, guard 2 falls into it, the block sits BETWEEN the
guards' flow instead of duplicated per guard (split ifs, +4 B each) or sunk
to the end (`||`, `&&`+goto, `!(a && b)`, goto-after-block: all four
re-thread to the sunk form, ~11 points worse). Closed `FindPath`,
`GetAdjacentCellIndex`, `GetAdjacentCellIndexNoArmy`, `get_adjacent_hex`;
same trick for `ValidAttack`'s non-return merged block.
- evidence: `src/Game/path.cpp:6-32`; SKILL.md:83-87 (still filed there as a residual class)
- status: explained-lever
- probe: `d04_merged_return_goto.cpp` (PASS — the exact layout: `jl` into
  the fail block, second guard falls in, one `or eax,-1`, two rets)

### D5. DUP-EXIT: our CL duplicates epilogues at split exits where retail merges
`town::check_shipyard_square` (nested ifs with ONE `return 0` = retail's 8
branches / 2 rets; the flat seven-`return 0` chain assembles byte-for-byte in
the body but duplicates the five-instruction epilogue at every gate: 8 rets,
17.0). `town.cpp:840` 81.2 (nested beats flat 64.2 and explicit-tail 62.6);
`soundmgr::StartMP3` (negated outer `if` with the Leave textually last closed
the duplication AND flipped the tail-merge in one step); `button.cpp:125`
67.4 → 88.1 (two exits BREAK to one shared return; own-returns expand the
inlined deselect twice, +8.4); `ai_combat::take_damage` (early return
instead of else = 97.06).
- status: explained-lever
- probe: `d05_dup_exit.cpp` (PASS — flat chain: 4 rets with the final gate
  folded branchless neg/sbb/neg; nested single-`return 0`: 2 rets, one merged
  fail exit)

A further closed case is `SmackManager::NextSmackerFrame` (0x598eb0):
assigning the real `g_smackDirty` byte from the complete short-circuit
predicate, then testing that byte for the early return, produces 100%.
The call to `_SmackWait` still precedes the store; no intermediate state is
published. A 15-state family reproduced ten elites: all three track-selection
spellings using the actual global result were exact, while local `bool`,
`unsigned char`, and `int` carriers did not close the exit layout. Inspect
whether a recovered state output itself owns the decision before rewriting
returns or treating the epilogue as an allocator ceiling.


The Bink sibling `BinkManager::NextBinkFrame` (0x44daa0) has the same state
ownership: assign `BinkManager::needsUpdate` from the complete readiness predicate, then
return if it is false. With the separately recovered Windows sound-service
call boundary, this closes 92.9245% to 100%, including idle-clear placement and
the final draw call/shared epilogue. Three source states produced two distinct
objects and both reproduced; early-return and positive-work-arm forms of the
real global result were exact. Separate true/false stores and completion-arm
reordering did not close the layout. Keep the paused test after publication.

### D6. The opposite direction: retail duplicates where we merge
`ai_tactical` 75.5 → 95.9 (three guards goto INTO the third one's body; `||`
sinks the value/10 block); `armygrp::TSplitWindow::WindowHandler` EXACT
(the source-false duplicated end-dialog spelling was only a 99.917 local
maximum; Dreamcast's two state values, one shared slider update, and positive
changed-hover scope with its own return make VC6 select retail's duplicated
tail layout); `armygrp::modify_spell_damage` EXACT
(mutate in each arm + break to shared return makes VC6 duplicate precisely
retail's epilogues); `adventureoptionswindow::WindowHandler` EXACT (99.9367
duplicated the source tail and looked like a mouseX register wall; Dreamcast's
explicit exit state plus one shared tail selects retail's register staging);
`town::get_legion_bonus` 81.7 OPEN (retail's FOURTH exit
carries a dead `xor eax,eax` no spelling reproduces — an allocator tie-break,
not statement order; sweeps 73.87 / 81.07 / 73.87 / 81.73, four source
returns re-merged to three).
- status: mixed (`WindowHandler` CLOSED 2026-08-28; get_legion_bonus OPEN)
- probe: none (each shape is a retail-contrast; the duplication our CL
  performs is covered by d05)

### D7. Cross-jumping we perform and retail does not
`strip::DrawOwner` (inline portrait-name read lets VC6 cross-jump the closing
broadcast into the pos==0 arm's, 78.11; a local breaks the merge but sinks
the codeX store, 93.37 — pinned between two defects). Matched counterpart:
`File::Open` (retail cross-jumps the two `CreateFileA` calls into one site,
`src/Game/winfile.cpp:99`).
- status: open-residual
- probe: none (needs the two-arm context + retail contrast)

### D8. Ternary as a CFG/merge instrument — the three-operand selector
`ai_combat::get_total` 83.6 → 100.0: the `?:` on the return expression merges
both arms into one pseudo, homed in edx, copied out with the closing
`mov eax,edx` retail has; on the null path the merged pseudo is already the
zero `_M_start`, so no `xor eax,eax` either — both deltas one cause.
`ai_tactical` war-machine tail: only the merged pseudo puts the /5 quotient
in edx. Counter-case: doubly-nested ternary catastrophic (75.5).
`misc::TPickANumber`: retail clamps with a BRANCH — an if on a copy, not a
ternary (ternary compiles to branchless `setl/dec/and`). SKILL: small-int
ternaries → `sete/sbb`; `(dir+3)%6` signed → `cdq/idiv`.
- evidence: `src/Game/ai_combat.cpp:1364-1383`
- status: explained-lever
- probe: `d08_ternary_selector.cpp` (PASS — ternary: `sub edx,ecx / sar
  edx,2 / mov eax,edx` EDX-homed merge; if-spelling: subtract targets EAX
  directly. The no-`xor` half is context-bound to the inlined `_M_start` and
  not asserted standalone)

### D9. Switch lowering — emission order is source order
`armygrp::GetArmyMorale` 80.56 → 96.56 (named no-op exits keep all nine town
values visible, producing retail's two compressed byte-selector tables; empty
`break` cases fold into default too early); `button::Main` +8.9 (WIDGET
sub-switch in retail's emission order, not ascending); `modify_spell_damage`
EXACT (Air, Fire, Earth, Water, then the Golems); `army::ValidAttack`
(`facing` is a real `switch` — the `sub ecx,0 / dec ecx` chain — which lays
DEFENDER first, no if/else ordering reproduces it: 69.3 / 74.5);
`inputmgr::KeyToASCII` (case bodies in KEYBOARD ROW order = source order);
`armygrp:1217` (VC6 cross-jumps the shared inc/dec bodies);
`SiegeMonsterToSiegeArtifact` inlined = "the jump table at 0x5504d4".
- status: explained-lever
- probe: `d09_switch_source_order.cpp` (PASS — bodies emitted 3333, 1111,
  2222, 4444 in source order under a 4-entry value-mapped jump table)

`advManager::GetSoundId` (0x418620) supplies a native cross-architecture
control: Mac keeps separate equal-valued return arms that the reconstructed
source had grouped. Restoring their order and separate returns raises Windows
96.9031 → 99.3202. Mac also keeps creature case 6 at 0x191fc apart from the
default at 0x19204, although both return 42. Restoring that explicit case
reproduces the compact selector table and reaches 100%; the full build loses
no MAX. Equal case results do not establish shared source labels, and a case
equal to the default can still affect VC6 table construction.

`townManager::SetCommandAndText` (0x5c77a0) has another equal-default
case group: Mac sends both no-hotspot (-1) and panorama (147) to 0x1bfe04,
separate from default at 0x1c057c. Separating only -1 lowers the score;
restoring both labels raises 99.03 → 99.7496. Native strip-before-index
assignments then reach 99.9775. This illustrates why an incomplete label
group can make a supported source model appear worse. Canonical helpers
remain unchanged.

### D10. Loop induction and index-type forms
`ai_combat` 89.8 → 100.0: the Dismiss loop's index is a SHORT consumed 32-bit
— VC6 carries the trip count separately (`mov edi,7 / dec edi / jne` beside
`inc esi`), and needing edi in the first arm stops the `push edi`
shrink-wrap, which fixes the monsters-row add order — one declaration, three
deltas. Alternatives measured: long `!=` 93.37, long `<` 92.02, int 93.37,
unsigned 93.37, `while(i != N)` 90.79, `do{}while(--left)` 98.65, descending
96.57. `get_area_effect_value`: only `for (long i = targets.size(); i-- > 0;)`
tests the raw count signed AND latches on the pre-decrement value.
`armyGroup::armyGroup` RETAIL-EXACT: `i < 7` first sinks that half to the
back edge. Unsignedness propagates from `size_type` (unsigned divide + `jae`).
`font::LongestWrappedLineWidth`: the null test must be the rotated loop
condition; a second condition duplicates at the bottom (87.5).
- status: explained-lever family
- probe: `d10_short_induction.cpp` (PASS — the core short-index rule:
  separate down-counter + `inc`, no `cmp`; int twin compares the index, no
  `dec`. The shrink-wrap and latch-form corollaries stay in-tree)

### D11. LICM we perform and retail does not
`iconwdgt.cpp:248-256`: our CL hoists the whole loop-invariant table
initialisation into the preheader (hence the literal 2 needed once → volatile
EAX, `this` keeps EDI, 0x24-vs-0x20 frame); rewriting the re-roll as a `goto
retry` bottom-tested loop is byte-identical — VC6 recognises the same natural
loop and still hoists (direct counterexample to "no LICM for goto flow").
`town.cpp:903` (the LICM'd `active` pair).
- evidence: `src/Game/iconwdgt.cpp:248-256`
- status: OPEN
- probe: none — **two reductions measured 2026-08-09 and rejected**: with a
  dead local table DSE deletes the stores outright (constant-folded return);
  with the table live-out (passed to a sink after the loop) our CL keeps the
  invariant stores INSIDE the loop — the hoist needs the iconwdgt loop's
  actual body. Bonus finding while reducing: the goto twin got its body
  peeled, which became probe `d03` (D2)

### D12. Jump threading, elsewhere
`font::DrawBoundedString` family 96.33 → 96.81 (two-break `for(;;)` routes
BOTH exits through the shared `if (pos <= lineStart)` instead of letting VC6
jump-thread the lineStart exit straight to the assignment); also VideoPlay
(rotation causes threading) and VideoClose (D3).
- status: explained-lever (spelling-dependent)
- probe: none (delta is against retail layout)

### D12b. A statement between a ternary-valued assignment and its test keeps the test
`TScenarioOptionsBonusDlg::OnSelChangePlayerCombo` (h3ccmped 0x42f780,
2026-12-03): `int old = p.getMainTownType();` (an inlined `flag ? field :
-1`) directly followed by `if (old != -1 && ...)` compiles with the `-1` arm
jumping straight to the exit and no `or ebp,-1`. Retail keeps
`mov ebp,[..] / jmp / or ebp,-1 / cmp ebp,-1 / je` (the only adjacent
`or r,-1 / cmp r,-1` in the three images). The fold needs the assignment and
the test to be adjacent statements: it survives nested ifs, early returns,
`||` returns, a named second operand, an if-form getter, `const`/`unsigned`
locals, a constant-initialised local between them (`int index = 0;`), a copy
(`int b = old;`), a dead expression statement (`static_cast<void>(a != b)`)
and a reference to a scalar member used later. It is blocked by a statement
that leaves a value behind: a member load (`int p = _m_player;`, which also
moves that load ahead of the test) or the binding of a member object's
address (`CListBox& list = _m_bonusList;`), which costs no instruction since
the address folds into its uses. The same binding placed before the
assignment or inside the if does not block it. `old + 1 != 0` is not folded
either (`lea eax,[ebp+1] / test eax,eax`), so this is a rewrite of the
compare over the ternary's arms, not constant propagation.
`homm3 vc6 compile-m` gave M=1 for the function: source, not TU state.
The same family closed `TMainFrame::OnCreate` (h3ccmped 0x427290, 99.18 ->
100): `LONG x = textMetric.tmAveCharWidth;` after a call, used by the next
statement and again after a further call, compiles as `mov ecx,[m] / mov
esi,ecx` (the load is substituted into the first use and copied for the
second), and that changed pseudo order also lets VC6 park zero in EBX for
the rest of the function. Reading the member through a reference or pointer
to the structure (`const TEXTMETRIC& metric = textMetric; LONG x =
metric.tmAveCharWidth;`) gives retail's single `mov esi,[m]` with no zero
register, wherever the view is bound, as long as it is not also the earlier
call's argument. A reference to the member itself reloads after the call.
- evidence: `src/CampaignEditor/ScenarioPropsStartingOptionsPage.cpp` and
  `src/CampaignEditor/MainFrame.cpp` notes
- status: explained-lever (which member or view retail's source bound is unknown)
- probe: none

### D13. Bool materialization
`unsigned char f = expr != 0;` → `setne`+byte; comparing normalized ints →
`neg/sbb/neg`; retail mixing both in one compare = one side was a byte local
(`AppWndProc` fMinimized/fActive). `findpath::Clear` 96.88 → 100.0: the
fly-plane flag as `unsigned char` makes VC6 reuse the register holding fly
and zero-extend after (`setne bl; and ebx,0xff`) instead of clearing scratch
first — and freed the pressure behind the pointer-local's spill, closing both
residuals together. `army::ValidAttack`: positive `if (…) return 1; break;`
per case — the negative form folds the three `return 1` tails into
`setge`/`sete`/neg-sbb-neg, losing exactly three branches.
- evidence: SKILL.md; `src/Game/findpath.cpp` (Clear)
- status: explained-lever
- probe: `d13_bool_materialization.cpp` (PASS — all four idioms: `setne al`
  + byte store for the uchar flag; `xor/test/setne` for an int normalize of
  a register value; `neg/sbb/neg` for `!= 0` of a CALL result (value already
  in EAX); `neg/sbb/inc` for `== 0`)

`CDPlayLobby::TestLobbied` (`0x498b70`) improves from 88.4210% to 96.4912%
by recording the final HRESULT in each return path. The failure-first guard
preserves retail's three branches and four returns; the stores combine into
one executed write. The only remaining difference is `test; pop edi; store;
jge` versus retail's `test; store; pop edi; jge`. All 85 exact siblings retain
MAX. This is a source model supported by effects and control flow, not proof
of a unique original spelling; Dreamcast compiles this Windows body out.

The former direct-store model provides a measured conditional-select
control. A passive trace of pinned SP3 C2 12.00.8447
reproduces all 53,191 object bytes except the COFF timestamp. Three conditional
branches and four return pseudos survive global optimization. Pass RVA
`0x27954`, through recognizer `0x2ee61`, replaces the final diamond with
select opcode `0x18f` and reduces returns from four to three; subsequent
lowering emits `setge` (`0x129`). This is earlier than tail merging.

The eligibility call at `0x2f020` to `0x4b550` accepts constant 1/0 operands
of type `0x2001`. At cost gate `0x4b79a`, the usable cost is 2 and the
threshold is 10 (CPU 5, option bit 23 set). The neighboring CPU/size-speed
thresholds are 9 and 12, so that threshold alone does not justify changing
the compiler profile. The recognizer rejects extra predecessors to the
result arm. A single shared failure label does avoid conversion, but emits
only two returns. Sharing just the initial HRESULT failure or allocation
failure with the final failure gives three returns; later epilogue handling
does not restore retail's four. These are not matching source fixes.
Severity and success switches retain extra extraction/dispatch instructions.
They do not explain the four-return layout recovered by per-path recording.

A separate pre-allocation exit-suffix duplicator (`0x2a996`, called at
`0x68552`) does not rescue those shared-failure models. It examines only the
penultimate block, not every shared false-return block. A passive replay of
the preserved shared-failure IL reproduces all 53,175 object bytes and
observes `0x3b96` returning zero at `0x2aa03`: after leading labels, the
selected block contains only end marker kind `0x19`. It therefore rejects
at `0x2aa0a`, before its payload-count (at most two) or predecessor-product
(at most eight) gates. The actual false/true result assignments are in
earlier blocks. The mixed-sharing and per-arm snapshots have the same empty
final join. No evidenced cleanup or common exit operation supplies the
missing executable suffix; moving the fetch-status write there would also
change the query/allocation failure paths.

A distinct later pass, `0x39f2d` at driver call `0x68695`, does duplicate
shared epilogues. Both walks require an unconditional transfer (kind `0x11`,
zero `tuple+0x20`); the three conditional failure edges in each preserved
shared-failure model fail this entry gate before cost evaluation. Existing
identity-gated checkpoints show one native return becoming two in the fully
shared model, or three in the mixed-sharing models, as their unconditional
jumps become epilogues. The active copy limit is 20 encoded bytes, not the
earlier suffix pass's payload count. It is not the failing condition here.

A fully assigned nested bool result, with one common source return and no
entry default live across calls, supplies a distinct control. With per-arm
final status recording it reproduces the identical 96.4912% lobby section
and all four native returns. With a common final status store it reproduces
the 88.4210% three-return `setge` body. Thus a single source return is compatible
with the four-exit layout, but these coherent result-lifetime changes do not
resolve the store/restore order. Both full-TU controls reproduce.

The per-path model has a member store plus a return in each arm, so it
survives conditional-select conversion without a select event. An identity-
checked trace reproduces 53,351 object bytes. Restore insertion `0x335cd`
places `epop EDI` before the comparison. The first `0x3465c` pass cannot
combine the stores: its dispatch at `0x34867` skips common-prefix hoister
`0x36423` while per-function flag `0xac348` is 1. The driver clears that flag
at `0x68660`, and the second invocation moves the common store immediately
before `jge`. Both stores already had equivalent operands before the first
invocation; a changed operand is not what enables the second one. Scheduling
at `0x3ad9b` then moves the test ahead of `epop`, leaving the residual order.
The earlier generic checkpoint `0x683e6` already gives both stores identical
destination descriptors, memory identity/value number and HRESULT source;
a shared-reference spelling has no demonstrated address-equality defect to
repair. Both `0x3465c` calls are after allocation and EPOP insertion. The
gate clears only after native/register cleanup `0x34d29`, so it is not a
pre/post-allocation switch. The late hoister explicitly accepts return arms
through `0x364e4`/`0x86cea`. No source-controlled setter of the phase flag
was found in the bounded static audit.

Restore placement itself follows register-use regions, not status writes.
Inside `0x335cd`, worker `0x33bc5` propagates per-block register-use masks
and `0x34393` chooses region boundaries. At a terminal conditional branch,
`0x3427e` also backs over its preceding comparison when operand-use check
`0x21bab` finds no use of the restored register. The per-path model's EAX
comparison does not use EDI; its status stores are still in successor blocks,
so EDI restoration lands before the comparison. The direct-store control
already has `SETGE` instead of a terminal branch and restores EDI after its
result operations. Existing identity-checked captures show both placements.
This explains the mechanism without establishing the missing source shape.

Passive dependency and ready-list traces reproduce the same 53,351 bytes.
There is no direct or transitive `epop` → member-store dependency in the
final block: both depend independently on the final call and precede `jge`.
The test has priority `0x6000`; `epop EDI` and the store both have `0x4000`.
Their earlier sequence keys are 10 and 12, respectively, so the equal-
priority ready list keeps `epop` first. The scheduler chooses the test in
cycle 6, then `epop` and the store in cycle 7. This is an observed scheduling
tie, not a demonstrated alias barrier or proof of source-local impossibility.

Scheduling is followed by copy cleanup (`0x3bdf5`, `0x3c273`) and can therefore
precede removal of a real intermediate copy or unused save/restore pair.
The existing per-arm capture retains its tail through checkpoints `0x68718`,
`0x6872b`, `0x68768` and `0x68788`; final emission lowers EPOP/branch encodings
without swapping the store and restore. The first cleanup requires tuple
flag bit 4, produced by allocation-repair helper `0x3311e` and cleared by the
scheduler for multi-instruction issue groups. This is an identified producer,
not a complete inventory of that flag's writers. The current tail has flag 1.

A separate passive capture of the existing bool value-before-status model
reproduces 53,313 object bytes outside the timestamp. All 70 tuples survive
those late cleanup checkpoints; its ordinary CL-to-AL copies also have flag 1.
Retargeting the bool definition to AL before the intervening HRESULT store
would overwrite the EAX value the store still needs. The second cleanup's
intervening-use checks compare both reads and writes, including overlapping
register slices. A newly measured Win32 `BOOL` value-before-status control
scores 83.9474% and reproduces: four returns remain, but each final arm has
ECX constant state followed by XOR EAX / TEST ECX / SETNE AL normalization.
Neither the ordinary copies nor this wider local supplies a matching late
simplification; no datatype or helper change is adopted from this diagnostic.

Sharing the actual HRESULT write between query failure and fetch failure is
a distinct, semantically valid source control: successful query recording
still precedes allocation, allocation failure returns separately, and each
completed COM phase records its result once. This model reproduces 81.4035%
and three native returns. Its shared failure block keeps the status store;
the final success path keeps a separate store. Multiple incoming paths
prevent both the simple select conversion and the late prefix hoist, whose
`0x364e4` gate requires a singly referenced target. No earlier transformation
splits this block into retail's separate failure exits. The measured output
therefore supplies no new ordering improvement or helper to adopt.

A fresh scored `compile-m dxplay` capture of the adopted per-path source
reproduces the plain replay under the inert shim, then emits one lobby
assembly at 96.4912% across both phase values and all 64 declaration offsets.
The result has 134 state labels including the captured control and five
TU-wide callee-prefix rounds; TestLobbied itself has no inline callees, so
those prefix rounds add no distinct local boundary. Its source digest is
checked against the live TU. This rules out the modeled state axes for this
source, beyond merely observing deterministic repeated compiles. It does
not cover changed helper bodies, declaration semantics or unknown compiler
state, and it does not justify arbitrary header insertion.

Two scratch-only ordinary helper extractions test whether an inline boundary
changes that result: one takes `long& status, HRESULT result` and owns the
same failure-first per-arm recording/return; the other also owns the final
`GetConnectionSettings` call. Neither adds an `inline` keyword or a pragma.
VC6 auto-inlines both and emits the identical lobby section, including all
four calls and the restore/store reversal, at 96.4912%. All 86 TU scores
are identical; the baseline and both candidate objects reproduce.
Recording the status before the guard inside either helper instead restores
the direct-store `setge` body (88.4210%); those controls also reproduce.
For all four extractions, isolated IL captures reproduce the candidate lobby
bytes and pass plain-versus-inert-shim equality. Crossing phase 0/1 with the
single helper's compiled-prefix 0/1 state produces no change in any of the
16 replays at the captured declaration offset. Both per-arm models also
retain one identical assembly across the full phase 0/1 x declaration offsets
0..63 x helper compiled-prefix 0/1 product: 256 replays each, 512 total.
The captured candidates and inert-shim controls reproduce before each grid.
Thus the added helper parameters and bindings do not reveal a handle-state
interaction in these models. The common-recording models, which already
lose the native four-return shape, were checked only at their captured offset.
These are compiler-mechanism controls, not recovered helper definitions. The
native class method lists provide `getLastError` and the existing connection
wrappers, but no status recorder; the existing accessor controls also leave
this residual unchanged. Neither diagnostic helper is adopted. This bounded
result does not exclude a different, independently supported helper model.

Const or entry-scope result declarations, explicit `else`, assignment in the
guard, recording within comma returns, a shared query/fetch HRESULT and a
common bool result all reproduce 96.4912%. Success-first recording and three
nested positive-guard forms merge the early false exits and score 55.0%.
Conditional expressions with the status write in each comma arm also retain
96.4912%, whether returned directly or through a named bool; success-first
conditional recording again scores 55.0%.
Switch dispatch combined with per-arm recording does not close the gap:
the `SUCCEEDED` true case keeps four returns but adds `setge`/decrement
(90.1754%); its false case, `FAILED` true case and SDK severity-error case
merge to two returns (55.0%, 49.7368% and 48.6842%, respectively).
The failure-first model is
retained without added operations, helper bodies or lifetime barriers.

The DC-proven `IDirectPlayLobby2*` field is a distinct historical interface
hypothesis, not proof of Complete's declaration. Complete creates Lobby3A
and uses its `RegisterApplication`/`ConnectEx` slots. A controlled Lobby2A
field with casts only at those two newer calls reproduces every dxplay score
and the identical TestLobbied section at 96.4912%. The pinned SDK derives
Lobby2 and Lobby3 separately from Lobby1, so those casts are reinterpretations,
not static downcasts. Retain the simpler Lobby3A field; this declaration
alternative does not explain the residual.

Under that model, a `DPLCONNECTION*` buffer, a named `HGLOBAL` allocation
followed by `GlobalLock`, and their combination with `GHND` all retain
96.4912%. The SDK parameter is `LPVOID`; the structure pointer is compatible
with the returned data, not mandated by the declaration. `GlobalAllocPtr`
expands to the existing nested allocation/lock calls and adds no lifetime.
Retesting SDK predicates with the raw HRESULT preserved for the later store
retains four returns but introduces an EAX-to-ECX copy: `IS_ERROR` adds
mask/compare instructions (90.8772%), while `HRESULT_SEVERITY` adds
shift/mask/compare instructions (89.1228%). Neither changes the restore/store
order or provides a missing owner/helper model.
The archived [DirectX 6.1 DPChat `ConnectUsingLobby` sample](https://github.com/NickCis/directx-6-1-sdk-samples/blob/fcd9eac7bb7d85a331dabd4521d67891692b2255/dplay/src/dpchat/lobby.cpp)
contains the same size query, `GlobalAllocPtr(GHND, size)` allocation and
fetch sequence. Its shared failure label owns real COM releases and
`GlobalFreePtr`, and the function returns an HRESULT after establishing a
connection. Those operations are absent from retail TestLobbied; the sample
therefore supplies neither a missing cleanup lifetime nor proof of HoMM3's
return structure. Keep the SDK macro interpretation distinct from an original
source attribution.

A common Win32 `BOOL` result also fails: it scores 82.1930% and retains
int-to-bool conversion instructions in both final exits; the `bool` control
stays at 96.4912%.
Initializing a phase-local `BOOL` after the fetch and updating it in one arm
also leaves three returns and an ECX result followed by `setne`: a common
status write before the guard scores 87.8070%/81.7544% for true/false
defaults, versus 85.4386%/79.2105% when recorded after the guard. Giving the
failure arm its own immediate return folds both defaults back to the direct
store/`setge` body (88.4210%). These controls reproduce. The older entry-
default `BOOL` controls already had a bool function interface; interface
recovery is not a reason to repeat them.

Returning the validated buffer (`buf != 0`) from the success arm of the
per-path recording model reproduces the identical full-TU object at
96.4912%. The existing null guard lets VC6 reduce that result to true;
it does not alter the restore/store ordering.

Moving a common bool result's assignment before the status store in each
arm scores 90.9649%: it prevents store combination and retains CL-to-AL
copies in both exits. The status-before-value control remains 96.4912%.
Selecting the bool before one common status store folds back to `setge`
(87.7018% with explicit arms, 88.4210% with `SUCCEEDED`). Initializing that
bool immediately after the call and changing it in just one branch retains
the branch but only three returns: default true scores 92.3509%, default
false 82.8772%; both retain extra CL operations. These controlled full-TU
comparisons reproduce and supply no improvement to adopt.
Default-result forms with per-arm status recording also keep only three
returns. Initializing after the final call uses CL (true: 89.9825%, false:
83.7544%); initializing before it keeps BL across the call (true: 87.1930%,
false: 82.7895%). Neither removes the extra result operations.
Giving the failure arm its own immediate `return ok` restores 96.4912%
for both defaults at entry, before the final call and after it, without
changing the remaining instruction-order difference.

An exact native analogue, `deque<int>::iterator::operator++` at `0x449230`,
does emit compare/store/restore/branch. Its `_Next` store is part of the
precondition, and the taken arm performs real pointer updates. It therefore
does not present a constant-return diamond to the select pass and cannot
justify an extra operation or helper in `TestLobbied`.
Extending this comparison to exact functions larger than 500 bytes finds
two more compare/store/restore/branch sites: `get_protection_value` at
`0x43990f` stores state for the expanded duration calculation, and
`LoadSoundHeaders` at `0x598687` stores the opened campaign archive handle
before a branch that reads and allocates headers. Neither is a constant-bool
return diamond; neither supplies a missing lobby operation.
A wider scan of all 12,022 admitted retail function ranges, without a score
filter, finds 19 instances of the narrow compare/test, memory-destination
MOV, POP(s), conditional-branch sequence. All have scored owners, and
TestLobbied is the only non-exact owner. Five additional large-function
sites are EH-state stores: `InitMainClasses`, three `num_get::do_get`
instantiations and the town-screen constructor. Their branches retain real
construction/destruction work, not a constant-bool result selection. These
sites do not justify adding a cleanup lifetime to the lobby probe. The scan
is a bounded instruction-pattern search, not an exhaustive source-shape proof.

The recognizer also requires the condition producer to be the immediately
preceding tuple (`0x2eea9`). Computing a bool success/failure snapshot before
recording the HRESULT tests that gate without adding an operation. Both
spellings still reproduce 88.4210%. A passive trace reproduces all 53,351
object bytes: input IR preserves the predicate before the member store, but
normalization between checkpoints `0x683c5` and `0x683e6` removes the bool
temporary and places the HRESULT comparison after the store. The adjacency
gate then passes. Retail's `test; store; pop; jge` ordering alone therefore
does not recover that source ordering.

Internal passive captures locate that normalization in global propagation
`0x11703`, with full 53,351-byte identity preserved. Call `0x12347` to
`0x1117e` sinks the predicate's defining compare/select/assignment chain
across the independent member store to its use. Substitution at `0x12396`,
assignment removal at `0x1239d` and queued simplification then leave the
original HRESULT comparison. Admission at `0x12141` requires a single-use
state: a second qualifying use changes definition byte `+0x13` from `0x0a`
to `0x0b`. Type compatibility, control-region checks and actual intervening
operand dependencies also constrain movement; a memory write is not an
unconditional barrier.

Reusing the saved success predicate in the existing guard and success return
tests that gate without adding an operation. With one common status store,
both guard polarities score 87.7018% and retain `setge cl; mov al,cl` with
three returns. Returning it from the failure arm scores 84.9123% and adds
a second bool test/normalization. Combining predicate reuse with per-arm
status recording keeps four returns in the failure-first forms, but retains
`setge cl; test cl,cl`: success-value return scores 91.9123%, failure-value
return 91.9298%. Success-first recording merges the exits again (45.4386%,
two returns). All controls reproduce. Thus a second use changes early
propagation as predicted, but these ordinary forms do not remove the later
materialization or close the restore/store residual.
The same two-use model with a Win32 `BOOL` predicate is also worse. Common
status recording scores 79.3860% with three returns, retaining ECX clearing,
`setge cl`, an ECX test and `setne al`. Per-arm recording retains four
returns at 90.0000%, but still needs the ECX materialization/test before its
branch. Returning the predicate from either the success or failure arm gives
the same object within each recording model. All four source controls
reproduce; widening the saved predicate does not remove the residual.

Computing `SUCCEEDED` only in the success return after the failure guard
also fails to preserve a useful distinction. With one pre-guard status write,
local HRESULT, member HRESULT and named-bool returns all reproduce 88.4210%
and three returns. Per-arm writes with either raw or member status returns
normalize to the existing four-return 96.4912% body. Using the existing
inherited `getLastError()` accessor in that success return gives the same
88.4210%/96.4912% results. These controls cover a predicate computed inside
the surviving arm, separately from the earlier saved-bool reuse probes.

Combining the allocation and fetch guards with short-circuit expressions
recovers store-before-restore only by changing other retail structure.
`return buf && SUCCEEDED(m_hRes = fetch(...))` and the equivalent negated
failure expression score 87.0175%: both merge the allocation/fetch failure
returns, reverse the final branch and materialize an EAX-sized result.
Explicit positive/negative guards and a named success bool merge further to
two returns (58.5088%). A named failure bool returned negated keeps three
returns but adds normalization (75.0877%). A conditional-expression return
scores 77.5263% directly or 57.8070% through a named bool, retaining `setge`.
Combining all three checks also merges the exits (58.5088%). These full-TU
controls reproduce; none improves the retained four-return model.

The two result arms must each contain only one assignment or return, apart
from metadata. Indirect selected operands (kind 6) reject conversion; constant
1/0 operands pass. Different operand type words do not themselves reject it:
cold block `0x7fae5` coerces the second operand to the first operand's type.
These are measured compiler constraints, not grounds for adding qualifiers,
memory reads or extra side effects to the game source.

Full-TU, reproduced profile controls reject a size-mode explanation: `/O1`
and `/O2 /Os` lower this function to 66.2281% and lose 78 exact siblings;
`/O2 /Og-` lowers it to 25.8421% and loses all 85 exact siblings. A fully
nested positive-guard model with one bool result avoids select conversion,
but keeps that result in BL and emits one return, not four. Direct severity-
bit guards and dispatches also score below the signed-status baseline.
Returning the initialized bool on both early failures does not repair that
lifetime: assigning true on success retains BL and scores 80.3333%; direct
status assignment or a final failure guard still emits the baseline `setge`.
Restoring the independently proven bool interfaces and result locals across
the TU preserves its 85 exact functions without changing this residual.
A reproduced `/G3` control emits identical code and relocation identities
for the whole TU, retaining the same 88.4210% lobby score.
Repeating CPU-profile controls on the adopted per-arm model gives identical
objects with `/G4` and `/G5`. `/GB` also reproduces the identical full-TU
object: the pinned CL driver maps it to the same frontend/backend `-G5`
actions and `_M_IX86=500` definition as `/G5`. `/G6` lowers the lobby to
80.2632% and changes 74 previously exact sibling bodies; the scheduling
residual does not justify a profile change.

Alias-profile controls also fail to explain the residual. `/Oa` changes
receiver allocation and retains separate final restores (83.3333%);
`/Ow` retains the same 96.4912% lobby body and restore/store order. Both
controls reproduce and change other TU bodies; neither profile is adopted.

A reproduced VC5 SP3 C1XX/C2 control with the same VC6 headers also retains
`setge`, lowers the lobby score to 77.7193% and loses 59 exact siblings.
VC5 cannot parse the unused inline `TRuntimeError()` string temporary, so
this isolated comparison uses its declaration alone in both controls; the
VC6 control still reproduces all 86 live scores. Repeating this control on
the adopted per-arm model gives 83.8597% under VC5, against 96.4912% under
VC6, with 59 previously exact sibling scores lower. Both compilations
reproduce. VC5 retains four returns and hoists the common status store, but
saves EDI before the query and restores it separately on all four exits;
it does not reproduce retail's save around the fetch and restore before
its final branch. The isolated header workaround again leaves all 86 VC6
control scores unchanged. Neither source model supports a VC5 explanation.
The Collector's executable (SHA-256
`0da1c7772567f2ad4bf2314d07e8b617c40893c80601b39607cafdf025eb6247`)
contains the same 110 lobby bytes at the same RVA as pinned GOG Complete.
The later Buka build retains that body too, apart from its two IAT operands.
A reproduced SP5 control keeps all 86 comparison scores and emits the same
lobby section bytes/relocations as SP3; see the
[alternate-build comparison](../oracles/alternate-builds.md#buka-vc6-sp5).
The newer per-arm model was separately reproduced with the verified RTM
front/back ends and SP5: all 86 scores remain unchanged at the current
96.4912% lobby baseline. Its emitted lobby section is byte-identical across
the three compiler versions; RTM also reproduces the full normalized object.
The independently verified 1999 Windows demo also retains the desired
store-before-restore order, without an EBP frame. Our per-arm source under
`/Oy` has the same lobby section with SP3 and full RTM, and still reverses
that pair. Linux stubs the higher-level launch test instead of supplying
this Windows body. See the [alternate-build evidence](../oracles/alternate-builds.md#windows-roe-demo-1999).

Query/fetch-loop controls are also distinct from retail. A counter loop
that returns inside its second iteration retains one virtual-call site
(19.4211%). Letting the fixed two-iteration loop finish before checking the
fetch status does not enable unrolling: both common-status (11.5263%) and
per-arm final-status (12.1228%) forms retain one virtual-call site, a phase
counter/back edge and only two returns. Both reproduce and preserve the
required query-status write before allocation, so the failure is measured
codegen rather than a missing protocol operation. Pointer-phase loops emit
two sites but only two returns (44.7368%/57.8070%).
A bounded static audit identifies one relevant counted-loop prerequisite:
`0x434e1` collects source blocks with successors outside the loop into
`loop+0x20`; `0x45514` requires exactly one such block, the latch, before
recovering a count into `loop+0x28`. The early-return models violate that
source CFG prerequisite. Two follow-up single-exit models retain a success
flag and skip subsequent protocol work after failure. They preserve the
calls/status-write paths, but still do not unroll: common recording scores
26.4737%, per-arm recording 23.0000%, both with one virtual-call site, a
counter/back edge, BL result state and one return. Thus removing the early
exits is insufficient; this is not a claim that the inspected count gate is
the complete unroller policy or that calls categorically forbid unrolling.
All four post-loop controls reproduce. Exhaustive
success/failure/severity switches without a fallback do not improve the
baseline either.
The SDK `IS_ERROR` macro uses unsigned shift-by-31 rather than
`HRESULT_SEVERITY`'s signed shift and mask. Both guard polarities reproduce
82.0175%: VC6 emits high-bit `and`/`cmp` followed by `setne`, not four exits.
Clearing `buf` on failed fetch and then returning `buf != 0` retains `jge`,
but also keeps the pointer in EDI and emits a final `test`/`setne` (75.0%).
Selecting `buf` or null with a conditional expression instead emits
`setl`/masking and pointer normalization (64.2982%). Both controls reproduce;
neither recovers the separate constant-return epilogues.

A single-pass `do/while(false)` with failure breaks tests a different shared-
exit model without repeating any operation. With an entry default true,
direct/per-arm recording scores 44.0175%/39.0175% and retains two returns;
default false scores 32.9474%/36.4561% and retains one. All keep BL alive
across calls. The false/per-arm form does recover `test; store; pop edi`,
but adds result operations and merges exits. This demonstrates another
restore-region outcome, not evidence for adding an otherwise unnecessary
one-shot scope around the final fetch.

The recognizer's protected-branch flag (+9 bit 8) is not an ordinary-loop
lever. Separate passive probes reproduce all 4,153 object bytes: `0x187`
appears in C++ catch transfer, `0x188/189` in finally transfer/continuation,
`0x18b` in EH scope lowering and `0x18c` with nonreturning calls; `0x18a`
remains unidentified. The tested ordinary if/switch/while constructs emit
none of this family. No such exception or nonreturning operation is evidenced
in TestLobbied. The x86 opcode-name table at `0xa5a88` ends at `_last`
(`0x144`); reading past it does not recover names for these generic opcodes.

### D14. Word/byte extraction spellings (four measured forms)
`textntry.cpp:87-97`: `(code & 0xFF00) >> 8` emits the byte-register extract
`xor edx,edx; mov dl,ch` with NO re-widening; byte-narrowed spellings land
the same extract but pay a redundant `and edx,0xff` for the switch's
byte→int promotion (97.5%); `code >> 8` loses the `ch` extract for
`sar ecx,8; and ecx,0xff`; `(code & 0xFFFF) >> 8` for `and/shr`. Also
`inputmgr:24-25`: the Win32 HIWORD spelling keeps retail's full-width
load/shift/mask instead of folding to a byte load.
- status: explained-lever
- probe: `d14_byte_extract_switch.cpp` (PASS — mask-then-shift: `mov al,ch`
  with no `and eax,255`; `(unsigned char)((unsigned short)code >> 8)`: same
  extract + the redundant `and eax,255`. Note the bare `>> 8` distinction
  needed the switch context — with an explicit `& 0xFF` mask both spellings
  converge to the `ch` extract, measured during reduction)

### D15. Local placement forces coalescing decisions
`textntry.cpp:80-85`: the `int code` copy INSIDE the block forces codeX into
a register while leaving `msg` live in edx for the else arm's memory read;
hoisting it above the `if` coalesces msg and codeX into one register and
costs four instructions. `findpath::Clear` 95.85 → 96.88: the destination
must be an assigned pointer local, not the two-return accessor call.
`TRmgMapPosition::operator+(TPoint)` has a by-value operand: in CreateRiver,
this keeps the current x coordinate in EBX for the first neighbour and
restores the jump over the backedge reloads. The relaxation register flow
then agrees too. CreateRiver rises 81.2445 → 84.0026 and ConnectZones rises
93.3833 → 93.6151 with no collateral drops. The const-reference operand is
the negative control. Separating phase-local indices or moving persistent
position declarations before the vectors/reset is byte-flat; declaration
order does not explain this instance.
- status: explained-lever
- probe: none (needs the surrounding two-arm consumer shape; not yet reduced)

### D15b. One function-scope local against a local per block (2026-12-06)
A local declared once at function scope and assigned in several sibling
blocks is not the same input as one local declared in each block, although
every use is identical. Each block-scoped declaration is a symbol of its
own; the count and order of those symbols reach three decisions that read
as register allocation or "compiler state":
- **Commuted operands.** `(z * height + y) * width + x` in a cell lookup
  multiplies `mov eax,[height]; imul eax,[z]` or `mov eax,[z]; imul
  eax,[height]` depending on it. `repairWaterZoneBorders` (third scan,
  game), `markZoneBoundaryObstacles` (third scan, h3maped) and
  `populateWaterZoneIslands` (candidate scan, both images) each declared a
  `TRmgMapItem* item` per scan; one `item` for the function gives retail's
  order in both images. The first had been recorded as the C2 phase flag.
- **Folded base against formed address.** A single-use lookup read in place
  indexes off a loaded base (`mov eax,[eax+edi+0x24]`); the same read
  through the function's shared pointer adds the base first (`add
  eax,[esi+0x14]; mov eax,[eax+0x24]`) and frees the register for a loop
  value. A block-scoped named pointer does NOT do this (byte-equal to the
  in-place read): `markRiverCoastTarget` 95.67 -> 100 (game), 97.40 -> 100
  (h3maped).
- **Frame slots.** With block-scoped loop locals the /O1 copy of
  `propagateZoneDistances` put the pushed zero's temporary in the
  connection offset's slot; with function-scope locals it has retail's own
  home (h3maped 99.76 -> 100, the /O2 copy byte-equal). `joinExtraZones`
  (h3maped) gains retail's separate `index + 1` home the same way, and
  `buildRoadCostMap` takes retail's slots in both images only with the
  monolith arms' and the relaxation's locals shared.
A single-site accessor/field toggle elsewhere in the function can flip the
same commutation (any `getY()` on the outer position did in
`repairWaterZoneBorders`); that is the same symbol-count effect, not
evidence for the accessor. Try the shared local first: it explains every
case above with one source fact and keeps both images exact.
- status: explained (source structure); mechanism inside C2 not traced
- probe: none (needs the TU's lookup helpers); measured with one-variant
  compiles of `rmg` in both images

### D16. Intrinsics
`soundmgr::StartMP3`: both name compares are VC6's INLINE strcmp intrinsic
(two-bytes-per-iteration loop closing `sbb eax,eax; sbb eax,-1`), written as
plain `strcmp` calls. `font.cpp:329` 91.7: retail materialises a fresh
`xor edi,edi` for `count = 0` where ours reuses the strlen intrinsic's zero
in EAX, cascading into a boxWidth reload per iteration. `/Op` disables the FP
intrinsics (`sqrt` → CRT call) — see 0.4.
- status: explained (intrinsic surface); the reuse-vs-fresh zero is B8-adjacent OPEN
- probe: `d16_strcmp_intrinsic.cpp` (PASS — the intrinsic loop with byte
  loads, `add eax,2` stride and the `sbb eax,eax / sbb eax,-1` tail; no
  `call strcmp`. Compiled under the full game profile including /Op,
  corroborating that /Op leaves string intrinsics on)

### D15c. Two source shapes read off one instruction (2026-12-06)
Found with stand-alone VC6 compiles of a few lines (`/O1 /Ob2`), then
confirmed in the unit:
- **A 16-bit AND means the value was masked in place.** `*p &= 0xfbdf;`
  followed by an expression reading `*p` back loads `mov dx,[eax]; and
  dx,si` and drops the dead store; a separately masked `unsigned short`
  local (`= *p & m`, `&=`, a ushort cast or mask) ANDs `edx,esi`, because
  the assignment conversion does not narrow the AND. tintRect 99.88 -> 100.
- **A materialised address after a call means the reference was bound
  after it.** An inline helper taking `int&` binds its argument at the
  call, before any call inside the helper, and VC6 folds `&member` into
  `[esi+off]`. Bound after the call (the version test in the caller, the
  remap helper inside it) the address is formed in EAX after the value
  load (`mov ecx,[esi+off]; lea eax,[esi+off]`) and the stores go through
  `[eax]`. TIdentifiedHeroPropsGeneralPage::OnOK 98.19 -> 99.58.
- status: explained (source structure)

### D25. Zero-fill LOOP against `memset` — a distinguishable idiom
VC6 recognises a constant-count zero fill written as a counted loop and lowers
it to the same code a `memset` of that size lowers to, but **the two set up
their registers in a different order**, so the bytes tell them apart:

| source form | small count (unrolled) | large count (`rep stosd`) |
|---|---|---|
| `memset(dest, 0, n)` | `lea ecx,[esi+off]` base pointer, stores off ECX, one shared zero | `mov ecx,n` / `xor eax,eax` / `lea edi,[esi+off]` |
| `for (i = a; i < b; i++) dest[i] = 0;` | direct `mov [esi+off],reg` stores, **its own zero register per loop** | `lea edi,[esi+off]` / `mov ecx,n` / `xor eax,eax` |

The memset form computes its destination as a call argument, so the address
lands in a register (ECX) and the displacements ride off it; two adjacent
memsets then share one zero. The loop form has no argument to evaluate: the
destination is folded into each store's displacement, and each loop
materialises its own zero — an `xor eax,eax` / `xor ecx,ecx` pair for two
adjacent loops is therefore positive evidence for two loops, not two memsets.
A nested loop over a 2-D array collapses to the same single fill as a flat one.

The idiom is NOT limited to dword arrays: a constant-count loop over a `char`
or `unsigned char` array also becomes `rep stosd` plus the `stosw`/`stosb`
tail, i.e. byte-identical to what `memset` of that size emits - again only the
EDI/ECX setup order separates them. A non-zero constant fill works the same way
(`m_heroAvailability[i] = -1` gives `rep stosd` with EAX = -1). When the fill
VALUE is not a literal (`m_heroPoolMap[i] = allPlayers`), the order reverts to
ECX-first, so the order test only decides zero and literal fills.

Closed `advManager::advManager` (90.30 -> 100.0000, 2026-09-20): five fills
were written as `memset`; river/road were unrolled loops and flag/boat-flag/
looped-sample were `rep stosd` loops. `cursorIcons` stayed a real `memset` —
its `lea edi` is hoisted ahead of the following boat loop, which the loop form
does not reproduce. So the two forms coexist in one function and each fill has
to be read on its own bytes.
- status: explained, byte-proven on advmgr
- probe: none yet (advmgr ctor is the in-tree case)

The zero store need not have a loop of its own (2026-12-14, lane P4). In
`getRandomMapName` SoD 3.1 /Od (0x67e7e0) zeroes `times[i]` inside the loop
that also `sprintf`s each slot name; VC6 /O2 splits the store out and emits
`mov ecx,0xf` / `xor eax,eax` / `lea edi,[ebp-0x44]` / `rep stosd` ahead of
the `sprintf` loop - the memset register order of the table above - and the
Complete body (0x5879a0) is exact from that source. So the setup order does
not separate a `memset` from a zero store that shares its loop with a call.

### D26. An object copied from a temporary keeps its zero out of the zero register
`TEditArtifactDlg::_isAllowed` (h3maped 0x40d9ae, 2026-12-06): an iterator
constructed in place at position 0 (`It current(bits, 0);`) lets VC6 park
zero in a callee-saved register for the whole function. The earlier null
test of a placement new, the EH state store and a `false` all use it
(`xor ebx,ebx` / `cmp edx,ebx` / `mov [ebp-4],ebx`) and the position lives
in the same register, so the next pseudo (a count) takes EDI. Retail has
`test edx,edx`, `and [ebp-4],0`, `xor edi,edi` for the position and the
count in EBX. Copy-initialising the same object from a temporary
(`It current = It(bits, 0);`, or a value returned by a begin helper) gives
retail: the position arrives as a copied value, not as the literal, and no
zero register is formed. A `size_t first = 0;` passed to the constructor,
or the two iterators declared in the other order, do not.
- status: explained-lever (95.43 -> 100 with the site count of
  [inliner.md](inliner.md#a-reverted-helper-counts-the-callers-top-level-sites-2026-12-06))
- probe: none

### D27. A store through a base taken before a call: the base's spelling orders base and index
`TGameMapHeader::TGameMapHeader(TRawIStream&, int)` (h3maped 0x43b0ff,
2026-12-06). `v[i].m_x = f();` with a vector `v` loads `v.begin()` after
the call. To load it before the call and add the index after it (retail's
`mov eax,[esi+0x44] / mov [ebp-0x34],eax / call / mov edx,[ebp-0x34] /
mov ecx,[ebp-0x24] / mov [edx+ecx],eax`) the base needs a local:
- `T* p = &v[0]; p[i].m_x = f();` (also `&v.front()`): `mov [edx+ecx],eax`,
  base first (retail).
- `vector<T>::iterator it = v.begin(); it[i].m_x = f();` (also `&*v.begin()`,
  `*(it + i)`, `(i + it)->`, a `const` iterator, the declaration ahead of
  the loop): the same instructions with `mov [ecx+edx],eax`, index first.
- `T& r = v[i]; r.m_x = f();` forms the whole address before the call.
`TGameMap::_TImpl::save` (0x423b20) shows the opposite residue at three
`vector[i]` sites (retail index first, ours base first) that no spelling of
the index expression changed: there the order is not the base's spelling.
- status: measured (which spelling the original had is unknown)
- probe: none

### D28. A byte global defined in the TU widens through a dword load
`advmgr` UpdateRadar (2026-12-06): `int playerBit = giCurWatchPlayerBit;`
for an `unsigned char` global DEFINED in the compiling TU emits
`mov ecx,dword [g]; and ecx,0xff` (VC6 knows the object's 4-byte placement);
with only the `extern` declaration in view it emits retail's
`xor ebx,ebx; mov bl,byte [g]`. Moving the definition to game.cpp beside
giCurPlayerBit took UpdateRadar 97.62 -> 99.62 and left advmgr's other
readers exact. Retail's .bss interleaves game, advmgr, philai and profile
globals around it (communal allocation), so the address does not name the
owner; the widening form does. Check the defining TU when a byte or word
global is widened with a dword load and a mask that retail does not have
(compare C12's word ANDs, which follow the same placement knowledge).
- status: observed, one function
- probe: none

### D29. Two bit-field inserts into one unit: merged masks against the xor form (2026-12-11, lane FD)
`type_point(short, short, short)` stores `x:10` in its first word and
`y:10`, `z:4` in the second. Expanded with loaded arguments
(`hero::get_location`), the usual code inserts y in the xor form and then
clears z: `xor dx,[w1]; and edx,0x3ff; xor edx,w1; and dh,0xc3; or edx,z`
(the retained `type_obscuring_object::get_location`, 0x42ec70). The other
form merges the masks: `and w1,0xffffc000; and y,0x3ff; xor; or`.

**The rule.** After the y store is forwarded into the z insert the value is
an n-ary XOR of three AND terms: `w & 0xc3ff`, `w & 0x3ff` and
`y & 0x3ff`. `rankAndSortOperands` (`0xcee1`) sorts them, larger rank
first, and the combiner `0xe268` folds the two `w` terms into
`w & 0xc000` only when `w & 0x3ff` stands ahead of the y term (it compares
unwrapped operands with `0xf6f4` at `0xe2ff`; after a failed first pair it
regroups the first 0x3ff term under the 0xc3ff mask). So the form is one
rank comparison ([regalloc.md](regalloc.md), `computeOperandRank`):

* the y term's cost byte is 3 when the address of the loaded field is
  value-numbered for this use alone (the operand keeps its definition), and
  then it always leads: xor form. It is 2 when the same `base + offset` is
  requested again anywhere in the function (a later or earlier access of any
  type to that location shares the value symbol), which ties it with the
  `w` terms;
* on a tie the 16-bit hashes decide. The y term's is
  `((address key & 3) << 14) + 0x832`, the `w & 0x3ff` term's
  `rotl16(field key, 5) + 0x82b`. The address key is the function's running
  value-number count (one more value-numbered expression before the site
  moves it by one). The field key belongs to the temporary's field symbol,
  and a new field symbol takes the key of the most recently released
  kind-4/5 symbol record: `0x3b10` pushes released records on the LIFO list
  `0x9bc84` with their keys, `0x1da6` pops it before taking a fresh one. At
  the start of optimization that list holds the inliner's parameter and
  local temporaries, the last expansion's on top.

So a site's form can turn on things its own code does not show: a later
access to the y argument's location makes the tie, any value-numbered
expression ahead of the site moves the address key, and the temporaries of
unrelated inline expansions supply the field key.

**`advManager::DoAdvCommand` (99.26 -> 100).** Its first `get_location`
merged where retail does not. The tie was there (the arrival test reads
`curr->mapY` again) and the field symbol's key was 0x480, a parameter
temporary of the shipyard arm's `CompleteDraw(bool)` expansion: hash 0x982b
above the y term's 0x8832. `HideRoute`, expanded twice earlier in the
function, carried a `heroId` local and a `GetCurrHeroId()` call that neither
its /Od SoD 3.1 body nor Dreamcast's line and scope records have. Without
them the inliner allocates two records fewer before the shipyard arm, the
key is 0x3fe (0x87eb, below 0x8832) and the site is retail's; `get_target`'s
site (key 0x3fd, 0x87cb above its 0x4832) keeps its merge. `HideRoute`'s old
shape had been fitted to `ShowRoute`'s inline budget; that budget is met by
Dreamcast's unbraced final `else` and the loop index declared ahead of its
`for` (a for-init declaration costs three tuples more, a discarded load of
the variable, for the same /Od code).

Traces (inline-trace shim, passive): `HOMM3_VC6_TREE_TRACE` logs every
operand pair `0xe268` asks about with the whole node and the answer;
`HOMM3_VC6_SYM_TRACE` logs every release, reuse and fresh allocation of a
kind-4/5 symbol record with its key and caller; `HOMM3_VC6_RANK_TRACE`
gives the ranks. An operand-order residue between two terms of equal cost
is a key question: list the inline sites with the fresh-record count
before each, and make every expanded callee /Od-equal first.
- status: explained (source: the expanded callee's SoD/Dreamcast shape)
- probe: none

### D17. STL/library shape as codegen
`get_total()` is VC6's own `_First == 0 ? 0 : _Last - _First` (the null arm
explains the shared `test ecx,ecx`); `monsters.size()` via begin()/end()
fixes two functions and costs six others the `_M_start` CSE (measured twice);
`ai_combat 0x4276c0` is the pinned `<vector>` copy ctor instruction for
instruction; the vector-head byte proof (one byte at +0 = Dinkumware's empty
allocator subobject + three zero dwords → `std::vector<T*>` is 16 bytes);
`armygrp`'s local-static guard bit `0x69385c` + atexit thunk `0x44a4c0` =
VC6's function-local-static idiom; `std::max` written out locally because
VC6's `<algorithm>` does not export `max`.
- status: explained (library identity facts)
- probe: none (needs the Dinkumware headers + retail context; the ternary
  core of `get_total` is probed as D8)

### D18. Dead code retail keeps (transcribe faithfully)
Discarded `GetSpeed()` calls, unused params, dead sprintf args; `ai_tactical:2104`
dead `dec eax`/`inc eax` pair around the loop-entry test; `get_legion_bonus`
dead `xor eax,eax`; `get_total_value` dead 20-B `caster` record;
`set_melee_enemies` loop body loop-INVARIANT in retail (esi never advanced).
- status: transcription doctrine
- probe: none (source-transcription facts, not compiler predictions)

### D19. The uninitialized-slot artifact wall — `misc::TPickANumber`, 72.18%
Retail reads MEMORY (`mov dl,[ebp+0xb]`) while eax already holds `lowBound`;
no well-defined expression can emit that — the byte is the reused upper byte
of the low-param slot, almost certainly an uninitialized bool local shipped
as-is. 5 spellings × 3 slots measured; the literal byte-alias spelling scores
WORSE (72.13) and is rejected on evidence grounds. Flow agrees 4/4.
- status: OPEN — the classic uninit-artifact wall
- probe: none (depends on retail's uninitialized stack garbage; by nature not reproducible)

### D20. EH representation as a residual class (partly a comparison artifact)
`font::~font` 96.6, `button` 88.4, `mousemgr` 99.31, `armygrp` 98.40 (EH
state/addend spellings); `executive::CallManager`: the three try/catch scopes
reproduce the 11-block body closely but VC6 emits the funclets in the base
COFF section — objdiff charges them to the symbol (58.29) vs the EH-free body
kept at 68.37. Corpus fact: 5,125 tiny entries from RVA 0x227240 are VC6
parent-EBP cleanup/dtor funclets (2,621 dtor tail jumps, 2,327 cleanup calls,
80 two-object, 61 vector, 36 guarded).
- evidence: `src/Game/exec.cpp:183-195`; `scripts/homm3/build/normalize_objs.py`;
  `scripts/homm3/build/test_eh_handler_normalization.py`; attempt-1
  `docs/compiler-toolchain.md:116-123`
- status: representation subcase CLOSED 2026-08-28; source/topology cases remain
- probe: the paired normalizer admits only the exact VC6 EH prologue, an
  associative `.text$x`, its final ten-byte handler thunk, and a retail unwind
  owner whose addend equals the measured final-funclet size. It preserves the
  resolved target. The corpus admitted 551 equivalent relocations and left 18
  different cleanup sizes visible; four hermetic controls cover the positive
  form, wrong retail size, malformed thunk, and missing funclet.

### D21. Relocation/decode representation (excluded from the codegen model)
`mousemgr` 94.17 (interleaved POINT +4 reloc vs base+displacement); `recruit`
99.5 (local-label table addends + a boundary decode artifact);
`inputmgr::KeyToASCII` EXACT after the paired-padding correction (two
alignment NOPs); `armygrp::GetMorale` (`ArmyGrpFn_0044A460+0x60` vs `_$E20`
at addend zero — no source statement differs); `hero.cpp:1220` (flat carve
name).
- evidence: `scripts/homm3/build/normalize_objs.py` and
  `scripts/homm3/build/test_equivalent_relocation_normalization.py`
- status: two resolved-address subcases CLOSED 2026-08-28; other decode/name
  classes remain excluded from the codegen model, not waived
- probe: the paired normalizer removes a stripped-target DIR32 only when the
  candidate has no relocation of any type at the same function-relative site
  and its literal equals the generated retail symbol RVA plus addend. It
  rewrites aggregate+addend versus synthesized field-symbol+addend only after
  either a reviewed exact relocation alias proves the candidate aggregate's
  retail base or one unambiguous equal-addend data anchor does, and both forms
  resolve identically. Generated `data_`/`bss_` owner spellings are accepted
  only when their encoded RVA is already in that authority; duplicate COFF
  indices of one name are harmless, while two names at one base fail closed.
  The reviewed `AI_enter_town` sites at retail RVAs `0x12555d` and `0x125698`
  resolve `bitNumber+0x128/+0x160`, removing B18/B33 representation noise.
  Hermetic controls keep wrong literals, candidate relocation sites, missing
  or ambiguous anchors, unknown generated names, and different field addresses
  visible.

### D23. The loop-counter signedness sweep (polish 31, 2026-09-06)
Flipping a zero-initialised `for` counter between `int` and `unsigned int` is
a per-site source lever worth up to 1.5 points, and it is CHEAP TO SWEEP: one
compile per candidate, no semantics change while the bound is a non-negative
count.  The mechanism is the one D-catalog already records from the other
side - the compare's signedness survives VC6's strength reduction of an index
walk into pointer form, and it decides `jl` against `jb`, which register the
induction lands in, and whether the bound is re-read.  Swept over all 498
`for (<type> x = 0; ...)` sites inside sub-100 rows (`build/p31-loop.py`):
29 sites beat their row's banked MAX, and a greedy second round over the
winners' own rows compounds several of them.

| row | lines flipped | before -> after |
| --- | --- | --- |
| `TCampaignBrief::TCampaignBrief` | 4 of 9 | 89.0593 -> **91.1880** |
| `TThievesGuildWindow::SetupThievesGuild` | 3 of 6 | 94.0399 -> **95.5153** |
| `combatManager::CastSpell` | 2 of 27 | 92.7816 -> **93.3658** (63 B) |
| `TSingleSelectionWindow::MakeHeroFilter` | 1 | 87.5476 -> 88.9857 |
| `THillFortWindow::Recalculate` | 1 of 4 | 84.0331 -> 84.6405 |
| `type_AI_player::can_trade_resources` | 1 | 84.4350 -> 85.0282 |
| `game::ValidateVictoryLossConditions` | 1 | 89.6148 -> 90.0315 |
| `SCampaign::PruneCrossoverHeroes` | 1 | 12.3264 -> 13.1269 |
| `game::LoadMap` | 1 of 9 | 76.5443 -> 76.7482 |
| `CObjectType::CObjectType` | 1 (unsigned -> int) | 62.0970 -> 62.3455 |
| `type_skill_quest::DoProposalDialog` | 1 | 80.8108 -> 81.0631 |
| `HighScoreWindowHandler` | 1 | 78.3889 -> 78.5926 |
| `GiveBlackBoxReward` | 1 | 79.6642 -> 79.8259 |
| `initialize_creature_bank_traits` | 1 | 89.4313 -> 89.4550 |
| `TTradeResourceWindow::Update` | 1 | 86.8746 -> 86.8941 |

Two bounds, as everywhere in this family:
* **The sign is per site, and the sites are NOT independent.** CastSpell has
  27 candidates and six of them beat MAX alone; only two of the six survive
  the greedy round (93.2531 at line 1081, then +0.08 at 1427, and every other
  addition falls back).  TCampaignBrief needed FOUR together (90.06 / 90.14 /
  90.98 / 91.19 as they accumulate) - the single-site measurement understates
  it by two points.
* **It runs in both directions.** `CObjectType`'s win is `unsigned y` -> `int
  y`, and `game::LoadMap` has one candidate of each sign that reach the same
  76.7482, so read the compare, do not assume a preferred type.

### D24. `i < N` against `i != N` — REAL, AND BLOCKED BY THE CLEANLINESS FLOOR
The companion to D23 and the same shape of lever: for a zero-based counter
that only increments, `i != N` and `i < N` are semantically identical while N
is a non-negative count, but they are not the same object - `!=` gives `jne`
on the back edge where `<` gives `jb`/`jl`, and that changes what the
allocator does with the induction and the bound.  Swept over all 435
single-line `for (T i = 0; i < N; ++i)` sites inside sub-100 rows whose body
never assigns the counter (`build/p31-ne.py`).  Seven of 435 beat their row's
banked MAX; none compounds (the greedy second round adds nothing anywhere).

| row | before -> after | shippable? |
| --- | --- | --- |
| `game::CreateTownHeroes` | 98.6076 -> 99.6203 | NO |
| `type_AI_player::purchase_building` | 97.4212 -> 97.8283 | NO |
| `advManager::monsters_give_reward` | 88.6140 -> 89.0965 | NO |
| `type_skill_quest::DoProgressDialog` | 75.8427 -> 76.5169 | NO |
| `match_puzzle` | 92.4089 -> 92.4725 | NO |
| `TSingleSelectionWindow::DrawHeroAdvancedOption` | 91.2854 -> **91.4350** | yes |

**Only the last one is admissible.** `i != <integer literal>` is an UNNAMED
DOMAIN COMPARE, and that cleanliness floor is a fatal gate at zero: shipping
the five literal-bound flips takes it 0 -> 5 and `homm3 build` exits 1.  The
sixth compares against a named parameter (`i != playerPos`) and is clean.
So the lever is only reachable where the loop bound already has a name -
which is a small minority of the corpus - and the five numbers above are
banked MAXes that NO admissible spelling reaches.  A later lane that sees
those rows sitting under their MAX should read this entry, not re-derive it:
the only way to collect them is to give each bound a named constant first,
and that is a header change to be priced on its own.

### D22. Excluded classes (never claim / never model as code)
cinit-pattern rows (guard byte `0x6abaa0` / atexit / ~95 B ten-iteration
initializers), STL COMDAT tails, compiler-generated scalar-deleting dtors
`??_G` (claimed via `VA_COMPGEN`).
- evidence: SKILL.md:36-45
- status: doctrine — probe: none

---

## E. VC-family cross-checks from homm2 (MSVC 4.2) — separate rule set

Negative/positive controls only; none of these bind the SP3 model directly,
so none carry probes (the pinned toolchain is not MSVC 4.2).

- **E1.** `/Od` frame offsets are a hash of each local's NAME (16-bucket
  per-scope table), NOT declaration order or type — fully reverse-engineered
  (`homm2/core/od_slots.py`, `docs/od-stack-layout.md`). Renaming `pos` → `p`
  changed 28 bytes with size and 13 relocs fixed. *Contrast VC6 /O2: B5
  live-range doubles, B6 declaration-order ints.*
  **VC6 SP3, measured 2026-12-09** (`homm3.analysis.od_slots`, its tests are
  the probes): `/Od`, `/Od /Zi` and `/Od /Z7` follow this bucket rule
  (nine ints `first p r l replay x t zebra alpha` land as `p alpha r zebra
  first t x l replay`; nested blocks after their scope, `this` last);
  **`/Od /ZI` does not**: edit and continue lays the frame out in
  declaration order, `this` first, a nested block's locals in place. The
  unoptimized Chinese SoD 3.1 game is `/ZI`, so its frames give declaration
  order and no names (`homm3 odbuild frames`: of the functions byte-equal
  to ours compiled `/Od /ZI`, frame offsets included, 212 of 246 with two
  or more locals in their first scope would stand in another order under
  the bucket rule).
- **E2.** `/Ob1` fingerprint: `jmp $+0` clusters = per-call-site continuation
  jumps of inlined accessors; the accessor's RETURN SHAPE controls the
  addressing mode (row-pointer defers `[x]` with scale; cell-pointer resolves
  early, no scale).
- **E3.** `/G5`: unsigned 16→32 via `AND`, never `MOVZX`; `/QIfdiv` wraps
  every float divide.
- **E4.** Relocation *occurrences* are a codegen output, not a
  source-reference count: `Misc::CycleColors` 95.33 → 99.83, relocs 70/71 →
  71/71, by moving the DEFAULT restore into the DEFAULT arm. Open contrasts:
  `BlitBitmapToScreen`, `FlipIconToBitmapColorTable`, `IconToBitmapYModify`.
- **E5.** Short-local coordinate truncation (`/O2`): a `short` LOCAL
  reproduces `(short)op + op` narrowing; an inline cast forces an int sum.
  `widget::Dim` 38% → 100%.
- **E6.** A signed value cast prevents `/Od` memory-RMW folding:
  `ApplyBattleWinTemps` 69.397% → exact via `static_cast<i32>` in twelve
  clears; a 120-state census isolated the cast as the transition.
- **E7.** Array-decayed-to-pointer: CodeView `PA..` with SIZE > 4 is really
  `T[]`; the array declaration gives direct `mov [g+eax*4],edx`, byte-exact.
- **E8.** Branch-layout polarity: write the fall-through path first; the
  decompiler's inverted polarity was the 22% → 96% fix on resource getters.
- **E9.** `/Od` commutative-operand parity is TU-global; the commuted
  subscript `i[(T*)p]` is the local escape hatch; `OD_STEER` retired as
  persistent steering debt.
- **E10.** Selection-order doctrine: semantics → CFG → topology → relocations
  → size/bytes → fuzzy last; the objectives are independent.
- **E11.** Negative results are orbit-local — two arms compiling identically
  prove only that the tested state erased the distinction. (Applied to THIS
  corpus's probe reductions: B6, B14, B15, D11 record their failed
  standalone reductions under exactly this rule.)

---

## F. Open items the SKILL still lists as residual classes (model targets)

1. **Merged-return / stale-CL-generation** (`path.obj`, `kbwin::AppWndProc`) —
   retail's tail-merge differs from our SP3 CL in BOTH directions; suspected
   earlier-generation objects. Corroborated by the Rich header: 26 C++
   objects at build 8168 vs 145 at 8447 (0.9). OPEN — needs a
   compiler-generation probe (the RTM C2 12.00.8168, Track R, is admitted for
   this). The *source-shape* half is closed as D4 (probed).
2. **Register-homing family** (`smackmgr` VideoDrawRects, `widget`
   send_message/enable) — retail memory-homes a value our CL promotes (or
   vice versa); order sweeps plateau. → §B2/B3 (unprobeable standalone).
3. **EH-bearing functions** — direct-handler versus last-funclet+size
   representation is closed; genuine state, scope, and funclet-topology
   differences remain source work. → D20.
4. **Include-set sensitivity** — → C1 (image-level by definition).
5. **STLport surface — CLOSED** 2026-08-07 (retail links Dinkumware); bodies
   parked on the old premise are reachable.

Standing doctrine that constrains any model: **document, don't grind past 3-4
real hypotheses**; and after any size-changing edit to a callee, check its
CALLERS' scores, not just its own (SKILL.md:98-100) — the corpus's own
statement that the inliner makes per-function scoring non-compositional
(probed as the a06 expansion-count observable).

---

## Probe corpus index

23 probes, all PASS (2026-08-09, 65 checks). `oracle all --all` is the gate.

| Probe | IDs | Core observable |
|---|---|---|
| `a01_single_site_extern.cpp` | A1 A2 (0.1) | single-site extern inlined, no call; out-of-line copy kept |
| `a02_static_single_site.cpp` | A3 A4 | static single-site body vanishes entirely |
| `a03_deferred_emission.cpp` | A14 | kept body of an inlined static deferred to end of TU |
| `a04_auto_inline_off.cpp` | A11 A12 (instrument) | `auto_inline(off)` restores the call, sibling still inlines |
| `a05_inline_depth_scope.cpp` | A13 | positional `inline_depth(0)` vs (255) in one TU |
| `a06_inline_cost_calibration.cpp` | A6 A7 A9 | source-side cost accounting; sequential budget exhaustion; folded-const negative control (EXPECT-SAME) |
| `b08_zero_cse.cpp` | B8 | one xor'd zero CSE'd across mixed-width stores + memory compares |
| `b09_minus1_signedness.cpp` | B9 | signed chars share `or eax,-1`; unsigned split `mov al,255` |
| `b21_minmax_ref_home.cpp` | B21 | const-ref min homes operands, selects an address, derefs |
| `b22_store_invalidation.cpp` | B22 | any intervening store kills pointer-load CSE; clean CSE without |
| `c04_chained_assign_order.cpp` | C4 | `a = b = 0` stores b first |
| `c05_ctor_init_schedule.cpp` | C5 | init-list clear before vptr; body assignment after |
| `c07_import_decl_form.cpp` | C7 | `__imp__` IAT call vs `_X@N` thunk call in one TU |
| `d02_loop_rotation.cpp` | D1 D2 | `while(g)` rotated; `while(1)+break` top-tested |
| `d03_goto_loop_duplication.cpp` | D2 | literal goto loop transcription gets body-duplicated |
| `d04_merged_return_goto.cpp` | D4 | goto-into-arm merged return, block between the guards |
| `d05_dup_exit.cpp` | D5 | flat return chain 4 rets vs nested 2 rets |
| `d08_ternary_selector.cpp` | D8 | ternary merges to an EDX pseudo + closing `mov eax,edx` |
| `d09_switch_source_order.cpp` | D9 | case bodies in source order under a value-mapped table |
| `d10_short_induction.cpp` | D10 | short index forces a separate down-counted trip count |
| `d13_bool_materialization.cpp` | D13 | setne / xor-test-setne / neg-sbb-neg / neg-sbb-inc |
| `d14_byte_extract_switch.cpp` | D14 | mask-then-shift avoids the re-widening `and eax,255` |
| `d16_strcmp_intrinsic.cpp` | D16 | inline strcmp intrinsic under /Op, `sbb/sbb,-1` tail |

Behaviors judged NOT reducible to a standalone probe fall into three honest
classes: (1) **retail-divergence classes** (B1–B5, B7, B10–B12, B16–B19, A8,
A15–A17, C3, D3, D6, D7, D12, D19) — the phenomenon is a diff against retail
bytes, and a lone TU has no retail side; (2) **TU/image-state classes** (C1,
C2, C8, A5, A10, A18, B13, D15, D17) — the input is the include closure or
the full TU's pressure; (3) **measured failed reductions** (B6, B14, B15,
D11) — reductions were built and compiled 2026-08-09, and the two spellings
converged or the allocator erased the signal; the entries record exactly what
was tried so the negatives stay orbit-local (E11) and nobody re-burns them.

### Parentheses keep a float negation on its operand (2026-12-06)

`advManager::UpdateRadar` (0x412c40) scales a negative origin with
`-fMultiplier * origin.x`. Retail negates the multiplier and then
multiplies (`fld m; fchs; fmul x`); VC6 compiles `-m * x`, `x * -m`,
`-(m * x)`, `-(x * m)` and inline helpers taking `-m` by value all as the
negated product (`fld x; fmul m; fchs`). Only an explicitly parenthesized
operand, `(-m) * x`, or `(0 - m) * x` and `(m * -1) * x`, keeps the negation
first (97.62 -> 97.88% there). The parentheses are the source difference;
check them before a helper when an x87 `fchs` sits on the wrong side of a
multiply.

