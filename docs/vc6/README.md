# VC6 compiler reference

These models come from the pinned compiler binaries and experiments compiled
with them. Predictions are hypotheses; the retail comparison using VC6 SP3 under
Wine remains the verdict. Do not use leaked compiler source as evidence.

| Topic | Reference |
| --- | --- |
| Compiler binary map and labels | [C2 atlas](c2-atlas.md) |
| Runtime libraries and linking | [Runtime link](runtime-link.md) |
| Driver options and compiler passes | [Driver passes](driver-passes.md) |
| Intermediate language | [IL format](il-format.md) |
| Line numbers in the intermediate code (why deleting comments moves functions) | [Line records](line-records.md) |
| Inlining | [Inliner](inliner.md), [inline-wall solver](inline-solver.md), [optimization scope](optimization-scope.md) |
| Forwarding overload or default arguments (inline cost and site count) | [Inliner](inliner.md#a-forwarding-overload-is-not-a-default-argument-2026-12-04), [sweep](pattern-sweeps.md#default-arguments-and-overload-sets-2026-12-04) |
| Why unchanged functions change (overview) | [Instability findings](instability-findings.md) |
| Global optimizer phase flag (first-function effect) | [Phase flag](phase-flag.md) |
| Period-64 declaration-count effect | [Handle period](handle-period.md), [measured offset windows](handle-offsets.md) |
| Order of an object's external references (import and library pull order) | [External order](external-order.md) |
| Which functions a source edit moves (predictor) | [State impact](state-impact.md) |
| Register allocation | [Register allocator](regalloc.md), [handle order](handle-order.md) |
| Control flow and object lifetimes | [Control flow](control-flow.md), [EH cleanup](eh-cleanup.md) |
| Candidate debug information | [Debug lines](debug-lines.md) |
| Variadic member functions | [Variadic members](variadic-members.md) |
| Global and static data placement | [Data layout](data-layout.md) |
| Anonymous-namespace names and compile times | [Anonymous namespaces](anonymous-namespace-names.md) |
| Order of RTTI groups and per-class function batches; fixed compile spellings | [Emission order](emission-order.md) |
| Compiler generation comparison | [RTM generation](rtm-generation.md) |
| Which compiler state reproduces retail (handles, phase, inline budget, scratch rotation, coloring order and priority, C1XX heap) | [State oracle](state-oracle.md) |
| Compiler instrumentation | [Shim](shim.md), [state unrelated edits disturb](unstable-state.md), [decision forcing](decision-forcing.md), [context variants](context-variants.md) |
| Known compiler behavior | [Behavior catalog](behavior-catalog.md) |
| Image-wide mechanism sweeps and profile controls | [Pattern sweeps](pattern-sweeps.md) |
| Victor library compiler findings | [Victor](victor-library.md) |

For experiments, see [source families](source-families.md),
[source hypotheses](../matching/source-hypotheses.md) and
[TU state sweeps](tu-state-sweep.md). Keep generated results under `build/`.

**Scratch registers one step off (EAX/ECX/EDX rotated) from some instruction
onward** usually mean a member that retail reads through an inlined getter and
the candidate reads directly, or the reverse. See
[regalloc 3a-1](regalloc.md#3a-1-an-inlined-getters-result-does-not-advance-the-rotation-2026-11-29).
Check `homm3 vc6 compile-m UNIT --score` first: one assembly (`M=1`) means the
cause is in the source, not in declaration-count state.

`homm3 sema diff --asm` also masks every literal, so a wrong constant or field
offset reads as "identical asm". `--why-bytes` shows the first such byte
difference.

`homm3 sema diff --asm` masks stack-slot displacements. A 99.98% byte result
can therefore show identical masked assembly and CFG while two locals occupy
the opposite stack slots. In `game::LoadMinePool` at 0x004b9340, raw base and
target COFF disassembly showed the signed guard bytes swapped at `[ebp-1]` and
`[ebp-2]`; `--why-bytes` reported the first alignment as a missing instruction.
Inspect the raw normalized objects for this specific residual before changing
control flow or inventing an operation.

Recovered source models and cleanup audits live in
[working on a function](../../README.md#working-on-a-function); outstanding work lives in
[todos](../todos/).
