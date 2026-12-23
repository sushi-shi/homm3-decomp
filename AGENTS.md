# HoMM3 matching guide

Recover C++ that reproduces Heroes III Complete's retail MSVC 6.0 object code.

## Shared game sources

Choose the first branch that owns the change.

- `decomp-complete-4.0` owns the reconstruction, original source facts,
  matching tools and exporter. Keep the Complete game byte-exact. Bring a
  reconstruction fix found downstream back here first.
- `source-complete-4.0` is a read-only export. Its clean checkout must
  reproduce the original game link. Never target it with a hand edit.
- `engine-complete-4.0` takes small, hand-written C++ improvements, stronger
  types and steps toward C++17. Machine code may change. Preserve Complete
  behavior, including bugs, and compatibility with maps, saves, campaigns
  and network peers. Keep any targeted bug fix behind an opt-in compile-time
  switch and check both settings.
- `new-world` owns large-scale refactors and cross-platform support.
  Preserve the original gameplay across platforms.

Follow [config/branches.toml](config/branches.toml) with
[`homm3 ripple`](docs/tooling/ripple.md) and the
[ripple skill](.agents/skills/ripple/SKILL.md). Run `export`, `merge engine`,
then `merge new-world`. Publish each step before the next. Preserve
downstream edits when resolving either merge. A published engine change
only needs `merge new-world`.

`mirror decomp-sod-chs-3.1` cherry-picks shared decomp commits into Chinese
SoD with a `(from Complete <hash>)` line. The mirror edge in
`config/branches.toml` lists the shared paths. Keep them in agreement with
this paragraph. The Chinese branch keeps its game-only workspace, README
and score ledger. Exclude editor applications, their inventories and the
standalone Rust programs.
The game's own C++ generator and object types live under `Editor` in both
trees. Use the game manifest and its includes to decide what is shared.
Review version-specific hunks against [the version notes](docs/versions/sod-3.1-chs.md).
An editor-only change needs no Chinese commit.

## Evidence

- Retail bytes are authoritative: **English GOG Complete 4.0 (engine 3.2)**,
  `HEROES3.EXE`, fixed base `0x00400000`. The exact size and SHA-256 are in
  [README.md](README.md#pinned-executables).
- Dreamcast's embedded debug symbols prove source facts for an older,
  cross-architecture build; x86 identities require retail proof.
- The pinned Classic Mac PowerPC PEF is a source reference for Windows
  reconstruction. Source `MAC_ADDRESS` claims pair its section-relative
  function offsets with authored bodies. Use retained helpers, calls and
  lightly optimized instructions to recover the Windows source structure.
  Mac is not a game target or an independent exact-matching objective.

Generated Windows symbol names describe the authored declarations; they cannot
independently prove retail parameter types, return types or access control.
Original Dreamcast decorated names are independent evidence. In particular,
Dreamcast CodeView primitive `0x20` can represent lowered `bool`, so a displayed
unsigned-byte type does not by itself prove `unsigned char` source. Check native
`_N` versus `E` mangling for interfaces. Where local variables have no such
evidence, treat bool/byte alternatives as hypotheses and compare retail codegen.

Windows is the game being rebuilt. Use Mac solely as evidence for recovering
the Windows source, particularly helper boundaries, source calls and function
structure hidden by VC6 optimization. Restore evidenced helpers in ordinary
Windows game headers/source and keep their call sites; a retained Mac call does
not require VC6 to retain that call. Exact bytes on both architectures strengthen
the reconstruction without proving a unique C++ spelling. A runnable Mac port
is not a project requirement. Use native library headers for Mac comparisons;
do not add duplicate game declarations or extracted header-body fragments.

For the broad helper sweep, cover byte-exact Windows functions too. Use Mac's
retained calls and simpler body shapes to restore helper calls and canonical
bodies throughout the source. Inspect the Mac callee and its callers to
distinguish game helpers from library, runtime, glue, or generated code. A
retained Mac call to an identifiable game helper, or a recognizable helper
body expanded in a Mac caller, is enough to restore that operation as a helper
call in corresponding Windows source callers. If the helper already exists,
replace equivalent direct field access or pasted logic with its call; if it
does not, add one canonical body and its calls. Mac's stripped executable need
not supply the helper's name: infer its operation from its body and callers,
then choose a clear project name. Do not remove or defer a supported helper
because its original spelling, exact Mac byte match, placement, or immediate
Windows score gain is unknown. Keep the best-supported ordinary header or
source placement and revise it when stronger evidence appears. A Windows
function that is already byte-exact still needs its supported helper calls.
Track each lead through implemented, already represented by a nested helper,
or a specific reason why the Mac target or corresponding Windows operation
cannot yet be identified. An uncertain name or placement is not such a reason.

The verdict is VC6 SP3 under Wine; clang/clangd is editor tooling only. Use the
per-TU compiler profiles in `config/units.toml`.

Use `homm3 build --fast <TU>` (for example, `homm3 build --fast cursor`) for the
inner loop. Normally supply the active TU so shared-header edits rebuild only
that TU during iteration. It reports the selected TU's per-function projected
MAX movements and CUR dips without banking them; a CUR dip is work (see
"Target CUR" below).
Mac pairs are not part of `homm3 build`; check them occasionally with
`homm3 mac build <TU>` (see below).

Every tracked function of the game and both editors is exact, and the game
links byte for byte. A change has to keep both. Whole-image runs are
deliberate: `homm3 build` without units, `homm3 delink` without `--unit` and
`homm3 mac build` without units start only with `HOMM3_ALLOW_SLOW=1`. Build
the units a change needs while working on it.

Before publishing a change that can reach game code, run the gate:

```sh
HOMM3_ALLOW_SLOW=1 homm3 build --fast -- -j6 -l16
homm3 link
homm3 link --post-link
```

The build must report every function exact and the last step must print
`EQUALS the pinned HEROES3.EXE`. The unit comparison alone is not enough: it
has missed functions that only the link showed. A change to a header or
source the editors compile also needs `homm3 --image h3ccmped build --fast`
and `homm3 --image h3maped build --fast`, and the forced link of each editor
it reaches (`homm3 --image KEY link --forced`; the map editor's takes about
ten minutes). The editors' stock links differ from retail in layout and stay
as they are.

Publish through a pull request against `decomp-complete-4.0` that states
what was measured, then ripple it outward. Refresh `docs/scores.md` and the banked
scores with `homm3 status update --write-readme` when a score or a figure in
it changed. `homm3 land` is switched off; [docs/tooling/land.md](docs/tooling/land.md)
describes it for the day several lanes publish at once again.

Do not run routine full builds, tests, standalone validation checks or broad
accounting passes. Inspect evidence and compiler differences as needed to solve
the current function; do not turn the diagnostic commands below into a checklist.
Keep canonical helpers and natural C++ throughout the matching loop.
Workers use separate worktrees and return their commits for integration.
Create one with `homm3 worktree new PATH -b BRANCH --from REF`: it links the
toolchain, stages the executables and Mac SDK, adopts receipt-matching
objects and delinks the new tree's own claims, so `homm3 build --fast`
equals a full build at once. Inside a
worktree `homm3` uses that checkout even when `HOMM3_DIR` names another.
Remove a clean one with `homm3 worktree remove PATH`.
A full `homm3 build` is available when explicitly requested for a broader
checkpoint; it is not a prerequisite for publishing a matching improvement.
It is Windows-only (VC6 compile, retail delink, ledger, gates, README);
`--data` adds byte accounting.

When an interface recovery changes a compared symbol name, compile its owning
TU and refresh targets with `homm3 delink --unit <TU>`; repeat `--unit` for
multiple owners. This retains shared-header claim resolution while skipping
the global label self-test and completeness gate during ordinary matching.
Then compare the affected TUs with the usual fast build.

## Byte-matching evidence: DC source layout as well as statements

When byte matching a non-exact function, **inspect its source-line layout before
speculative rewrites.** The broad Mac helper sweep above uses Mac calls and body
shape first; it does not require a Dreamcast dossier for each restored helper.
Recorded line positions, observed span lengths, internal gaps and their lengths,
repeated attributions, and source-file switches all help reveal its approximate
source shape. Read these alongside signatures, locals/lifetimes, scopes, helper
calls, and statement order. Even apparently empty space can inform an educated
guess about the original source.

`homm3 dreamcast lines <selector>` exposes that layout; `lines --module <TU>`
and `lines --all` extend it across the corpus. `show` accepts repeated selectors
and modules, and `show`/`structure` include the same line-layout evidence.

**Observations support hypotheses; they do not recover missing text.** A gap
can contain empty lines, comments, declarations, braces, or optimized/release-
elided operations. Observed spans are not total function line counts: inline
attributions can extend them, boundaries can be borrowed, and trailing lines
are unknown. Do not pad C++ with blank lines or invent assertions to satisfy a
count. Do not compare this DC shape with MSVC `/Z7` source structure or require
equal line counts. Test each meaningful hypothesis against retail VC6 output.

## Matching loop

When byte matching a non-exact game function with a Dreamcast counterpart, run
this evidence pass **before speculative C++ rewrites**. It is not a prerequisite
for the broad Mac helper sweep:

```sh
homm3 dreamcast show 0x00524dd0
homm3 dreamcast lines 0x00524dd0
homm3 dreamcast asm 0x00524dd0 --blocks
homm3 dreamcast inline-clues 0x00524dd0
homm3 dreamcast audit 0x00524dd0
homm3 sema diff 0x00524dd0 --summary
homm3 sema diff 0x00524dd0 --structure
homm3 sema diff 0x00524dd0 --source
```

`homm3 evidence 0x00524dd0` runs the same pass in one process, adding
`mac show`/`disasm`/`calls` when a Mac pair is claimed. It accepts several
selectors, `--only`/`--skip` sections or groups, `--json`, and `--out DIR` to
write each section to its own file. `dreamcast asm` and `inline-clues` also
take several selectors.

For a paired Mac reference, inspect `homm3 mac show <Windows-VA>` and
`homm3 mac disasm <Windows-VA>`. Compile the same ordinary source with
CodeWarrior when that tests a source hypothesis; use `homm3 mac shape` and
call reports without requiring complete Mac linking. Masked shape agreement
is not an exact-byte verdict and does not prove global or callee identities.
Existing `homm3 mac diff` results may provide additional evidence when already
available, but unavailable Mac data is not a blocker for Windows matching.

Do not spend matching cycles adding data, literal, TOC or function-descriptor
manifests under `config/mac/data` or `config/mac/function_descriptors`, or
chasing independent Mac exact scores. Use `MAC_ADDRESS` for function pairing;
retain canonical helpers and pursue Windows retail matches. Existing optional
Mac linking inventories are not a required work queue.

`homm3 mac calls <Windows-VA>` compares call sites and ordered targets.
Indirect calls through the reviewed Mac glue remain explicitly unknown;
equal aggregate counts do not prove a matching helper/inlining decision.
Mac scoring is a separate, occasional check outside `homm3 build`:
`homm3 mac build <TU>` scores that TU's pairs from its full-TU CodeWarrior
object without checkpointing. `homm3 mac build` without units gates every
currently scored Mac pair against its preceding Mac CUR, refuses loss of a
previously available comparison, and banks the Mac ledger. Preserve Mac
score while matching Windows. A proven move to a higher-level canonical helper
may lower Mac temporarily; document that one checkpoint on the function's
`MAC_ADDRESS` line with
`// MAC_ABSTRACTION_FROM(tokens1:<old-hash>,<old-cur>): <specific reason>`.
The old hash and score must match the preceding ledger, so this cannot waive
later regressions. A unit's reviewed CodeWarrior profile change lowers only
unchanged-source rows (`config/mac/match_profiles.tsv` records the flags). Unit-selected Mac builds report scores without checkpointing.
A pair is a source `MAC_ADDRESS` claim whose body the unit's full-TU
CodeWarrior object (`ninja mac:<unit>`) emits; `homm3 mac build` scores it.
Follow the [Mac tooling guide](docs/tooling/mac-matching-roadmap.md) to add
a claim. Do not duplicate game bodies in Mac declaration headers.

Use `homm3 dreamcast find NAME` to locate counterparts. Selectors also accept
unambiguous names, `module.obj:0xOFF`, and `dc:0xOFF`. `show` gives the dossier;
`asm --blocks` exposes source-line groups, lexical scopes, and basic blocks.

Form hypotheses from recovered signatures, locals/lifetimes, scopes, statement
order, helper/accessor calls, and constructor/destructor/RAII boundaries. Then
check the candidate against retail with VC6. `--structure` compares candidate
and retail CFGs. `--source` labels **candidate** statements using a separate `/Z7`
object whose function bytes are verified against the matching object; start at
the first `!!` statement. Those labels do not recover retail source semantics.

For large dispatchers, inspect the current arm. Ranges are function-local and
end-exclusive; use separate offsets when candidate and retail have shifted:

```sh
homm3 sema diff 0x0059fe30 --base-range +0xb90:+0xc60 \
  --target-range +0xc00:+0xcdc --structure
```

Dreamcast supplies positive source evidence, not a second byte target. Missing
statements or empty `inline-clues` do not prove absence in retail; an emitted
standalone helper does not disprove an inline copy. Do not compare SH4 shape with
candidate `/Z7` shape, build regex rosters/automated source-structure comparators,
or demand equal instruction, block, call, statement, local, or scope counts.
See [docs/matching/dc-line-tables.md](docs/matching/dc-line-tables.md) for interpretation.

`dreamcast audit` checks positive typed declarations and named source-call
anchors against the authored Clang AST. It reports cv/ref layers, array/base
types, member qualifiers, helper calls and unambiguous source-order leads;
this is not an SH4-versus-C++ structure comparison. Review each finding with
retail evidence, restore supported facts, then rerun the audit and VC6 build.
Keep justified platform differences in owning source comments. Coverage gaps
are not zero differences: missing names, unsupported types and Clang errors
remain explicit. See [docs/matching/source-facts.md](docs/matching/source-facts.md).

**Target CUR (standing rule, 2026-12-11).** The score goal is CUR 100% for
every function: the bytes the current tree actually compiles, not the MAX a
function once reached for its source. A CUR dip on a function whose own source
did not change (period-64 handle flips, inline budgets, symbol numbering,
register or stack-bin tie-breaks moved by an edit elsewhere in the TU) is real
work, not noise. Name the state the compiler needs with the state oracle
(`homm3 vc6 states <VA> --knob handles|phase|inline|rotate|color|priority|bins|addr|linkage|heap`,
[docs/vc6/state-oracle.md](docs/vc6/state-oracle.md)), then find the natural
source that lands there: Complete's source is the Chinese SoD 3.1 `/Od /ZI`
build's source plus changes, so compare the TU's other functions and its
headers' inline bodies with the `/Od` bodies (`homm3 odbuild diff|ours|sites`),
look for declarations and helpers SoD's objects reference and ours lack (or that
we invented), and check include sets and order against native evidence. Do not
add padding declarations, dummy source, moved declarations or split headers
only to steer the state. When no natural source is found, a lever is accepted
only if it makes the function exactly 100%, and then it is flagged
(`// FLAGGED FOR CLEANUP (accepted for 100%): ...` plus a row in
[docs/cleanup/levers.md](docs/cleanup/levers.md)). Never drop another function
of the TU while fixing one. MAX and HIST remain the history of peaks; a source
edit that lowers a function's own MAX still needs a justification.

Reject Dreamcast shape only when retail semantics, ABI, layout, or CFG contradict
it. A lower similarity score is insufficient. Preserve proven classes, interfaces,
helpers, and scopes through temporary score dips, including header/TU collateral;
measure that collateral and keep prior peaks in max/history. Score dips are
observational, not build failures. `homm3 status check` reports source-edit
MAX drops as RESET when CUR held against the banked snapshot, CHANGED-CUR
when it moved, or MISSING when the body vanished. For a specifically requested
baseline investigation, `homm3 status check --baseline-ref REF` compares a lane
with main; this is not a routine matching or integration step.
`homm3 status merge-baseline` merges a conflicted ledger three ways during
rebase; review its result before staging. Query scores with `homm3 status
functions --unit TU --non-exact [--va ADDR] [--json]` and compare them with
`homm3 status diff --against REF|FILE` (`status snapshot FILE` saves a
point) instead of parsing `report.json`. The invariant is CUR <= MAX <= HIST:
MAX is monotone for an unchanged function hash, a proven edit resets MAX to
CUR, and HIST retains the
all-time peak. A MAX or HIST above CUR is a lead for the state CUR lost:
`homm3 status hist-gap [--exact]` lists rows whose HIST exceeds MAX with the
ledger commits that last banked the peak and first banked it lower, and
`homm3 status last-exact SELECTOR --diff` diffs a function's definition at its
last exact commit against the working tree.

## Experiment lifetime

The routine matching loop is evidence, C++, VC6 and retail comparison. Do not
create or run a per-function mock behavior suite as a matching requirement.
Resolve semantic questions using native evidence and the targeted compiler
comparison; agreement with a mock is not proof of a retail match.

Keep regression tests for tooling contracts such as cache freshness, symbol and
relocation pairing, score accounting, source ownership and search rendering.
Tooling tests belong to separately scoped tooling work, not ordinary function
matching. Preserve the search driver's built-in baseline/reproduction controls
when using it; do not add standalone validation passes to the matching loop.

Keep one-off search manifests, generators, snapshots and diagnostic fixtures in
ignored `build/`, alongside the JSON source-family results. Prefer JSON axes and
options; use temporary Python when it helps author them. Commit recovered C++,
concise evidence and reusable tooling, not a new script for every search batch.

Per-function behavioral fixtures are disposable even while a match is unfinished.
Retire existing search generators when all their targets reach MAX 100% for the
current implementation. Git history is the archive. Keep a shared experiment
only while an unfinished target needs it: an exact helper can still support a
search for an unfinished caller. HIST 100% alone does not establish completion.
Remove obsolete imports and command references with retired experiments.

## Holista for hard cases

For difficult matching plateaus, use the repository's
[Holista skill](.agents/skills/holista/SKILL.md). Pair the primary matcher, who
owns experiments and adoption, with a second worker named Holista, who proposes
coherent C++ as the original developers might have written it. Look for expanded
helper patterns and natural declaration, statement, loop, and lifetime structure.
Short temporary lifetimes and stack reuse are clues to inlined helpers and
returned objects. Challenge artificial caller blocks even in exact functions;
recover the canonical helper and its natural call sites, including nested
expansions. Braces added solely to reproduce stack reuse are diagnostics, not
recovered source.
Test related changes together: a temporary score or CFG drop can recover when
the complete source model is implemented. Keep those intermediate differences
distinct from contradictions of proven behavior, ABI, layout, or source facts;
the final implementation still requires retail verification.

## Helper boundaries and inlining

Use the [helper-placement skill](.agents/skills/helper-placement/SKILL.md) when
Mac body order or VC6 cross-TU expansion may locate a recovered helper body.
Mac xrefs identify callers but do not decide header versus source placement.
During the broad sweep, an unidentified original name or uncertain placement
does not veto a clear helper body and call. Put it in the best-supported
ordinary header or source file, then revise placement if later cross-TU or
source-order evidence warrants it.

During byte recovery after the Mac helper sweep, keep the recovered helper
calls. Do not replace them with direct fields, array indexing, or pasted
statements for a higher score. An outer helper may replace a call when its
implementation contains that recovered helper call; preserve the complete path.

When a mismatching block resembles a helper already implemented elsewhere,
treat a call to that helper as the leading source hypothesis. Compare its body
and cross-references with the Mac and retail callers, then test the call and
related caller structure under VC6. Try source-backed alternatives through a
temporary score dip before concluding the caller has reached a local limit.
Text lookups follow the native evidence, not a house spelling. The
unoptimized SoD 3.1 build proves `TTextResource::operator[]` is a separate
forwarder to `GetText` and that most callers went through it (188 sites
against 33 direct `GetText` calls); spell each call site the way that
evidence shows (`homm3 odbuild sites`), and keep `GetText` where it shows
`GetText` or shows nothing.

Preserve one canonical helper and its source calls. Preserve proven types and
inline qualifiers; choose a clear name where the original is unknown. Match
its retained retail body and each caller's call/expansion decision separately:

- A Dreamcast-proven `inline` stays `inline` even where retail calls it out of line.
- An ordinary helper auto-inlined by retail stays ordinary: expose its real body
  in the original TU and source order. Do not paste its body into the caller or
  add a false `inline` keyword.

A residual where the scratch registers are rotated by one step (EAX, ECX,
EDX) from some member load onward is usually a missing or extra inline
getter, not compiler state: an inlined getter's result takes EAX without
advancing VC6's register rotation. Confirm with `homm3 vc6 compile-m` (one
assembly means source) and see
[docs/vc6/regalloc.md, 3a-1](docs/vc6/regalloc.md#3a-1-an-inlined-getters-result-does-not-advance-the-rotation-2026-11-29).

Diagnose with `homm3 vc6 predict-inline <selector>` and inspect
the named call sequence, not aggregate call counts. Recover natural compiler state
through declarations, body visibility, source order, local lifetimes, meaningful
release-elided operations, and TU/PCH state. Do not manufacture alternate
declarations or dummy caller code to steer the inliner.

`#pragma inline_depth(0)` and `#pragma auto_inline(off)` are temporary diagnostics
only; inspect affected call sites and remove them before commit. Do not add
`INLINE_GATE`; existing inline-depth pins may only be removed.

A Dreamcast line gap alone does not prove an ASSERT/VERIFY/TRACE. Retain
`HOMM3_RELEASE_VERIFY(expression)` only for a meaningful recovered invariant
supported by line-table and codegen evidence. No self-assignments, unreachable
branches, dummy calls, or repeated expressions solely to change the inline budget.
Support retained VERIFYs and temporary inline-depth diagnoses with named caller,
callee and retail/Dreamcast evidence. Compare the removal or flattening variant
under VC6 to establish its effect; this does not require a mock behavior suite.

Record function-specific failed probes beside the function and reusable compiler
findings under [docs/vc6/](docs/vc6/README.md), without a separate chronological log.

## Matching data ownership

This decomp shows how the original code was, so a **proven original spelling
wins** over every convention below. That includes original case, Hungarian
prefixes and member styles such as `_m_pInBuf`. Spellings are proven by native
symbols: the Loki Linux editor `h3maped` (g++ 2.95 mangled names, `__PRETTY_FUNCTION__`
and assert strings), the Loki game, Dreamcast decorated and CodeView names, and
Mac symbols. VC6 codegen can depend on identifier spelling (behavior-catalog C12),
so refresh targets with `homm3 delink --unit` after a rename and compare each
function. Shared style and naming changes that depart from proven spellings
belong on `engine-complete-4.0`.

Where no original spelling is proven, preserve original semantic names where
evidence exists, preferring Dreamcast source names and using NH3API as a
fallback. Drop Hungarian type prefixes and normalize the semantic part of
project-owned identifiers to lowerCamelCase.
Use scope prefixes consistently: `m_` for instance data members, `s_` for static
data members, and `g_` for globals (including file-static globals). Locals,
parameters, and ordinary functions use lowerCamelCase without these prefixes.
For instance fields, `bShowTroopCount` becomes `m_showTroopCount`,
`disabled_frame` becomes `m_disabledFrame`, and `Text` becomes `m_text`.
Apply the convention throughout the code, updating declarations, definitions,
and uses together. A proven original spelling is used, not recorded: keep an
`Original: X` note only while our spelling still differs from X (an ABI
boundary, a collision, a Complete rework), and drop it once the code says X.
Do not invent
one or delay helper recovery when no spelling survives. Preserve required
external ABI spellings at their boundaries.

A definition's comment stands above its claim macros (`VA`, `VA_AT`,
`DC_ADDRESS`, `MAC_ADDRESS`, `VA_COMPGEN`, `DC_LOC`...), never between them and the
definition: comment, then claims, then definition. The build fails otherwise;
`homm3 claim-comments --fix` moves a misplaced comment up. A block with a
`DC_ADDRESS` ends with its generated `DC_LOC(line, size)` (Dreamcast source line
and observed span), the last line above the definition: run
`homm3 loc --write` after adding or changing a claim, and do not restate that
position in a comment.
Mark behaviour the source reproduces on purpose although it is wrong with a
comment that starts `Retail bug:` (one spelling, so `grep -rn "Retail bug"`
lists them all). Head restored code Complete's source had but retail never
runs with `Dead in retail (<why>; SoD 3.1 /Od 0xADDR, unconfirmed|confirmed
in Complete):`, `<why>` one of `never read`, `never called`, `never reached`,
`never used`, `redundant`, `debug build only` (drop the SoD part when only
retail shows it); an `OD_ADDRESS`-only definition or `#ifdef _DEBUG` block
needs one (a `debug build only` heading above a function covers its blocks).
`homm3 build --fast` checks the sources you changed, `homm3 claim-comments`
the whole tree. Record older behaviour Complete replaced, as a comment only,
under `SoD 3.1 (replaced in Complete):`. For Chinese localization, name
the Chinese build explicitly. Record each verified behavior difference in
[the version notes](docs/versions/sod-3.1-chs.md) in the same commit, with
the affected input, both outcomes and the supporting addresses. Check the
English SoD builds before attributing a difference to a version change.
Keep uncertain attribution explicit.
`homm3 clean` keeps these notes and the comments that explain the game and
drops evidence: put evidence (addresses, scores, probes, Mac/DC citations)
in its own paragraph, optionally opened with `Evidence:`, and write behaviour
as "the game" or "the editor" does it, not "retail".

A type is `bool` where a native decorated name says so (Dreamcast `_N`, Loki
`b`), and a `bool` receives `true`/`false`, not `1`/`0` or `TRUE`/`FALSE`;
`homm3 bool-literals` reports both and `--fix` rewrites them
([docs/cleanup/bool-literals.md](docs/cleanup/bool-literals.md)).

Source annotations own names; build regenerates labels. Do not maintain a second
symbol ledger. `config/` contains hand-admitted retail inventories and manifests.
Keep `vendor/` pristine, except `vendor/victor-4.11/`, whose sources are
reconstructed from the retail objects (see its README). zlib's
address-to-symbol mapping belongs in `config/retail/zlib-map.tsv`.

## Rust code

These rules apply to every change in `tools/` (the Rust crates, the random
map generator among them):

- **State transitions over stored boolean flags.** A value's phase is its
  type or an enum variant, and a step consumes one state and returns the next.
  Do not keep `bool` fields (`placed`, `connected`, `done`) that must agree
  with other fields or with the order of calls.
- **Parse, don't validate.** Turn raw input (map and template bytes, packs,
  command-line requests) into types that carry the guarantee once, at the
  boundary. Inner code takes those types and does not check again or return
  errors for cases the parsed type already excludes.
- **Make illegal states unrepresentable.** Use enums with data instead of
  combinations of `Option`s and flags, newtypes for identifiers, coordinates
  and indices with checked constructors, and fixed-size or non-empty types
  where the shape is fixed.
- **Draw the geometry.** Code that works on something visual (zones, borders,
  connections, paths, placement masks, object footprints, guard positions,
  water and islands, map cells) carries a small comment diagram of the shape it
  handles, in plain 7-bit ASCII (`+ - | . # @`, no Unicode box drawing).
- **Do not over-abstract.** No trait with a single implementation, no
  generic parameter, builder or layer without at least two real users. Prefer
  concrete types and plain functions; a new type exists because it carries an
  invariant, not for symmetry.
