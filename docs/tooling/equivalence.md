# Behavioural equivalence of non-exact functions

`homm3 verify equivalence` proves that a non-exact function's compiled body
behaves exactly like retail's, or finds the first real difference. A byte
residue of register choice, stack slots, operand order or scheduling is
compiler noise only if this proof goes through. A near match can hide a real
bug: other decompilations found logic bugs under 79% to 99% byte matches. An
`equivalent` verdict is never counted as exact. The README reports it as a
separate number.

```sh
homm3 verify equivalence                       # banked non-exact functions of the image
homm3 verify equivalence --unit campaignbrief  # one unit
homm3 verify equivalence UpdateAllyEnemyFlags  # substring selector
homm3 --image h3maped verify equivalence --write   # refresh the ledger rows
homm3 verify equivalence --every-image --write
homm3 verify equivalence --check               # fail on stale ledger rows
homm3 verify equivalence --gate                # negative fixtures must all be rejected
homm3 verify equivalence --parked              # parked.tsv rows with their verdict
```

Inputs are the image's normalized comparison objects, the ones objdiff
scores. Their relocations are paired by name, so a symbol on our side and on
retail's side is the same entity exactly when objdiff thinks so. Build the
unit first (`homm3 build --fast UNIT`).

## Verdicts

| verdict | meaning |
|---|---|
| `equivalent` | Every path of our body does what retail's does. The row lists the rewrites the proof needed and the assumptions it made. |
| `different` | The first unexplained instruction pair, and what changes: a constant, a symbol or call target, a branch condition, a call count, a return. Each one needs a source review (see below). |
| `unknown` | The model ran out, and the row says where. This is not evidence either way. |

`different` is reported only when the unmatched effect, condition or value
has the same shape on both sides and differs only in constants, symbols, the
predicate or the callee. Every other shortfall is `unknown`. A false
`equivalent` is the one outcome the tool is built to avoid.

## How the proof works

The prover is a translation validator: symbolic simulation with a cut point
at every basic block (`scripts/homm3/equiv/`).

1. **Decode** both bodies by recursive descent. Relocated fields become
   symbols, and same-function jump tables become ordered switch targets.
   Blocks that hold nothing but `jmp L` are layout glue and forward to `L`.
   Straight-line chains are merged.
2. **Per-side pass.** One run over each CFG with opaque block-entry values
   settles:
   - the stack depth at every block;
   - each call's arguments and callee-pop amount, from the demangled
     signature, else the callee's own retail `ret N`, else (indirect calls)
     the bytes pushed since the previous call. That last one is an assumption,
     checked against every join and return;
   - per-side constants, frame addresses and callee-saved values carried
     across blocks;
   - frame escapes;
   - that every `ret` restores EBX/ESI/EDI/EBP and balances the stack;
   - liveness of registers, flag bits and frame bytes.
3. **Cross-side simulation.** The entry blocks are paired. For a pair of
   blocks, every mapped pair of live-in locations gets one shared fresh value.
   Both blocks are executed into canonical terms. The pair must agree on:
   - **terminators**: conditions identical, or negated with the successors
     swapped; switch indices identical; `ret N` identical;
   - **memory effects** (stores and calls): the same multiset, in an order
     that differs only between effects that cannot conflict;
   - **returns**: the registers the function's return type hands back, and
     the x87 stack;
   - **edges**: for every successor pair, a bijection between live-in
     locations whose outgoing values are identical terms. A pair met again
     must satisfy the bijection it already has. That inductive check is what
     makes the result hold for loops.

   Finally, every instruction of both sides must have been executed and
   compared. A coverage assertion turns any skipped instruction into
   `unknown`.

### The rewrites and why each is sound

| rewrite | how it is checked |
|---|---|
| register renaming | The per-edge bijection is between *locations*, so a value may live in a different register on each side. It is not per instruction: a value must be identical on every incoming edge. Calls clobber EAX/ECX/EDX and the flags (their values become call-result terms). Callee-saved registers are preserved on each side, and their entry values are one shared token that is never compared as data. `this` (ECX), fastcall EDX and stack arguments are the same physical inputs on both sides at the entry and at every call. |
| stack-slot bijection | Frame slots are byte locations named by their offset from the entry ESP, so mixed-size accesses compose (`join`/`byte`). Slots enter the same bijection as registers. A slot whose address escapes is memory instead (see below). |
| commutative operands | Integer `add`/`sub`/`inc`/`dec`/`neg`/`lea`/shift-by-constant/`imul`-by-constant are one linear form modulo 2^32. `and`/`or`/`xor`/`mul` are flattened and sorted. `sub`, shifts, divides and everything else keep operand order. |
| mirrored compares | Predicates have one orientation: `gt(a,b)` is `lt(b,a)`, `not lt(a,b)` is `le(b,a)`, and 32-bit equality is `eq0(a-b)`. So `cmp a,b; jl` equals `cmp b,a; jg`. Signed and unsigned predicates never mix. |
| reordering | Within a block, values are terms, so independent instructions commute by construction. A load is `load(addr, size, mem0, deps)`, where `deps` is the set of earlier same-block effects that may alias it. Aliasing is ruled out only for: the same base with disjoint offsets, distinct global symbols, or frame against global. Everything else, calls included, may alias. |
| instruction choice | `xor r,r` and `mov r,0` both yield the constant 0. The flags are separate per-bit locations, so a `xor` that rewrites flags someone reads still fails. `lea` and `add` give the same linear form. `test r,r` and `cmp r,0` give the same predicates. `movzx` and `and 0xff` give the same value. |
| identical callees | The linker folds byte-identical COMDATs (/OPT:ICF), so retail may name a twin (`SRandom` was folded into `Random`). Callees whose candidate bodies are identical (bytes with relocation fields masked, and every relocation equal) are treated as one function. |
| escaped frame objects | An object whose address leaves the frame becomes memory: an exception registration record (exactly its 16 bytes), a pushed or passed pointer, a string operation, an indexed access. Its range runs at most to the next callee-saved save slot, exception record or the return address. A per-object translation from our layout to retail's is learned only from mismatches explained purely by frame offsets. It must keep the translated objects disjoint, and it is applied to every frame address our side computes. |

Floating point is never reassociated. The x87 stack is a value stack, and
only two-operand `fadd`/`fmul` commute (exact in IEEE). Every assumption a
proof needed is listed with its verdict, for example `an indirect callee pops
the bytes pushed since the previous call` or an escaped-frame renaming.

## The ledger

`config/matching/equivalence.tsv` is generated by `--write`. It has one row
per function, holding:

- both bodies' hashes (`body1:`): the bytes with relocation fields masked, plus
  each relocation's site, type, target and addend, as the scorer compares
  them;
- the prover version;
- the verdict, the rewrites used, where the proof stopped, and the detail.

`--check` fails when a row is stale: either body changed, or the prover
version moved on. A row covers its function's free-text "register residue"
claim. `config/matching/parked.tsv` stays as it is, and `--parked` lists its
rows with their verdict.

## The negative gate

`--gate` takes each control in `config/matching/equivalence-gate.tsv`: a real
function pair the prover calls `equivalent`. It injects six behaviour changes
into our body and requires every mutant to be rejected:

- a changed call argument;
- an inverted branch;
- a dropped call;
- a store to the neighbouring field;
- a store moved across a load through another base register that may alias it;
- a store addressed through a register the preceding call clobbered.

Each site is the first instruction of the body that fits, so fixtures survive
source edits. The gate fails on any accepted mutant, on fewer than three live
controls, or when a mutation finds no site. `homm3.equiv.test_gate` runs it
when the comparison objects exist. `homm3.equiv.test_equiv` covers every
rewrite and its unsound neighbours on synthetic sequences.

## Reviewing a `different`

Read the source and the native evidence for the named instruction.

- **Real behaviour difference.** Fix the source. The fix must keep or raise
  the function's score.
- **The fix lowers the score.** The behaviour is retail's. Record a
  `Retail bug:` note and keep the source.
- **Modelling gap in the tool.** Improve the rewrite and add a test.
