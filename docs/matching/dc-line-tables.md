# The Dreamcast line/addr table — reading the original statement layout

*Opened 2026-08-14, on the round that closed
`viewarmywindow:??0TViewArmyWindow@@QAE@HHHE@Z`.*

The Dreamcast dump is usually consulted for **names, types and layouts**
(`docs/…`, `AGENTS.md`'s evidence ranking). It carries two more records that
nothing in this tree was using, and they are the only artefact here that
speaks about the Dreamcast pressing's **source text**:

* a **line/addr table** per compiland — `(source line, section-1 offset)`
  pairs, sorted by address; and
* an **S_BLOCK32 scope tree** per function — one record per lexical `{ }`,
  each with a start address and a byte count.

Neither says anything about x86 codegen. What they say is *which statement
each run of instructions came from*, which is exactly the question a
reconstruction is answering. Two divergence kinds fall out that no x86-side
lens can see:

* **a statement we split or merged** — three straight-line stores where the
  line table shows a counted loop, four assignments where it shows one
  `memset` call;
* **a call we spelled as a field read** — the DC compiland calls
  `town::HasBuilding` where our body tests `active & bitNumber[id]`.

Both change the /Ob2 candidate-site list (`docs/vc6/inliner.md` §2) even when
they are byte-neutral, so this table is the natural partner of the
site-count probe: **the probe measures how many sites are missing, the line
table says which statement carries them.**

Debug storage types can be less specific than the source signature. At
`ai_player.obj:dc:0x3803c`, TownAlreadyBuiltOn's function record displays an
unsigned-byte return, while the decorated public `?TownAlreadyBuiltOn@game@@QBA_NH@Z`
encodes `bool`. The type_creature_source constructor at `dc:0x37e08` similarly
records its final parameter as type `0x0020`, but its decorated public ends
in `PAF_N@Z`. Preserve `bool` in these source declarations; an unsigned-byte
debug inventory alone does not prove that the original source used
`unsigned char`.

## Reading it

### Source-line geometry across functions

Use `homm3 dreamcast lines <selector>` for a numbered source outline. Repeated
selectors select several functions; `--module <name>` is repeatable, and
`--all` explicitly selects the complete DC corpus. Module selection is not
limited to retail claims, non-exact functions, or the eight-match guard on an
ambiguous interactive selector. `show` supports the same batch selection.

```sh
homm3 dreamcast lines dc:0x55df4
homm3 dreamcast lines --module cursor --module town
homm3 dreamcast lines --all --json > /tmp/dc-lines.json
homm3 dreamcast show --module cursor --json > /tmp/dc-dossiers.json
```

The `homm3.dreamcast-lines.v1` JSON contains `functions`, each with the existing
function identity/gap facts and a `source_layout`. The layout records every
line attribution inside the procedure's end-exclusive byte extent, preserving
equal addresses, repeated rows, backwards line jumps, and source-file switches.
Per-file summaries expose the first/last recorded line, inclusive observed span,
distinct recorded lines, total line rows, and every intervening unrecorded
interval with its length. Full normalized paths keep separate headers distinct.
The text outline shows both lexical line order and the address-ordered sequence.
`show` and generated `structure` C++/JSON include the same layout evidence.

For example, recorded lines 10, 14, 14, and 20 occupy an observed span of 11
lines: three distinct recorded lines, four rows, and eight unrecorded positions
(11–13 and 15–19). These gaps matter when forming an educated guess about
declarations, scopes, formatting, or release-elided operations. They do not
tell us which positions were empty or what text occupied them. A hypothesis
still needs corroboration and a VC6 test against retail bytes.

The observed span is deliberately **not** the original function's line count:
foreign-file inline rows and earlier same-file rows are labelled, same-file
inline attributions can extend the envelope, the boundary can be borrowed from
the preceding procedure, and the closing brace/trailing lines are not known.
`function_line_count`, `blank_line_count`, and `trailing_line_count` therefore
remain null. Minimal four-byte SH4 bodies retain their raw observations without
inferring a body span. No original whitespace is synthesized and no MSVC source
structure is compared or required to have equal line counts.

### `DC_LOC(line, size)`: the position in the claim block

A claim block with a `DC_ADDRESS` ends with `DC_LOC(line, size)`
(include/Game/va.h), its last line directly above the definition, generated
by `homm3 loc --write` from the same line program:

* `line` is the procedure's **boundary line** in its owning source file: the
  first line row at the procedure's address (`boundary_line` in
  `homm3 dreamcast lines --json`, the corpus `line` column);
* `size` is the last line that owning file records inside the procedure,
  minus `line`, plus one (`last_recorded_line - boundary_line + 1`).

```cpp
VA(0x0050b230, 0x28)
DC_ADDRESS(0x0fd868, 0x3c)
MAC_ADDRESS(0x130cf4, 0x6c)
DC_LOC(58, 10)
int Random(int min, int max)
```

A trailing comment names the owning Dreamcast file when it is not the file
the claim is in (`DC_LOC(70, 1)  // terrain.h`). `DC_ADDRESS` claims of one block
with the same position (template emissions) share one `DC_LOC`; distinct
positions give one `DC_LOC` each, in `DC_ADDRESS` order, all at the block's end.
The macro expands to nothing under VC6 and CodeWarrior and is excluded from
ledger fingerprints and Mac/Windows source comparisons like the address
claims. `homm3 loc` (no flag) is a build gate: it reports a missing, stale or
misplaced `DC_LOC` and a comment that restates the position.

**The caveat above applies unchanged.** `size` is an observed span, not the
function's length: the closing brace and trailing lines are not recorded,
inline attributions and borrowed boundaries move the ends, and a four-byte
`rts; nop` body records only its frame row. Use it as a size and position
clue, never as a line count to reproduce.

### Line-range gaps and size outliers

Two reports read the positions across the corpus. Both are leads, not proof.

`homm3 loc --gaps [--module M] [--leading] [--json]` lists, per Dreamcast
game source file, the line ranges no procedure covers (`no DC procedure`) and
runs of procedures no source of ours claims (`unclaimed`), largest first. Each
row names the neighbouring procedures, our file and the line where the gap
falls in it (after the previous neighbour's body), and candidates: line rows
of the gap recorded inside other procedures (a helper defined there and
expanded into its callers), unclaimed Mac bodies between the neighbours' Mac
claims, and Loki `h3maped` functions between the neighbours' Loki symbols. A
gap can just as well hold includes, globals, data tables, comments or `#if`
blocks; leading gaps (before the first procedure) are mostly includes and are
hidden unless `--leading`. `misc.cpp:68..150`, between `Random` (58..67) and
`GenerateUniqueSystemID` (151..167), is the motivating example; the current
top findings are in docs/reference/native-symbol-coverage.md.

`homm3 loc --sizes [--module M] [--flagged] [--json]` sets each `DC_LOC`
function's Dreamcast span and recorded-row count beside our body's line count
(opening to closing brace) and statement count (libclang trees from
`homm3 helper-search extract`), with the span/body ratio and the unrecorded
runs inside the span, ranked by how far the ratio sits from its module's
median. `dc-longer` (ratio above twice the median and at least six lines over
the expectation) suggests missing statements, a helper Windows expands that
Dreamcast called, or RoE code Complete removed; `dc-shorter` the reverse:
Windows code Dreamcast lacks, or a helper pasted into the body. Example:
`advManager::Identify` spans Dreamcast advspells.cpp 605..620 (`DC_LOC(605, 16)`,
nine recorded lines, unrecorded runs at 607..609, 611, 614, 616 and 618)
against our 11-line body (brace to brace) with seven statements, ratio 1.45
against an advspells median of 1.11. Rows smaller than a few lines rank
high on ratio alone; `--flagged` keeps only the rows that also differ by six
lines or more. Different builds, formatting and inlining all move these numbers;
a ranking only says where to look.

### Raw source records

The dump is `../homm3-symbols/HoMM3-Dreamcast-Dump/dump.txt`.

```
  E:\gamedcs\viewarmywindow.cpp, 0001:00190ABC-00192C87, line/addr pairs = 372

     55 00190ABC     57 00190B48     58 00190B54     61 00190B64
     …
    274 0019148C    278 001914F0    282 00191506    283 0019150C
```

`0001:XXXXXXXX` is a **section-1 offset** — the same number our `VA(...)`
comments carry as `dc 0x…`. Two conversions:

| want | from `dc` offset |
|---|---|
| the next line's start (statement size) | the following entry, or the S_GPROC32 `Cb` |
| the **raw file offset** in `build/orig/dreamcast/H3.EXE` | **`+ 0x400`** |
| the **linear VA** the literal pools hold | **`+ 0x11000`** |

**Address-base correction, 2026-08-14.** The first draft of this table said
"an RVA into H3.EXE = `dc + 0x1000`". Read off the DC PE header: the image
base is **0x10000** and `.text` is va 0x1000 / raw 0x400, so `dc + 0x1000` is
neither an rva nor a VA — it happened to work only because the same draft
subtracted it straight back to reach the file offset. The two numbers that
matter are in the table above, and the second one is load-bearing: literal
pools hold **linear VAs**, so decoding a call target needs `− 0x11000`, not
`− 0x1000`. `.rdata`/`.data`/`.pdata` are sections 2..4 at va 0x19e000 /
0x1a8000 / 0x1e1000 (add the image base for the VA), which is what lets a
pool entry that is a GLOBAL rather than a callee be named too.

The scope tree sits in the `S_GPROC32` record for the same address, with the
parameter and local `S_REGREL32` records ahead of it — those name the
**original parameter list**, which is independently useful (they proved
`get_luck_description`'s DC signature had no `creature` parameter at all).

**Braced bodies.** The SH compiler opens one `S_BLOCK32` for each `if`/
`switch` statement and one for each branch body; a `{ }` compound adds a
second, coincident scope. `DoEventGarden` (dc 0x93368) shows both forms in
one function: its visited dialog body has one scope, its else dialog two.
A by-value temporary adds none (`TeleportTo`'s guarded
`SetEnvironmentOrigin(GetMapCenter(), 1)` at advspells.cpp:811 has one). So
a body is braced only where `show` lists a coincident scope pair.

**Reading recipe.** Do not count scopes per statement from the `show` list:
the statement's own scope and its substatement's are two records in both
forms, and "two scopes" has been misread as "braced" (a reverted
`heroWindow::RestoreBackground` commit, 2026-12-04). Read the depth instead.
`homm3 dreamcast asm <VA> --blocks` prints `scope-depth=N` on each line row;
compare the row of the `if` with the row of its body:

- **+1: unbraced** (the substatement scope only);
- **+2: braced** (the substatement scope and the block that coincides with
  it);
- each `else if` link adds two levels before its own body (the else
  substatement and the nested `if`): the second body of a chain is +3
  unbraced or +4 braced from the chain's first `if`, the third +5 or +6;
- a loop has no substatement scope: body rows are +1 for a braced loop and
  +0 for an unbraced one.

Two worked examples. `heroWindow::RestoreBackground` (dc 0x1977dc):
window.cpp:682 `if` at depth 1, its return at 683 depth 2; 687 `if` at
depth 1, its call at 688 depth 2. Both guards are unbraced.
`advManager::VWDrawGround` (dc 0x194fb0): the guard returns are 1175 depth
1 -> 1176 depth 2 and 1185 depth 1 -> 1186 depth 2 (unbraced), while the
nine frame bodies are 1199 depth 7 -> 1201 depth 9, 1203 depth 7 -> 1205
depth 11 (else substatement, nested `if`, substatement, block), 1207 depth
9 -> 1209 depth 13, 1214 depth 9 -> 1216 depth 11, 1218 depth 9 -> 1220
depth 13, 1222 depth 11 -> 1224 depth 15, 1229 depth 11 -> 1231 depth 13,
1236 depth 13 -> 1238 depth 15 and 1242 depth 4 -> 1244 depth 6 (all
braced). The row of an `else if` test can print the depth left by the
scopes just closed rather than its own, so take the body row's depth
against the chain's first `if`.

Five more row conventions (the first four from the 2026-12-04 save-limit
sweep, 78 bodies read this way; the fifth from 2026-12-05):

- **A `for` row prints outside its own scope**: the initialiser runs before
  the scope's first address. An inner `for` row one level below an outer
  loop therefore means the outer loop has no block.
  `combatManager::ResetCycleTimers` (dc 0x702bc): the inner `for` is
  command.cpp:3800 at depth 1, its first body statement 3802 at depth 3 (for
  scope and block), the test 3805 at depth 4 and its statement 3808 at depth
  5: outer loop unbraced, inner braced, `if` unbraced.
- **After a braced body the next statement's row can still print the
  closing depth** (`army::Damage`, army.cpp:3454 and 3461 at depth 1 before
  the close records). Read a body from its own rows, not from the row
  after it.
- **A `switch` is its scope and its substatement only**: the compound body
  adds no coincident block (`combatManager::find_spell_target`, spells.cpp:
  2612 at depth 1, the arms at depth 2). A case that prints one level deeper
  and closes before the next label is a braced case block
  (`hero::GetHeroSpellBonus`, hero.cpp:6453, 6465 and 6473 at depth 6 under
  the switch row at 4).
- **An `if` whose braced body emits nothing** leaves its row at the `if`'s
  depth, a `[scope open; no breakpoint]` note and three closes with no row
  between them (`hero::GiveResource`, hero.cpp:5148): statement, substatement
  and block, all of zero length. The body's content is not recorded.

- **A statement split across lines gives a row per line**: the line table
  attributes each instruction to the line of its token, so two rows at one
  depth are not necessarily two statements. Check the local inventory
  before naming an intermediate value. `type_obscuring_object::obscure_cell`
  (hero.cpp:464/465): `GetTown` on 464 and the `occupyingHero` store on 465,
  with no local recorded, are `gpGame->GetTown(extra_info)` /
  `->occupyingHero = id;` on two lines (the Mac pair agrees: 28.76% against
  27.93% with a named town local).

Rows also show statement shape. A guard whose two scopes close before the
following statements, which then sit at depth 0, is `if (c) return;` and not
an `if (!c) { ... }` around them (`type_obscuring_object::obscure_cell`,
hero.cpp:444/445 against 449). A final braced `if` at depth +2 after a
flag store is the positive form, not a `return` guard
(`advManager::HideRoute`, advmgr.cpp:10550 -> 10552). Two rows at one braced
depth are two statements unless one statement spans both lines (above). Retail still decides: Dreamcast's
`if (a) return 1; if (b) return 1; return 0;` tail of
`TSingleSelectionWindow::CanChooseTown` compiles to 54% under VC6, where
Complete has the `||` return.

## What the artifact proves about optimization

It does **not** prove a `/Od`-equivalent build. The embedded object paths name
the configuration `Win32__WCE_SH4__Release_with_debug`, and `S_COMPILE` names
Microsoft's SH compiler, but CodeView does not preserve the command-line
optimization switch. Existing corpus provenance therefore classifies this as
an optimized release build with full debug information. The defensible claim
is narrower and more useful: this older SH compiler/build preserved many more
helper calls, scopes, lifetimes, and statement boundaries than retail VC6
`/O2 /Ob2` did. Tool output exposes those surviving facts without assuming
that every non-inlined helper was caused by optimization being completely off.

### Inline expansion leaves source-file fingerprints

NB11 has no `S_INLINESITE` record, but the older SH compiler does not make
inlining invisible. A controlled compile with the recovered QFE 8511
candidate, using the canonical `/O1 /Qsh4r7 /Z7 /TP` profile, establishes what
its ordinary inline residue looks like:

| source case | `/O1` result | debug residue in the caller |
|---|---|---|
| explicit header leaf | expanded (8-byte caller) | the header's two body lines; three coincident `S_BLOCK32` scopes; no out-of-line copy when no site needs one |
| explicit header branch | expanded (14-byte caller) | the header branch/return lines and five scopes |
| nested explicit helpers | both expanded (22-byte caller) | both nested header line sequences and eleven scopes |
| explicit helper containing an external call and an address-exposed local | expanded (26-byte caller) | the header lines plus the inlinee's local `y` as an `S_REGREL32` local of the caller |
| member defined inside its class | expanded | the member's header line and coincident inline scopes |
| plain small `static` helper, not declared inline | retained call (16-byte caller) | only the caller line; no inline scopes |
| explicit inline containing a loop | retained call in this probe (18-byte caller) | only the caller line; a separate 22-byte helper body |
| address-taken explicit helper | direct use still expanded | inline rows in the caller **and** a separate addressable body coexist |

The `/Ob0` negative control turns the explicit cases back into calls and emits
their separate bodies. A `/Yc` + `/Yu` PCH control still preserves the header
file switches, so PCH use by itself is not an explanation for a missing row.
These are compiler-behaviour controls, not universal cost thresholds: a larger
body, loop, EH region, recursion, or surrounding budget may change a decision.

The linked H3 NB11 stream contains the same positive signature. The current
bounded scan finds **29 procedures** with inline residue: 27 have rows from a
different source file inside their exact `S_GPROC32` extent, six jump from a
later caller into an earlier named function in the same `.cpp`, and four have
both. All 29 currently occur in `cursor.obj`. That is a lower bound on
observable expansion, not a claim that other modules never inline.

`advManager::OnMoveHero` is the compact control. Its procedure owns a 56-byte
`game.h:972..979` expansion mapped to `game::GetHero`, followed by
`type_obscuring_object::get_location` from `hero.h`, whose body in turn contains
a 74-byte `type_point` constructor expansion from `struct.h`. The closing
`hero.h:158` row still calls `type_point::operator!=`. Thus one dossier shows
three expanded helper boundaries and one deliberately retained call, with the
nested scope opens/closes attached to the exact spans.

Read the clues in this order:

1. A foreign source row inside the procedure extent is positive expansion
   evidence. A disjoint header range elsewhere in the module is merely an
   out-of-line COMDAT.
2. A same-file row below the procedure's boundary line is positive when the
   roster maps it to a different earlier function; this catches helpers such
   as `advManager::StopCursor` expanded into later `cursor.cpp` functions.
3. Coincident/nested `S_BLOCK32` ranges and inlinee locals corroborate the
   boundary. Optimized-out locals remain absent, so the inventory is still a
   lower bound.
4. The missing direct call edge corroborates expansion, but a separately
   emitted/address-taken helper body does **not** contradict it.
5. A large call-site line without a foreign/back-jump line is only a candidate.
   Absence of a clue never proves a retained call, because there is no explicit
   inline-site record and line rows may be coalesced or optimized away.

## The tool

The public entry point is `homm3 dreamcast`. It joins the roster, retail
bridge, parameters/locals, lexical scopes and statement call/branch stream:

```sh
homm3 dreamcast show 0x00403ee0
homm3 dreamcast asm dc:0x1190
homm3 dreamcast asm dc:0x1190 --blocks
homm3 dreamcast find ClearBottomView
homm3 dreamcast gaps game::GetHero
homm3 dreamcast gaps --minimum 2 --limit 50
homm3 dreamcast gaps --exact 1 --retail-only --limit 0
homm3 dreamcast inline-clues advManager::OnMoveHero
homm3 dreamcast inline-clues --module cursor --limit 0
homm3 dreamcast stats
```

Every view labels the result as cross-pressing analysis rather than retail
evidence. `show` and `asm` accept `module.obj:0xOFF` and an exact or
unambiguous function name. Use `--json` for machine-readable dossiers and
assembly/CFG records. Assembly line-program entries are labelled `bp`,
following Vostok's debugger-breakpoint terminology. `scope` labels are
CodeView `S_BLOCK32` lexical scopes; `B0`, `B1`, ... are separately inferred
SH4 basic blocks.

`show --json` emits the debug records through the compiler-neutral
`homm3.debug-shape.v1` IR in `scripts/homm3/analysis/debug_shape.py`. The IR
can also represent debug structure parsed from another format or target; it
contains no matching policy, candidate fields, or retail fields. Dreamcast
SH4 structure is never compared with candidate VC6 `/Z7` structure. Candidate
`/Z7` lines serve only as labels on the candidate side of the independent x86
candidate-vs-retail diff.

### Inventory diffs: `diff-locals`

`homm3 dreamcast diff-locals` compares each Dreamcast-paired retail function's
authored C++ (Clang AST, as in `audit`) with the Dreamcast inventory and ranks
the functions by their current ledger score: non-exact functions first,
closest to 100% first, then exact and unscored ones.

```sh
homm3 dreamcast diff-locals 0x004805e0
homm3 dreamcast diff-locals --unit cursor --non-exact --limit 20
homm3 dreamcast diff-locals --module philai --json > /tmp/philai-diff.json
homm3 dreamcast diff-locals --unit philai --non-exact --limit 5 --probe --jobs 2
```

Each function lists:

* **locals** our source declares that the Dreamcast inventory lacks (`+ ours`)
  and the reverse (`- DC`). Names pair first by exact spelling, then by
  case/underscore-folded spelling or an owning `Before normalization:` alias,
  then by the documented Hungarian/scope normalization (`pCurrentHero` =
  `currentHero`). Each local pairs once, so a shadowed copy stays visible.
  Dreamcast `this` and hidden return records of expanded helpers are not
  caller locals and are skipped.
* **spelling differs** (`~`): a local or parameter paired only through that
  folding or an alias, with both names. The fold correlates; it does not
  excuse the spelling: a proven original spelling wins over every project
  convention, so each row is a rename lead (`raw_value`, not `rawValue`).
* **temporaries** with destructors: a class constructed and destroyed on one
  Dreamcast statement row, against Clang's destructor-carrying temporaries.
  Trivially destructible temporaries leave no Dreamcast trace and are not
  compared.
* **callees** whose call counts differ, by normalized last component
  (`dc_callees.callee`: case and underscores ignored; constructors are their
  class, destructors `~class`). The standard library, C runtime, operator
  new/delete and compiler/runtime helpers are excluded, as are authored
  copy constructions and destructors (Clang has no destructor call sites).
  Dreamcast calls are counted across the whole procedure extent because SH
  line attribution bleeds into expanded helpers; a call on an inline-residue
  row names the candidate helper. A call only our source makes shows the
  Dreamcast `inline-clues` trace of that callee when Dreamcast expanded it.

The Dreamcast local inventory is a lower bound of an older SH4 build:
register-only values can be absent. Every row is a lead to test, not a
defect. `--probe` tests extra locals directly. For each one that is a sole,
initialised declaration and is never reassigned, incremented, address-taken
or produced by a macro, it substitutes the parenthesized initializer into
every use and removes the declaration in a disposable copy of the unit's TU,
compiles it with the unit's exact `config/units.toml` profile, normalizes and
scores it exactly as `homm3 build --fast` does, and reports the target
function's delta and any other function in the unit that moved. An
unchanged-copy control compile is the baseline; a note reports functions
where it differs from the last report. The copies live under
`build/dreamcast/diff-locals-probe/` only while scoring; the authored tree,
objects, report and ledger are never written. A gain is a hypothesis: adopt
it as ordinary source only when the remaining evidence supports it, then run
the normal fast build. Probes need a staged worktree (retail targets); run
them only when no build is using the same worktree.

### Dreamcast versus Mac callees: `compare-calls`

`homm3 dreamcast compare-calls` takes each retail function with both a
Dreamcast source claim and a Mac `MAC_ADDRESS` claim and compares the game
helpers the two native builds call. Names are normalized as for
`diff-locals`: CodeWarrior and MSVC mangling dropped, case and underscores
ignored, the last component compared. The standard library, C runtime,
operator new/delete, the vendored zlib, import glue and compiler/runtime
helpers are excluded. Mac call sites are decoded from the pinned PEF and
named by the source claims, without a CodeWarrior compile; sites to
unclaimed or indirect targets are counted as unnamed.

```sh
homm3 dreamcast compare-calls 0x004805e0
homm3 dreamcast compare-calls --unit cursor
homm3 dreamcast compare-calls --all --limit 40
homm3 dreamcast compare-calls --all --json > /tmp/dc-mac-calls.json
```

Each function lists `Mac only` and `DC only` callees with both counts. A
Mac-only callee carries Dreamcast's `inline-clues` trace when Dreamcast
expanded that helper, which separates "Dreamcast inlined it" from "the
older source did not call it". The aggregate tables rank callees by the
number of functions that differ and how many lack the call entirely. A
broad pass shows Dreamcast keeping small accessors as calls that Mac
expands (`army::Is`, `town::HasBuilding`, `game::GetHero`, `GetWidth`/
`GetHeight`, `GetNumFrames`, `game::GetTown`), and Mac calling some that
Dreamcast does not (`widget::send_message`, the `textWidget`/`iconWidget`
constructors, `hero::IsWieldingArtifact` at some sites). Either side is
helper-boundary evidence for the Windows source, not retail evidence.

### Generated source structure

`homm3 dreamcast structure` materializes the reference as a Vostok-style C++
tree, with more detailed scope, type, and inline annotations:

```sh
homm3 dreamcast structure
homm3 dreamcast structure --module cursor --module adventuremapwindow \
  --output /tmp/dc-structure
homm3 dreamcast structure --module cursor --asm --output /tmp/dc-cursor
```

The default, git-ignored output is `build/dreamcast/structure/`. Open its
`README.md` for links to the per-compiland C++ and JSON files. Repeating the
command replaces the previous selection in that output directory. Files owned
by the previous generated manifest are refreshed or removed; unrelated files
are retained. Extraction finishes before the generated files are replaced.
Use a separate output directory for a filtered selection you want to keep
alongside the full tree.

The exporter uses the existing procedure roster for selection and checks each
identity and extent against the verified executable. Signatures, argument
names, locals, types, and lexical ownership come directly from NB11 procedure
and type records; overloaded functions do not share a name-based local list.
No cvdump installation, external PDB, or retired bootstrap tool is needed.
The implicit `this` and hidden `__$ReturnUdt` return storage remain in the debug
inventory and are excluded from the source parameter list. Missing parameter
names are left unnamed. For the 22 procedures whose function type index is
`T_NOTYPE`, known parameter declarations are retained and the unavailable return
type/calling convention is explicitly labelled.

Each function carries:

* its original file/line, DC extent, linkage, type index, procedure record,
  prologue/body boundaries and flags;
* decoded parameter and local declarations, storage locations and owning scopes;
* a nested `S_BLOCK32` tree using **recorded parent links**, including coincident
  and zero-length scopes, plus exact begin/end events in the body listing;
* every line/address row, including repeated addresses and zero-emission rows,
  qualified source gaps, and the attributed call sequence;
* inline source groups, candidate helper signatures/addresses and containing
  lexical scopes; fragments from nested helpers retain their own source files;
* inferred SH4 basic blocks with predecessors, successors and control sites.
  `--asm` adds decoded instructions to both output formats.

For example, the generated `sources/cursor.cpp` preserves `OnMoveHero`'s
`game::GetHero` expansion, `type_obscuring_object::get_location` fragments,
the nested `type_point` constructor source rows, and the retained
`type_point::operator!=` call. These annotations do not invent an `inline`
keyword or assert an exact inline call stack: NB11 has no explicit inline-site
records, and the helper name join uses nearby definition boundaries. Multiple
overload/template candidates remain visible.

`types.h` renders every named class, struct, union and enum as a readable
declaration, in the style of Vostok's generated headers: bases with their
access, `public:`/`protected:`/`private:` sections where access changes,
member functions grouped by name (overloads together) with `virtual`,
`static`, `= 0`, `const` and their vtable slot offset, then data members
with a short `/* 0x0010 */` offset comment, bitfield positions and static
members. Default `__thiscall`/`__shcall` conventions are omitted; any other
convention is written. Identical records of one name (one per compiland that
saw the type) are merged under a `// type 0x1a6e, 0x4d63` comment with the
size; differing variants are listed in turn, and names with only forward
records stay visible. `types.json` retains every type record in decoded form
(attributes, type IDs, `this` adjustments), while `symbols.json` contains
module globals, static data, typedefs, constants and compiler records. The
global catalogues remain complete even in a filtered module export.

Three LF_CLASS records in the pinned executable (`0x1cde`, `0x1ed7`, `0x4dba`)
have truncated names after their large numeric size leaves. The independently
recorded `S_UDT` names recover `game`, `combatManager`, and the second `game`
variant by exact type index, recorded prefix and declared name length. The
output labels this recovery. Other unavailable facts retain their type/record
IDs rather than receiving invented names.

The C++ files are browsing stubs, not compilable bodies. All DC coordinates are
`.text` offsets and all ranges are end-exclusive. Scope ownership is not an
optimized variable live range. Line spans may include frame code or literal
pools; source gaps do not identify particular missing statements. Inline clues
are positive/probable evidence, and absence of a clue says nothing about whether
a helper was inlined. Neither the C++ output nor the `homm3.dreamcast-structure.v1`
JSON schema is an x86 matching target or an automated source-shape comparator;
`compare-structure` below is the comparator.

### Side-by-side structure: `compare-structure`

`homm3 dreamcast compare-structure` puts our definition next to the Dreamcast
structure. For every selected retail function with a Dreamcast pairing it
writes two files with one section layout, so `diff -u` or any side-by-side
viewer lines them up, and a summary:

```sh
homm3 dreamcast compare-structure --all --non-exact
homm3 dreamcast compare-structure 0x005503a0 --output /tmp/dc-update
homm3 dreamcast compare-structure --unit recruit
diff -u build/dreamcast/compare/recruit/005503a0_recruitUnit_Update.{dc,ours}.cpp
```

Selection is `diff-locals`'s (selectors, `--unit`, `--module` or `--all`);
`--non-exact` keeps functions whose ledger MAX is below 100. The default
output is `build/dreamcast/compare/<unit>/<va>_<name>.{dc.cpp,ours.cpp,summary}`
with `index.md`, `index.tsv` and `index.json` at the top, sorted by MAX
descending. A rerun replaces the previous selection in that directory.

* `.dc.cpp` is built from `dc_structure.function_payload` (the `structure`
  exporter) and ends with that exporter's full stub.
* `.ours.cpp` is built from the Clang AST of our definition
  (`source_facts.CandidateParser`, as `diff-locals` uses; a definition in a
  header is parsed through its unit's TU) and from our compiled candidate
  object `build/objdiff/base/<unit>.obj` as last built. It ends with our
  numbered source text, each line classified as `stmt`, `cont`
  (continuation, `else`, case label), `blank`, `comment`, `brace` or
  `preprocessor`, and the x86 block skeleton.

The aligned sections, in order:

| Section | Dreamcast | Ours |
|---|---|---|
| SIGNATURE, PARAMETERS | function type record | Clang declaration |
| LOCALS | NB11 locals with owning scope | `VarDecl`s with innermost scope |
| TEMPORARIES WITH DESTRUCTORS | class constructed and destroyed on one row | Clang `CXXBindTemporaryExpr` |
| SCOPES | `S_BLOCK32` tree | modelled scope tree (below) |
| LINES | recorded rows of the owning file | first line of each statement |
| CALLS BY LINE | named calls per row, inline evidence | written calls per statement |
| STATEMENT SEQUENCE | statements in order with their calls | the same |
| CALLS BY CALLEE | emitted calls / inline groups | x86 direct calls / written calls without one |
| CONTROL FLOW | SH4 block counts | x86 block counts |

Normalization: line numbers are relative to the body's opening brace. The
Dreamcast procedure boundary row is that brace (`recruitUnit::Update`:
boundary 511, `message msg;` on 512). Names fold case, underscores and the
documented Hungarian/scope prefixes; paired locals share the Dreamcast
spelling's key, so a pair is one aligned line. Types drop `class`/`struct`
keywords and spacing. Callees use the `diff-locals` keys (`ctor:`/`dtor:` for
constructors and destructors; runtime and library plumbing excluded).
Destructor calls are counted per callee but not placed on lines, since Clang
has no destructor call sites. Dreamcast cannot record trivially destructible
temporaries, so ours are listed separately.

`inline:` marks a Dreamcast inline-evidence group or, on our side, a written
call with no direct x86 call to that callee in the compiled body. Ours can
be an expanded helper or a virtual call; the indirect-call count in CONTROL
FLOW separates the totals, not the sites.

Scope model. The `S_BLOCK32` trees follow the C++ scope rules for
selection statements: an `if` or `switch` is a scope, each of its
substatements is another, and a braced substatement adds a block that
coincides with it. Loop bodies get no substatement scope: a braced `for` or
`while` is a statement scope plus its block. `recruitUnit::Update`'s first
`if`, with a braced body in the Dreamcast source, is three nested records;
`advManager::VWDrawRoad`'s unbraced early returns are two each, as in ours;
the braced loops in `type_sacrifice_window::create_artifact_widgets` are two
each. Our side builds the same tree from the AST, so SCOPES compares like
with like. Dreamcast scope line spans come from the rows inside each address
range and can include the next statement where code was moved.

Line numbers drift where the older source was laid out differently: the
Dreamcast source puts braces on their own lines, so `if (x)` / `{` / body /
`}` takes two more lines than our `if (x)` / body. LINES therefore
misaligns after the first such brace; STATEMENT SEQUENCE drops line numbers
and inline marks so `diff` aligns statements by their written calls.

Each `.summary` lists both sides' counts and deltas: statement lines,
parameters, locals, scopes, non-statement runs and lines inside the
statement span, destructor temporaries, inline expansions, emitted calls,
block/branch/back-edge counts and line class mismatches, followed by the
unpaired locals, differing parameter and paired local types, temporaries
and callees whose calls plus inline expansions differ. The `difference`
column is |Δ statement lines| + |Δ scopes| + |Δ parameters| + unpaired
locals + temporary and callee count differences; `index.md` sorts by MAX and
tallies how many functions show each kind of difference. A Dreamcast body of
at most five rows against one of ours at least four times longer is flagged
as a likely port stub (`ReadPrefsFromRegistry`, `VideoDrawRects`): the port
replaced the function, so its differences say nothing about the Windows
source.

Two callee rows need care. A written `operator=` on a trivially copyable
class is a Clang call expression but never a call in either build, so ours
counts it as an expansion that Dreamcast cannot show. A virtual call is
written on our side and indirect on both machines, so it appears on our
side only.

Everything here is a lead, not a verdict. The Dreamcast build is an older
revision with a lower-bound local inventory and its own inliner; a
difference earns a VC6 experiment, and only retail bytes decide.

### Vostok-style empty source-line gaps

NB11 preserves the same clue Vostok's PDB carcass uses. The first line-program
row at a procedure boundary supplies the **procedure-frame line**, and the next
lexical row supplies the **first body line**. If those are lines 20 and 22, line
21 had no emitted line-program row. `homm3 dreamcast gaps SELECTOR` reports that
leading hole plus every other source-line hole in the selected function;
without a selector it ranks the whole Dreamcast corpus by leading-hole size.
`homm3 dreamcast show` includes the leading measurement in the dossier.

**Corpus snapshot, 2026-08-28.** The current line-table scan contains **2,365
Dreamcast functions with a reliable positive leading gap**, spanning 4,948
missing source-line numbers. Of those, 1,073 have the strongest simple shape:
exactly one missing line between the procedure-frame row and the first body
row. Restricting the scan to functions joined to retail gives **799 Dreamcast
functions mapping to 800 unique retail VAs** (801 mapping edges), spanning
1,845 missing entry-line numbers. The exact-one-line subset contains **297
Dreamcast functions mapping to 298 unique retail VAs**. Those 298 retail
functions are the first assertion-clue worklist:

```sh
homm3 dreamcast gaps --exact 1 --retail-only --limit 0
```

This records 298 candidates, not 298 assertions. The count is deliberately
defined in terms of the line-table shape so it remains reproducible as the
retail bridge grows; rerun the command rather than copying a hand-maintained
function list.

This is a candidate generator, not a source-text decoder. A missing row may be
a blank, comment, declaration, brace, preprocessor-only line, or a statement
the optimizer folded away. A release `assert` macro is therefore one important
possibility, especially when adding a zero-emission assertion changes VC6's
front-end inline budget while leaving emitted bytes unchanged, but the gap does
not identify that spelling by itself. Corroborate it with an assertion callee or
string, a sibling build/source, a source-line operand, or a controlled compiler
experiment. Minimal four-byte SH4 `rts; nop` bodies are excluded from leading-gap
inference so a closing-frame row cannot become a large false candidate.

Two vendored-zlib controls define the limits. `deflateInit_@16` has Dreamcast
boundary line 194 and first body line 196; zlib 1.1.3 line 195 is the opening
brace, so even a one-line leading hole is not intrinsically an assertion. In the
other direction, `_tr_flush_block`'s known release-disabled
`Assert(buf != (char*)0, "lost buf")` at `trees.cpp:964` **does retain an NB11
line row** at dc `0x18dc76`. The row owns 12 bytes of neighbouring branch/setup
code but contains no conditional assertion path or call; the assertion string
and `z_error` symbol are absent from the executable. This proves that a
compiled-out assertion can leak as a **ghost line attribution**, rather than as
an absent row or runtime assertion. Gap candidates and zero/borrowed statement
rows must therefore both be considered.

A full Dreamcast CodeView name/public/string scan found no generic `assert`,
`_wassert`, `DebugBreak`, or assertion-failure runtime signature. The surviving
`File`/`Line` format strings are adjacent to named DirectPlay and DirectDraw
error messages. There is currently no evidence that the Dreamcast game kept a
generic runtime assertion implementation; the proven leak is line metadata.

Unlike Vostok's per-symbol `lines_for_symbol()` view, the dumped NB11 line table
is flat per compiland. A preceding procedure's closing row can land exactly on
the next procedure's address. The scanner rejects a boundary row when it is
source-line-coherent with the preceding contiguous procedure rather than the
new body, and reports the leading gap as unavailable; this prevents those
borrowed braces from becoming high-ranked false assertion candidates.

The lower-level statement renderer remains available for development:

`scripts/homm3/analysis/dc_lines.py` does the whole join — line table +
scope tree + capstone SH4 + pool-symbol resolution — so no round of this
should be hand-rolled again:

```sh
cd scripts
python3 -m homm3.analysis.dc_lines 0x55df4          # statement listing
python3 -m homm3.analysis.dc_lines 0x55df4 --asm    # + SH4 disassembly
python3 -m homm3.analysis.dc_lines --find GetCurrTown
```

Each statement prints as `line N  dc 0xX  <bytes>  br=<conditional
branches>  { }` followed by the calls it makes, with `{`/`}` marking the
S_BLOCK32 scope opens and closes. That triple — statement size, branch
count, call list — describes the older source/build and guides reconstruction;
it is not an equality target for a VC6/x86 candidate.

Three practicalities the tool already handles, listed because they bite when
reading the raw dump:

* **literal pools sit inside functions.** SH4 materialises constants and call
  targets with `mov.l @(disp,pc)`, and the pool is emitted mid-body; capstone
  stops at it. Disassemble around the gap rather than assuming the function
  ended (`TViewArmyWindow`'s pool is 0x1925d8–0x192617 and code resumes at
  0x192618). `--asm` steps over pool halfwords and resumes.
* **a call is `mov.l <pool>,rN; jsr @rN`** (or `bsr` when it is near), so the
  pool entry is the callee — decode the `mov.l` halfword rather than trusting
  a disassembler's operand text, and track the last pool value loaded into
  each register (`jsr @r11` three times in a loop shares one pool entry).
* **a `bsr` inside a literal pool is not a call.** Pool data decodes as
  instructions; treat a call whose target is mid-body as pool noise.

## The load-bearing caveat: the DC source is an OLDER REVISION

This is what makes the instrument sharp rather than merely corroborative.
`dc 0x19148c` line 284 is `mov.l @r10,r6 / bsr create_portrait_widget` — it
hands the portrait builder `traits->townType` straight through, with **no
version gate and no elemental test**, where retail's x86 body has both. The
same shows up on `armygrp::get_luck_description` (a `creature` parameter and
a whole clover-field arm retail has and the DC build does not) and on
`TBottomViewKingdom` (`town::HasBuilding` calls that retail spells as an
inline 64-bit mask test).

So the two directions are asymmetric, and both are useful:

* **DC has a structure, retail's bytes agree with it** → the structure is a
  supported reconstruction hypothesis (for example, the counted initialization
  of `Influence`). Agreement does not uniquely recover source spelling.
* **retail's bytes have code DC has no line for** → inspect the operations in
  both builds. Missing metadata alone does not prove a later edit. On
  `TViewArmyWindow(int,int,int,unsigned char)`, the actual version gate and
  elemental test provide semantic evidence of a revision difference; the gap
  helps locate the investigation.

Never read a *missing* DC call as evidence that retail has no call there.
`dc 0x19148c` does not reference `operator new` at all even though its body
allocates a `textWidget`.

## Running the table the other way, seven rows (2026-08-14)

The table was applied to every remaining row of the EH transcript
(`docs/vc6/eh-cleanup.md`) plus `TBottomViewKingdom`, cataloguing for each
the retail code that has **no DC line**. It answers a COUNT-class residual in
one of two ways and it is worth knowing which before spending a round on it:

| row | what the no-DC-line pass named |
|---|---|
| `bottomviewsubwindow:??0TBottomViewTown` | the whole quantity-text block (DC 477–492 have no code): the DC revision's army loop pushes the creature icon and nothing else. **Also a positive hit:** DC line 359 is a call to `game::GetCurrTown`, not `GetTown(currTownId)` — landed, 95.63 → 97.36 |
| `bottomviewsubwindow:??0TBottomViewHero` | DC line 229 is `game::GetCurrHero` — the twin. Landed, 96.52 → 97.77 |
| `armygrp:?get_luck_description` | two post-DC blocks and only two: the clover-field arm (DC 1482→1485) and the halfling arm (DC 1502→1505); retail's four `format_string` groups against DC's three corroborate the second exactly. **Positive hit:** DC line 1482 uses `operator=`, not `+=`, and retail's call there is `assign` — landed byte-flat |
| `bottomviewsubwindow:??0TBottomViewKingdom` | **NO post-DC region at all** — all 41 DC statements account for retail's body. Its missing site must therefore be a statement DC SPELLS DIFFERENTLY, and the table names the three candidates: line 524 is a `memset` where we write four assignments, lines 531/533/535 call `town::HasBuilding` where we test `active & bitNumber[id]`, lines 554/557 call `TTextResource::operator[]` where we call `GetText` |
| `quickherowindow:??0TQuickHeroWindow` | the DC revision formats army counts with `memset`+`sprintf` into `gText` (DC 166/174/177/188); retail uses `ostrstream`, so that whole block is post-DC. Retail's and our call sequences are otherwise 1:1 across all 59 calls |
| `campaignbrief:??1TCampaignBrief` | the DC dtor is line-complete; nothing post-DC to search |
| `ai_combat:?choose_melee` | line-complete, and the S_REGREL32 list names the two `type_AI_combat_data` locals whose copy ctors the EH transcript is arguing about |

Two rules fall out of doing it seven times.

* **Do the cheap positive read first.** Every landing above came from the
  *forward* direction — a DC statement that calls something our source
  spelled out by hand. That read costs one `dc_lines` run; the negative
  direction costs a full statement-by-statement alignment against retail.
* **An accessor the DC calls by name is worth trying even when the general
  accessor is already byte-close.** `game::GetCurrTown`/`GetCurrHero` had
  been recorded in `bottomviewsubwindow.cpp` as an unresolvable conflict with
  `GetTown`/`GetHero`, because the two call sites want opposite branch
  polarity and opposite compare widths from "the one header inline". They are
  two DIFFERENT header inlines, and the DC body says how the current-object
  pair is written: it re-reads the id (`GetCurrTown` calls `GetCurrTownId`
  twice) instead of taking a widened `int` parameter, which is exactly what
  holds retail's compare at char width.

### The forward read scales: `town::HasBuilding`, seven compilands (2026-08-15)

The row that named the instrument was the one it then closed.
`TBottomViewKingdom` had NO post-Dreamcast region, so its missing /Ob2
candidate site had to be a differently-spelled statement, and the table
named three. The live one was `town::HasBuilding`: dc 0x563b8 lines
531/533/535 are `mov #13/#12/#11,r5 / mov #1,r6 / jsr @r11` where our
body tested `active & bitNumber[HALL_*_ID]` by hand. Retail's own
out-of-line copy at 0x4305a0 supplies both arms - `check_included != 0`
reads `[ecx+0x158]` = active, `== 0` reads `[ecx+0x150]` = built - and
its inline expansion is byte-identical to the mask test, so the bytes
never arbitrate. Only the candidate-site count does, and three real
sites landed exactly on the +1 number the free probe had measured:
**94.0575 -> 98.5213**.

Sweeping the same call by `dc_lines` across the rest of the tree found
seventeen more sites in six compilands, every one of them a mask test we
had spelled by hand, and two more rows moved:

| row | before -> after |
|---|---|
| `bottomviewsubwindow:??0TBottomViewKingdom` | 94.0575 -> **98.5213** |
| `bottomviewsubwindow:??0TBottomViewTown` (all 7 source sites; peak retained) | **98.7476 peak -> 94.0054 current** |
| `quicktownwindow:??0TQuickTownWindow` (7 sites) | 96.3088 -> **98.4193** |
| `armygrp:?get_morale_description` (2 sites) | 67.5649 -> **74.4820** |
| `armygrp:?GetMorale`, `?GetLuck`, `?get_luck_description`, `game:?calculate_production`, `?HasCapitol`, `ai_player:?end_turn`, `ai_combat:?check_wall_archery_penalty` | byte-flat |

Two rules the round adds.

* **A header inline's VISIBILITY is a measurement, not a given.**
  Declaring `HasBuilding` unconditionally cost `initialize_game_data`
  100.0 -> 90.1620 (the include-set canary, one more town.h declarator)
  and `town::get_growth_rate` 100.0 -> 88.4737 (our /Ob2 budget expands
  the inline where retail's `0x5bfb60` plainly emits `push 0 / push 8 /
  call town_HasBuilding`). Scoping the declaration to the compilands
  that expand it, and the BODY to those same compilands only, gives the
  full-tree diff **one mover** - the intended one. `#pragma
  inline_depth(0)` around `get_growth_rate` was tried first and is
  worse (70.4210): it suppresses expansions that row needs.
* **When the expansion is byte-identical to the hand-written test, the
  percentage cannot arbitrate the source boundary.** `TBottomViewTown` has
  seven DC calls; all seven score 94.0054 while the two ladders alone peak at
  98.7476 (subsets: hall 96.8134, fort 97.3638, silo 97.1557, hall+silo
  96.0953, fort+silo 97.1960). The former reconstruction refused the silo
  site solely on that measurement. That was a source-shape regression, not a
  proved Complete edit: DC line 402 passes `MARKETPLACE_SILO_ID, 1`, and raw
  NB11 places the pointer local `resource` inside the resulting lexical
  block. Both facts are restored as of 2026-08-30. The 98.7476 peak remains
  history while a fatal asymmetric contract now rejects six calls, the wrong
  silo flag, a direct `active` mask, or loss of the scoped `resource` local.

  The restored call is itself instruction-identical at the silo test, but its
  extra `/Ob2` candidate site changes earlier inlining across the function:
  the candidate moves from 90 blocks / 41 branches to 88 / 39 while retail
  remains 90 / 41. Replacing either post-Dreamcast `std::ends` site with a
  direct `put(0)` was a bounded negative control: it restores the 90-block,
  41-branch sequence but reaches only 95.5920%, and the exact sibling uses the
  standard `std::ends` idiom. This residual therefore stays open; it is not a
  license to delete the seventh source fact again.

### The negative bound is a real deliverable

On `get_luck_description` the table cannot say what the row's measured +4
candidate sites are, because they live in code the DC build does not have.
What it CAN say is that they live in one of two named blocks and nowhere
else in a 968-byte body — and that the clover arm's own bytes (including its
longhand four-way elemental compare, the `is_base_elemental` shape) already
match retail exactly, so it is a site count and not a spelling. That narrows
the search from "the body" to "two blocks, neither of which is byte-wrong".
