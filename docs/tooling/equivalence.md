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
homm3 verify equivalence --report              # docs/matching/equivalence.md from the ledger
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
predicate or the callee, or when one side's branch condition is constant and
the other's is a narrow equality of an unconstrained entry value (a byte
loaded from the caller's memory) with a constant, so some input takes the
other path. A symbol difference counts only when both names have an identity
of their own: a retail data address, a callee whose body this tree built (so
an ICF twin is already folded), or a literal named by its contents. A name
with none (a static our object spells differently from the target's label,
or a callee whose unit is not built) may be the same entity, so the verdict
is `unknown` and the detail says so. Every other shortfall is `unknown`. A
false `equivalent` is the one outcome the tool is built to avoid.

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
     the bytes pushed since the previous call, not counting callee-saved
     saves or an exception registration record. That last one is an
     assumption, checked against every join and return;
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
| instruction choice | `xor r,r` and `mov r,0` both yield the constant 0. The flags are separate per-bit locations, so a `xor` that rewrites flags someone reads still fails. `lea` and `add` give the same linear form. `test r,r` and `cmp r,0` give the same predicates. `movzx`, `and 0xff` and `xor r,r; mov rl,v` give the same value. A 32-bit equality of a zero- or sign-extended narrow value with a constant is the narrow equality when the constant is in the extension's range and false otherwise, so `movsx; cmp r,1`, `movzx; cmp r,1` and `cmp byte,1` agree, while `movsx; cmp r,-1` and `movzx; cmp r,-1` do not. |
| identical callees | The linker folds byte-identical COMDATs (/OPT:ICF), so retail may name a twin (`SRandom` was folded into `Random`). Callees whose candidate bodies are identical (bytes with relocation fields masked, and every relocation equal) are treated as one function. |
| escaped frame objects | An object whose address leaves the frame becomes memory: an exception registration record (exactly its 16 bytes), a pushed or passed pointer, a string operation, an indexed access. Without a size its range runs at most to the next callee-saved save slot, exception record or the return address. A per-object translation from our layout to retail's is learned only from mismatches explained purely by frame offsets, after a first guess that pairs the objects in the order their addresses escape. It must keep the translated objects disjoint. In the cross-side run every escaped object lives in a separate address space (far below the frame) on both sides, retail's at its own offsets and ours translated, so a translated object never meets one of our plain slots. The stack pointer itself is never translated. In a verdict's terms an address of `esp0() - 0x1fff....` is such an object. |
| typed frame objects | When a proof of an EBP-frame function fails, our side's named locals are read from a parallel VC6 `/Z7` compile of the unit (`homm3.equiv.frame`: `S_BPREL32` records and `.debug$T` sizes, used only when the debug object's code for the function is byte-identical). An escaped local is then exactly its object (the union of the locals that overlap it, where scopes share slots), so the plain slots beside it stay in the bijection. Retail's escaped objects take the translated extent of ours: a callee reaches the same bytes from the same pointer on both sides, and in our program those bytes lie inside our object. The verdict lists this as the assumption `escaped frame objects bounded by our debug information (no access beyond them)`. Temporaries have no record and keep the conservative extent. |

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
- the verdict, the rewrites used, where the proof stopped, and the detail;
- for an undecided pair, whole-body `leads` (`homm3.equiv.survey`): the
  called functions, referenced symbols and non-stack constants that only one
  side has. A proof stops at its first unexplained block, so these say where
  else to read; they are never a verdict.

`--report` renders `docs/matching/equivalence.md` from the ledger and the
banked scores: per-image counts of proven, not proven and behaviour
difference, the behaviour differences first, the unproven rows with leads,
then every non-exact function.

`--check` fails when a row is stale: either body changed, or the prover
version moved on. A row covers its function's free-text "register residue"
claim. `config/matching/parked.tsv` stays as it is, and `--parked` lists its
rows with their verdict.

## The negative gate

`--gate` takes each control in `config/matching/equivalence-gate.tsv`: a real
function pair the prover calls `equivalent`. It injects ten behaviour changes
into our body and requires every mutant to be rejected:

| mutation | change |
|---|---|
| `constant` | a call argument `push imm8` gets another value |
| `compare-constant` | `cmp r/m, imm8` read by a branch compares another value |
| `condition` | the first conditional branch tests the opposite condition |
| `swap-operands` | `cmp a, b` read by an ordered branch becomes `cmp b, a` |
| `drop-call` | a direct call without stack arguments becomes NOPs |
| `drop-store` | a store through a non-frame base becomes NOPs |
| `wrong-callee` | a direct call reaches another function with the same signature |
| `memory-operand` | a store writes the neighbouring field |
| `store-load-reorder` | a store moves across a load through another base that may alias it |
| `rename-across-clobber` | a store after a call is addressed through ECX, which the call clobbered |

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
