# The VC6 /Ob2 inliner — the reverse-engineered decision rule

The `/Ob2` auto-inline decision of the pinned back end, read out of the
binary: **C2.DLL 12.00.8447** (sha256 gated by `_toolchain.PINNED`, image
base `0x10700000`; all addresses below are image-relative rvas). Phase 3 of
the `vc6` area: this document is the model spec + address ledger + validation
record; the executable model is `predict()` in
`scripts/homm3/vc6/inline_model.py` (`--predict --selftest` replays the
validation), and the Ghidra-side queries that produced the evidence are
`scripts/homm3/vc6/ghidra_scripts/inline_probe.py` (read-only over the
persisted `build/re/vc6/` atlas project; `dump` / `refs` / `callers`).

Provenance: binary-only RE of our own pinned compiler + oracle compiles with
that same compiler (behavior-catalog method). No external source consulted.
Shape per the homm2 `od-stack-layout.md` doctrine: methodology, ledger,
validated predictor, and what the model does NOT cover, in one place.

## 0. The headline: the STL-inline verdict

> **CORRECTED 2026-08-19 — the ~65% figure below was a measuring artifact and
> the `game::Load` example was backwards.** `predict-inline` compared the two
> sides' call multisets BY SYMBOL NAME, and the sides do not name a callee the
> same way: our obj emits the real mangled symbol, the delinked target carries
> the synth-PDB label for anything unclaimed (`sub_f6570`,
> `game_8a310_sub09_d4aa0`, `hero_load`, `exe_new`). Every such call booked
> twice — an under-inline on our side and an over-inline on retail's — and
> because `_route` puts the inliner upstream of registers and blocks, the
> phantom buried the true diagnosis. With the names paired off
> (`inline_model.divergence`, negative controls in `test_inline_names.py`) the
> inliner class falls from **135 of 211 plateaus to 46**, and
> **register-homing (108) is the dominant class**, not the inliner.
>
> `game::Load` measured again with names resolved: 92 out-of-line calls
> against retail's 80, of which **30 pair off by name**. What actually
> survives is three rows — `~NewSMapHeader` 2 vs 1, `IsLocalHuman` 0 vs 1, and
> `_Tidy` **38 vs 39**. Retail calls `_Tidy` *more often than we do*; the
> claim below that "retail inlines 37 `_Tidy` … our compile emits them all as
> calls" is the opposite of what the objects say, and the 5 `vector::insert`
> it cites are `game_8a310_sub09_d4aa0` under another name. The §E6 standalone
> experiment is untouched by this — it never used the multiset comparison —
> so the budget-dynamics mechanism stands; only its claimed REACH was inflated.

The plateau diagnoser found ~65% of the residual walls are inline
divergence dominated by STL (`game::Load`: retail inlines 37
`basic_string::_Tidy`, 5 `vector::insert`, `size`/`erase` and small dtors —
our compile emits them all as calls). **Verdict: this is a C2 budget-dynamics
divergence, not a front-end marking or header difference.** Proven standalone
(E6 below): with the SAME pinned toolchain and the SAME `<string>`, `_Tidy`
flips from fully-inlined to fully-called purely as a function of the
*caller's* front-end size estimate and the number of candidate sites:

| caller | `_Tidy` sites | `_Tidy` out-of-line |
|---|---|---|
| 1 string local, no padding | 2 | 0 (all inlined) |
| 12 string locals | 24 | 23 |
| 24 string locals | 48 | 47 |
| 12 string locals + 300 pad statements | 24 | **0 (all inlined)** |

Mechanism (§2): the per-caller budget is `clamp(2 × caller_cb, 1000, 35000)`
where `caller_cb` is the **front end's size estimate of the caller itself**,
and the budget handed to nested (depth-2) expansions is the remaining budget
**divided by the number of candidate sites still ahead**. A big caller gets a
big budget; a small caller with many sites starves every nested `_Tidy`.

Matcher guidance:

* **Under-inlined STL in a big caller means the caller reconstruction is
  lighter than retail's source.** Retail's `game::Load` presents a large
  `cb` → budget up to 35000 → everything small inlines. Our partial/leaner
  reconstruction presents a small `cb` → the 1000 floor → everything starves.
  Finish the body; the inlining follows. Do not chase `_Tidy`/`vector`
  spellings, pragmas, or header variants — they are not the input.
* The budget depends on front-end statement mass (`cb`), not emitted
  bytes. Dead stores and other byte-inert statements can change `cb`; this
  is a **compiler diagnostic finding, not permission to add such statements
  to reconstructed source**. A budget-only probe may locate a threshold,
  but remove it after the experiment. A better score does not justify it.
  Recover the caller/callee declarations, body visibility and source order,
  local lifetimes, and meaningful operations supported by Dreamcast and
  retail evidence. Preserve proven helper boundaries through score dips.
* Retain `HOMM3_RELEASE_VERIFY(expression)` only for a meaningful recovered
  invariant supported by line-table and codegen evidence. A line gap alone
  does not prove an assertion. Do not retain dummy calls, self-assignments,
  repeated expressions, unreachable branches, or alternate declarations to
  change the inline budget. Every retained VERIFY and temporary inline-depth
  experiment needs a source comment naming caller, callee and retail/DC
  evidence, plus a negative control showing that flattening or de-inlining
  fails. Remove diagnostic pragmas before commit. The matching rules in
  [AGENTS.md](../../AGENTS.md#helper-boundaries-and-inlining) govern which
  source changes are admissible; the budget model only explains codegen.
* A15 ("leaf spelling is a global variable") now has a mechanism: a leaf's
  `cb` enters every caller's sequential budget arithmetic, so respelling a
  leaf re-decides inline structure at every call site in the image.
* Recover real accessor calls together with helper ownership. In the
  2026-09-09 combat-path family, removing a duplicate mark helper/pragma and
  three budget-only preamble extractions initially changed 87.9780% to
  60.0911%. Restoring the DC-attested flag, geometry, validity and cell
  accessor boundaries recovered 90.2669%, leaving every tracked sibling
  unchanged. The isolated dip was not evidence for inventing helper copies
  or abandoning the ordinary private methods. See the joint controls in
  [the union/pragma audit](../reconstruction/union-pragma-audit.md#shared-combat-helpers-and-drawing-callers).

* A cast between same-width types is a tuple of the caller. After
  `VictoryConditionStruct::playerWinner` became `char`, three
  `static_cast<signed char>` stores cost `CheckForArtifactWin` (0x5f1610)
  one conversion tuple each: cb 918 against 915, which left 64 instead of
  58 at `bitset::_Xran` and exchanged its two nested decisions (the string
  constructor, cost 61, expanded; `out_of_range`'s, cost 58, called;
  97.01%). When an unchanged function loses an inline decision after a
  member retype, check its casts against the member's new type before
  anything else.

## 1. Where the inliner lives (and why the atlas pointed one region over)

The C2 atlas anchors `inline.c` at `0x94521` (span `0x93c23`–`0x95e9f`).
That region turns out to be the **cold half**: C2.DLL 8447 is block-reordered
(BBT-style) — hot paths of many TUs are packed into the string-less front
region (`0x1000`–`0x6a9fc`), while each TU's anchored region keeps its cold
blocks and ICE sites. Concretely, `0x93f71` is two instructions —
`mov [0x107ac094],ecx; jmp 0x10719dea` — a cold stub jumping into the hot
driver at rva `0x19dea`. The working inliner is:

| function | rva | role |
|---|---|---|
| `inl_main` | `0x1994f` | per-function pass entry: budget init, calls the expander |
| `inl_expand` | `0x199fa` | the recursive sequential accept loop (the rule) |
| `inl_collect` | `0x1a27c` | candidate-site collector over the tuple stream |
| `inl_candidate_ok` | `0x16f04` | callee flag gate (bit 0x40 body-saved, /Ob mode, 0x200) |
| `inl_fetch_body` | `0x1b973` | fetch the callee's stored front-end tuple stream |
| `inl_veto` | `0x94964` | post-substitution size veto (cold; option-gated) |
| option-bit unpack | `0x1bd89` | per-invocation flags → `0xac0**` dword bits |
| budget clamp stub | `0x93d28` | `mov eax,0x88b8` — the 35000 cap (cold) |

<!-- c2-role: function 0x1994f inlinePass -->
<!-- c2-role: function 0x199fa expandInlineCalls -->
<!-- c2-role: function 0x1a27c collectInlineCandidates -->
<!-- c2-role: function 0x16f04 checkInlineCandidate -->
<!-- c2-role: function 0x1b973 fetchInlineBody -->
<!-- c2-role: function 0x94964 checkInlineSizeVeto -->

Correction to the atlas's §3 hunting list: the `.databe` cluster
`0xac094`–`0xac0d4` is **not** budget state — `0x1bd89` shows those dwords
are unpacked option BITS (`0xac094`=bit25, `0xac098`=derived, `0xac0a0`=bit18,
`0xac0b0`=bit23, `0xac0d4`=bit24, `0xac054`=bit21 = the `/Ob` auto-inline
enable). The real mutable state is one global (`0x9f234`, below) plus stack
locals of `0x199fa`.

## 2. The rule

All of it, byte-proven (ledger in §3), implemented 1:1 in `predict()`:

```
inline_pass(caller):                                   # 0x1994f
    running  = cb(caller)          # DAT_1079f234 := caller's IL size estimate
    budget   = 2 * cb(caller)
    if budget < 1000:  budget = 1000                   # floor
    if budget > 35000: budget = 35000                  # cap (0x93d28; NOT a bail)
    expand(caller_body, depth=1, budget)

expand(body, depth, budget) -> spent:                  # 0x199fa, recursive
    sites, n = collect(body)                           # 0x1a27c, tuple order,
    #   candidates only: flags&0x40 (body saved by C1XX), /Ob2-auto or
    #   inline/forceinline-marked, !(flags&0x200), cb < 1000 [DAT_10799280],
    #   recursion guard flags&0x10 unless inline_recursion (state & 0xf00);
    #   each site records the lexical #pragma inline_depth value (low byte
    #   of the opcode-0x1b8 state tuple)
    for k, site in sites:                              # n counts DOWN per site
        cb = int16(callee.cb)                          # SIGNED 16-bit (movsx)
        args_ok = arg-tuple count == formals + hidden  # 0x19f63; a mismatch
        #   clears ECX in cold 0x93d32 and FALLS THROUGH: it is tested only
        #   at 0x19faf, after the budget test below
        reject if depth > site.inline_depth            # 0x19f7c
        unless callee.forceinline (flags & 0x2000):    # 0x19f87
            reject if budget < cb and cb > 0x28        # 0x19f97 + 0x19a8a
            reject if running > 35000                  # 0x19f9f
        reject if not args_ok                          # 0x19faf (uncharged)
        if call_tuple.byte[0x12]:                      # 0x19fb7 -> 0x19ae0
            walk the call's statement; reject (uncharged, 0x93d62) at a
            class-0x12 tuple with opcode 0xde/0xdf/0x184 or an 0x1aa tuple
        on reject: C4710/C4714 if callee marked inline # 0x2c6/0x2ca
        # accept:
        unless forceinline:
            if cb > 0x28: budget -= cb                 # 0x19bac; cb<=40 is FREE
            running += cb                              # 0x19fec
        C4711 if callee NOT marked inline              # 0x2c7
        body' = fetch_stored_body(callee)              # 0x1b973
        spent' = expand(body', depth+1,
                        budget / (n - k))              # 0x1a0cc: idiv by the
        #                                                sites REMAINING (incl.
        #                                                current); trunc division
        # option bit23 clear (/O1): post-substitution veto 0x94964 may
        # revert the copy; the site's own cb charge is NOT refunded, but
        # its body's spending is never charged
        unless forceinline or vetoed:
            budget -= spent'; running += spent'        # 0x1a0f9-0x1a10a
    return budget0 - budget                            # 0x19a51-0x19a55
```

Consequences worth naming:

* **Sequential, positional exhaustion** (A9): the budget is spent in tuple
  order; the last sites lose. Confirmed to the instruction in E1/E5.
* **Nested budgets shrink fast**: `budget / sites-remaining` at every level.
  "Depth-2 stops" (A8/A10) are *not* a depth limit — they are this division.
  The depth check proper is the per-site `#pragma inline_depth` byte
  (default 8), which nothing in the corpus ever hits.
* **Small callees are free** (`cb <= 0x28`): inlined regardless of budget
  and site count (E2: 60/60), bounded only by `running <= 35000`.
* **The caller's own size RAISES its budget** — the single most
  counter-intuitive prediction, confirmed in E3: padding a caller flips
  rejected sites to expanded.
* **`cb` is a signed 16-bit field**: estimates past 32767 wrap negative and
  the budget collapses to the 1000 floor (E3 pad=4500).
* `DAT_1079f234` is *per-caller* running post-inline size (reset at pass
  entry), not a module accumulator.

## 3. Address ledger

| claim | rva | bytes / instruction |
|---|---|---|
| pass entry; `DAT_1079f234 := caller cb` | `0x19962` | `a3 34 f2 79 10` after `movsx eax, word [eax+0x6d]` (`0x1995e`) |
| budget = 2×cb | `0x19967` | `add eax,eax` |
| floor 1000 | `0x19969`/`0x19970` | `cmp eax,0x3e8` / `mov eax,0x3e8` |
| cap 35000 (cold clamp, not a bail) | `0x199da` → `0x93d28` | `cmp eax,0x88b8; jg` → `mov eax,0x88b8; jmp 0x10719975` |
| top call: depth=1, flag=0 | `0x19976`–`0x19986` | `mov edx,1; push 0; push eax; call 0x107199fa` |
| expander frame; depth stored | `0x19a08` | `mov [esp+0x28],edx` |
| collector call (&site-count out) | `0x19a2c`–`0x19a30` | `lea edx,[esp+0x28]; call 0x1071a27c` |
| per-site counter decrement | `0x19eb7`/`0x19ebe` | `dec edx; mov [esp+0x30],edx` |
| arg-count check | `0x19f59`–`0x19f6a` | `movsx edx,word [edi+0x6b]; add; cmp esi,edx` |
| arg-count mismatch falls through | `0x93d32` | `xor ecx,ecx; jmp 0x10719f70` (cold) |
| arg-count gate tested after the budget | `0x19faf` | `test ecx,ecx; jz 0x10719a94` |
| alternate substitution path | `0x19fb7`, `0x19ae0` | `mov al,[ebp+0x12]; test al,al; jnz` |
| statement-context refusal | `0x93d62` | `test [edi+0x73],0x2080` reached from `0x19b3e`/`0x93d4e`/`0x93d55` |
| depth vs site allowance | `0x19f70`–`0x19f7e` | `mov eax,[ebx+8]; and 0xff; cmp; jg reject` |
| forceinline bypass | `0x19f87` | `test ah,0x20` on `[edi+0x73]` |
| budget test (signed) | `0x19f8c`–`0x19f99` | `mov ax,[edi+0x6d]; movsx; cmp esi,edx; jl` |
| small-free escape | `0x19a8a` | `cmp ax,0x28; jle` (back to accept) |
| running cap | `0x19f9f` | `cmp dword [0x1079f234],0x88b8; jg reject` |
| budget charge iff cb>0x28 | `0x19fd6`–`0x19fde`, `0x19bac` | `cmp ax,0x28; jg` → subtract |
| running += cb | `0x19fec` | `add [0x1079f234],ecx` |
| C4710/C4714 (reject, marked) | `0x19a94`, pattern | `test [edi+0x73],0x2080` … `0x2c6 + (forceinline ? 4 : 0)` |
| C4711 (accept, unmarked) | via `0x93dd2` cold | warn id `0x2c7` |
| fetch stored body | `0x1a000` | `call 0x1071b973` |
| recursion: depth+1, budget/remaining | `0x1a0cc`–`0x1a0dd` | `mov eax,[esp+0x4c]; cdq; idiv [esp+0x34]; inc edx; call 0x107199fa` |
| spent charge after recursion | `0x1a0f9`–`0x1a10a` | `sub ecx,esi; add eax,esi` on budget slot + `0x9f234` |
| return spent | `0x19a51`–`0x19a55` | `mov eax,[esp+0x30]; sub eax,ecx` |
| collector: `#pragma inline_depth` state tuple | `0x1a27c` body | tuple class `0x16`, opcode `0x1b8` → carried word; site node `[2]` |
| collector: candidacy cb filter | `0x1a27c` body | `cb < DAT_10799280` unless option bit23 |
| `DAT_10799280` default 1000 | `0x7d6a7` (main.c) | `mov dword [0x10799280],0x3e8` |
| `DAT_10799280` = `16 << DAT_107ae244` | `0x681f1`–`0x68207` | 1000 only when `-vol` exceeds 6; the default 3 gives **128**. Option bit23 is clear under `/O1`, so map-editor callees at cb ≥ 128 are never candidates, `inline` or not (h3maped's artifact trace tests sites up to cb 110 and never reaches the 318-cb traits-row helper that the game's `/O2` trace admits) |
| candidate flag gate | `0x16f04` | flags&0x40 && (bit21 \|\| flags&0x2080) && !(sym+0x14&0x1400) && !(flags&0x200) |
| option-bit unpack | `0x1bd89` | bit21→`0xac054`, bit23→`0xac0b0`, bit24→`0xac0d4`, bit25→`0xac094` |
| post-substitution veto | `0x94964` | limit `(nargs+2) * DAT_107ae244`; classes `0x0c`:+1, `0x0e`/`0x12`:+2 |
| `DAT_107ae244` = 3 | `.databe` init | file bytes (no code writer) |
| cb/flags are FRONT-END fields | `0x1d23d` | `mov [ebp+0x6d],ax` — the only writer in the DLL, inside the IL symbol-record reader `0x1ce0b`; `0x1c8a3` is a varint reader over the IL FILE stream |

Symbol-record fields used (offsets on C2's symbol records): `+0x6d` int16
size estimate (`cb`), `+0x6b` int16 formal count, `+0x73` flag dword
(`0x40` body-saved/inline-eligible, `0x80` inline-declared, `0x200`
never-inline, `0x2000` `__forceinline`, `0x10` on-expansion-stack guard).

## 4. The cost input `cb` — the front end's IL tuple count

`cb` is **computed by C1XX and shipped in the IL**; C2 only compares it.
It is the number of IL tuples C1XX emitted for the function's body. Nothing
else enters it: not the emitted machine code, not the optimizer, not the
callees' bodies. Read out of the pinned C1XX.DLL 12.00.8472 (image base
`0x10400000`, rvas below; headless Ghidra plus capstone, binary untouched):

| claim | rva | instruction / data |
|---|---|---|
| `emitTuple(op, node)`: writes the opcode byte and the operands its format string names | `0x17042` | format table `[op*8 + 0x104beaac]` (`0x1708f`) |
| per-function tuple counter += 1, once per `emitTuple` call; the only incrementer | `0x17082`–`0x17089` | `mov ecx,[0x104dde7c]; inc ecx; mov [0x104dde7c],ecx` |
| body start zeroes the counter, then emits the leading info tuples (`0x1f`, `0x20`, `0x02`, `0x24`, `0x23`) | `0x17bc3` (in `0x17b66`) | `mov dword [0x104dde7c],0` |
| a deferred body saves the counter with its other state; its gl record restores it | `0x1a237` (`0x1a0e1`), `0x3f436` (`0x3f365`) | table slot `+0x14` |
| gl symbol record: cost field = counter, `0xffff` above that | `0x2d9b`–`0x2dac` (`0x2aef`) | `mov eax,[0x104dde7c]; ... cmp eax,0xffff; ja` |
| save gate: set flag `0x40` for an auto-inline body iff counter `<` limit | `0x7cafe`–`0x7cb11` (cold half of `0x2aef`) | `cmp ecx,[0x104d2d24]; jae` / `or edi,0x40` |
| save limit | `0xd2d24` (`.data`) | dword `0xaf` = **175** |
| info tuples (opcode `0x4f`: line, file, pragma and warning state) use a separate writer and never count | `0x7bfc`, opcode via `0x7f27` | info format table `0xbd9e8` |
| operand encodings | `0x7fa2` handle (u16, or a dword marked by bit 15), `0x175c8`/`0x2373d` signed byte or `80`+dword, `0x7de03`/`0x748e` signed byte or `80`+word, `0x1ac94` type (1–2 bytes, `+size` for large aggregates), `0x1b8a7` integer constant | |

C2's side is §3's `0x1d23d`: the reader stores the record's cost into
`+0x6d` as a signed 16-bit value, so a count above 32767 wraps negative
(E3's pad=4500 collapse) and anything above 65535 reads as -1.


### 4.1 Measuring it: `homm3 vc6 cb`

```sh
homm3 vc6 cb viewarmywindow --fn 'armyGroup *'          # cost and save bit
homm3 vc6 cb viewarmywindow --fn 'armyGroup *' --explain   # cost per source line
homm3 vc6 cb src/Game/kb.cpp --fn DisplayLCWinLoss --explain --tuples
homm3 vc6 cb --verify all                                # re-prove the grammar
```

The tool runs only the front end (a few seconds per unit, the unit's
exact `config/units.toml` profile, the source at its real path), parses
the ex stream with the operand formats read from the gated C1XX tables,
splits it at each body-start tuple and counts. Every body that has a gl
record must have exactly its recorded cost, or the command fails: a parse
that misreads one operand byte desynchronizes. `--explain` groups the
counted tuples by the line-number info tuple preceding them, so a
multi-line statement is charged to the line C1XX recorded for it (usually
its last), and the constructor prologue (member initializers, base and
member constructors, EH setup) is charged to the opening brace.

Validation (2026-10-10): all 140 C++ game units parse without a
desynchronization; 142,197 bodies, of which 84,624 carry gl records, and
every recorded cost equals the tuple count. Unrecorded bodies are inline
functions the unit never references (C2 never sees their cost). Every `cb`
the budget-trace lane read out of C2 agrees: TViewArmyWindow's group
constructor 1075, VWDrawShroud 497, VWDrawAdvObjShadow 946,
DisplayLCWinLoss 523, calculate_demand 1132, AI_AttemptMove 1097,
hero::initialize 848, readTownData 1243, NewSMapHeader::Load 1436,
CScenarioInfoDlg 4346, get_morale_description 1281, get_luck_description 650,
IsWieldingArtifact 149.

### 4.2 What each construct costs

The IL is a postfix stack code: a variable read is its address plus a
load, an operator is one tuple after its operands, a statement ends in a
discard, and every scope opens and closes. Measured with harness compiles
under the game profile (exact for these shapes; `--explain --tuples`
shows the tuples of any real body):

| construct | tuples |
|---|---|
| function frame, `void` | 12 (`open open addr header end open` … `jump close label return close close`) |
| function frame, value-returning | 11 (no fall-through jump; each `return` brings its own) |
| each parameter | 1 |
| member function (`this`) | 5 more |
| expression statement | expression + 1 (`discard`) |
| scalar variable or parameter read | 2 (`addr load`) |
| assignment `x = e` | e + 2 (`addr`, `store`) |
| integer or enumerator constant | 1 |
| unary or binary operator | 1 |
| comparison used as a value (`return a == b;`) | operands + 2 (`eq convert`); in a condition operands + 1 |
| `!x` used as a value | x + 2 |
| `static_cast<bool>(call)` | + 2 (`convert convert`) |
| member read `m_x`, `this->m_x`, `p->m_x` | object pointer (2) + 3 (`const field load`) |
| array element `a[2]` / `a[i]` | base + 2 / base + i + 3, + 1 to read it |
| call `f(a, b)` | 3 + Σ(argument + 1) (`addr call` … `arg` … `end`) |
| member call `p->f(a)`, `f(a)` on `this` | 3 + object pointer + 2 + Σ(argument + 1) |
| `return;` | 1 |
| `return e;` | e + 2 (`retval jump`) |
| braces `{ … }` around any statement list | 2 |
| `if (c) S` | c + S + 6 |
| `else S2` | S2 + 4 |
| `a && b` / `a \|\| b` in a condition | + 1 / + 2 per extra operand |
| `c ? a : b` | c + a + b + 2 |
| `while (c) S`, `do S while (c);` | c + S + 6 |
| `for (init; c; step) S` | init + c + step + S + 8 |
| `for (int i = 0; …)` against `int i; for (i = 0; …)` | + 3 |
| `++x`, `x++`, `x += k` as a statement | x's address + 3 |
| declaration without an initializer | 0; `int x = e;` costs as `x = e;` |
| local object with constructor and destructor | constructor call + destructor registration + scope cleanup: 24 for `D d;` |
| a call to an inline callee | the call only; the callee's body is never added to the caller |

Consequences:

* **The calibration staircase is exact.** `void f(int row)` with S
  statements `gA[i] = gA[i+1] + row;` costs 13 + 12·S: 49, 61, 85, 109,
  157, 169 for S = 3, 4, 6, 8, 12, 13 (each inside the bracket below),
  and 181 for S = 14.
* **The save-gate cliff is the limit 175.** An auto-inline body (not
  declared `inline`, not defined in its class, not a template instance,
  not file-`static`) gets flag `0x40` only while its count is below 175.
  S = 14 costs 181 and is never saved, so it never reaches C2's budget
  test. The a06 probe measures `fill_plain` 154 and `fill_storedec` 181:
  one dead store moved the callee across the limit. In events.cpp, 174
  was saved and 176 was not. Declared-inline bodies, template instances
  and file-`static` functions are saved at any size (C2 still drops
  candidates at `cb >= 1000`, §2). An anonymous-namespace function is not
  `static` for this rule. A varargs function is never saved, even when
  declared inline.
* **Every measured increment is a tuple count.** A block scope is
  `open close` (+2). An `else` block is `jump label` plus its own scope
  (+4, +8 with both arms braced). `!= 0` on a call result is `convert
  const ne` (+3). A loop counter declared in the for-init is evaluated
  once more (`addr load discard`, +3).
* **Calls are cheap and flat.** An accessor call costs its call tuples (a
  member accessor with no arguments: 7, against 5 for reading the field
  directly), whatever the callee's size. A caller's cost moves by tens
  only through added statements, braces, arms or calls.

Measured on real bodies (lane LB, 2026-12-05; `homm3 vc6 cb UNIT --fn F
--explain`), as the change in the enclosing body's own count:

| construct | tuples |
|---|---|
| two `if (x == c) return k;` tests (read_hero_id's remap) against `switch (x) { case c: return k; ... }` | 78 against 76 for the whole body: the switch is 2 lighter |
| one statement repeated at the end of both arms (`stream >> loc;`) against one copy after the `if`/`else` | -13: the statement's own cost, nothing else |
| `unsigned char id = read(); slot.m_id = id; if (id != 0xff)` against `slot.m_id = read(); if (static_cast<unsigned char>(slot.m_id) != 0xff)` | 27 against 26 |
| `!g_features[g_context][BIT]` (array of bitsets, subscript proxy, `operator bool`) | 30 |
| `scalar = readValue<signed char>(f) != 0;` into a member / without `!= 0` | 16 / 13 |
| constructor prologue of a class with two strings, an array of eight structs holding a string and a vector, a bitset, a vector and a map (TGameMapHeader) | 172, all at the opening brace |
| an implicit default constructor (base with a virtual destructor, one `std::vector` member) | 82: base constructor call and its destructor registration, the vector constructor with its allocator temporary and registration, the vptr store and cleanup. No spelling of the class makes it free (<= 40). |

Constructor argument forms differ mostly in the **callee's** cost, not the
caller's: `std::bitset<N> v(0)` costs the caller two tuples more than
`std::bitset<N> v;` (one constant argument), but the site it creates is the
`unsigned long` constructor at cost 95 (charged, with `_Tidy` and `set`
nested) instead of the default constructor at 34 (free). A 95-unit swing
between those spellings is a budget charge at that site, not caller tuples.

To move a caller's `cb` by a known amount, read `--explain` for the
function, pick the statements whose evidenced spelling differs from ours,
and recount: the tool is fast enough to test each candidate edit, and the
table predicts most of them before compiling.

`homm3 vc6 predict-inline --tu UNIT --cb-window` supplies the target: for
each root whose retained calls differ from retail it prints the root-cost
ranges whose replay changes exactly those call counts. TViewArmyWindow's
group constructor (0x5f3b50) needed 1085..1142 against 1075. DC 229..232
records its influence fill as a loop with a braced body (coincident scopes
at 231), and `MEMSET_LOCAL`'s braced for-init loop costs exactly +10;
removing a widget-vector alias DC does not record (+1) then restored
retail's registers: 96.60 -> 100.

#### Statements the release build compiles out

A statement can cost tuples and emit no machine code. Measured with
`homm3 vc6 cb` on a harness under the game profile and the pinned SP3
headers (`ASSERT.H` with `NDEBUG`, `CRTDBG.H` without `_DEBUG`, the
non-`_DEBUG` arm of MFC's `AFX.H`, `include/Game/va.h`). Each row is the
increase over the same body without the statement:

| statement (release expansion) | tuples | expression-dependent |
|---|---|---|
| `;` | 0 | |
| `assert(e)` under `NDEBUG` (`((void)0)`) | 2 | no |
| MFC `ASSERT(e)`, `ASSERT_VALID(p)`, `DEBUG_ONLY(e)` (`((void)0)`) | 2 | no |
| CRT `_ASSERT(e)`, `_ASSERTE(e)` (`((void)0)`) | 2 | no |
| CRT `_RPT0`..`_RPT4`, `_RPTF0`..`_RPTF4` (empty) | 0 | no |
| MFC `TRACE0`..`TRACE3` (empty in VC6's release `AFX.H`) | 0 | no |
| MFC `TRACE("...")` (`1 ? (void)0 : ::AfxTrace("...")`) | 12 | each further argument adds itself + 1: `i` 3, `p->m` 6, `a[i]` 8 |
| MFC `VERIFY(e)` (`((void)(e))`), `HOMM3_RELEASE_VERIFY(e)` (`static_cast<void>(e)`) | e + 3 | yes: `p` 5, `p != 0` 7, `i >= 0` 7, `i < g` 8, `i < sizeof a / sizeof a[0]` 8, `p->m >= 0` 10, a two-term range 12, three terms 17 |
| `if (c) assert(e);` | c + 8 | |
| an empty braced `else { }` | 6 | |
| a never-read local: `unsigned char f = 0;`, each `f = 1;` | 4 each | |

The VERIFY forms evaluate `e`, so they are free only while `e` has no
side effects (VC6 deletes the dead loads). Every image defines `NDEBUG`
in each profile that compiles project headers (the game, the map
editor's own, RMG and Libraries objects, the campaign editor's own and
Libraries objects; zlib and Victor include none), so a plain `assert` is
`((void)0)` everywhere. `HOMM3_RELEASE_VERIFY` remains the carrier for
invariants whose evidence is a measured `e + 3` cost rather than an
original assert.

Evidence for `NDEBUG` in the game (2026-10-11):

* The game's sources assert. Dreamcast's NB11 line tables (an optimized
  `Release_with_debug` build with no assertion runtime) leave unrecorded
  exactly the lines Loki h3maped's asserts name, in the game's own copies
  of the shared files: spelldefs.cpp InitializeSpellTraits's seven
  asserts at the same line numbers (336, 337, 385, 388, 397, 406, 417;
  the only alignments of the seven within 600 lines are offsets 0 and 2),
  resourcemanager.cpp AddToCache (`{` 2397, unrecorded 2398, insert 2399,
  AddRef 2400), TextResource.h's GetNumberOfColumns, GetSpreadsheet and
  GetRow (each assert line unrecorded at one common offset of 6, while
  the assert-free GetNumberOfRows and GetText have no gap), artifact.h
  artifactAllowedInSlot, CreatureType.h GetArmyName, the three herodefs
  initializers, InitializeCreatureTypeTraits and InitializeArtifactTraits
  (two unrecorded lines after each opening brace), and CSpriteFrame's
  Encode (three asserts in a six-line leading gap).
* Windows HEROES3.EXE has no `_assert`, no CRT assertion message and no
  assertion text; its only source paths are an RTTI anonymous namespace
  (ForceFeedback.cpp), Remote.cpp and WINGRAPH.CPP. The asserts are
  therefore compiled out: `NDEBUG`, the define MSVC's Release
  configuration pairs with the profile's `_WINDOWS`.
* The same argument holds for the editors' RMG and Libraries objects:
  rmg.cpp and the Libraries sources include TextResource.h, and neither
  editor has assertion code. The Classic Mac PEF has no assertion text or
  MSL assertion routine either, so the CodeWarrior profiles define
  `NDEBUG` too.
* Adding `/DNDEBUG` alone is byte-neutral: all 413 objects of the three
  images compare equal except for VC6's per-second anonymous-namespace
  numbers and the `.bss`/`.data` static order those names hash into,
  which differ between any two compiles.
* The Loki game (1.3.1a) keeps `__assert_fail` only for linux.cpp,
  loki_config.c, loki_paths.c, libstdc++'s bastring.cc and two
  `screen_width % 2 == 0` checks Loki added to winmgr's fades. It links
  CSpriteFrame, TTextResource and the traits loaders without any of their
  asserts' text, so Loki built its NWC-derived objects with their
  asserts compiled out as well; it is no evidence against them.

Where the original may have had such statements:

* Loki h3maped keeps 1,938 assert sites with file, line, text and
  function (retail store `editors/loki-1.0/h3maped.asserts.tsv`). Its
  shared files (CSpriteFrame.cpp 71, GzBuf.cpp 24, ObjectType.cpp 17,
  SpellDefs.cpp 7, HeroDefs.cpp 6, UniqueSet.h 6, TextResource.h 4,
  CreatureType.cpp 4, Artifact.cpp/.h 5, ResourceManager.cpp 1, ...) are
  game source too. Port one where its anchor statement survives in the
  Complete body; Loki's are RoE-era bodies.
* Historical assertion probes exposed incomplete source models in these
  functions. A lower score does not disprove trusted Loki assertions, and
  selecting only the byte-neutral subset would steer the inliner:
  - TObjectType::setImageName: any two of its three asserts are neutral
    (99.15), all three give 87.98. Its Complete body is a revision of
    Loki's (it reads the mask through an LODFile handle).
  - TGzInflateBuf's constructor is now exact in all three Windows images
    with all three Loki assertions retained. The missing context was the
    shared stream EOF contract: `_getC` returns `traits_type::eof()`, both
    magic checks and `_mustGetC` compare with it, and `underflow` returns it.
    The deflating half already uses that contract. Mac's expanded -1 values
    and Loki's older libio port are compatible with it, but do not uniquely
    prove the helper spelling. The combined caller/reader model gives game
    100%, campaign 100% (from 93.50%), and preserves map-editor 100%.
    The `_m_pSrcBuf` assertion belongs inside `if (m_ok)`, as Loki's branch
    `0x081d338a -> 0x081d3781` bypasses it on raw pass-through. Native
    TAutoArrayPtr field names and ctor/get/release `throw()` specifications
    are also restored; those changes alone were byte-neutral.

    The failed partial models explain why discarding the assertions was the
    wrong inference: all three with literal EOFs made campaign exact but
    moved game to 95.00%; changing only `_mustGetC` to traits::eof recovered
    game but moved campaign to 88.46%. VC6 counts the fully expanded EOF
    helpers in its front-end caller/callee accounting even though the
    machine-level sentinel remains -1. The old assertion-free trace (root
    cb 868, budget 1736) located the sensitive decision at the two FHCRC
    reads: retail retains TDataError at the first and expands it at the
    second. That budget diagnosis identified missing source context; it did
    not justify selecting assertion subsets or adding padding.
    Reusing zlibBytes for both constructor casts with the assertions
    measured campaign 89.25%. Dreamcast has no GzBuf compiland.

    The earlier observation that adding `/Ob2` made no difference applied
    to the source at the time. The shared gzip reader now distinguishes
    the two settings. In the campaign editor the default `/O2` inlining
    level (`/Ob1`) reproduces the following bodies with relocations
    masked. Section lengths in the last column include compiler padding.

    | Campaign editor body | Native bytes | Relocations | With `/Ob2` |
    | --- | ---: | ---: | --- |
    | `~TGzDeflateBuf` at 0x425250 | 291 | 14 | 688 bytes, 14 relocations |
    | `TGzInflateBuf` constructor at 0x425700 | 1447 | 111 | 1424 bytes, 95 relocations |
    | `underflow` at 0x426040 | 602 | 29 | unchanged body |
    | `_mustGetC` at 0x4262a0 | 41 | 4 | 144 bytes, 3 relocations |

    SoD 0x5696d0, Loki 0x081d4070 and the map editor 0x449c1e all put
    `_mustGetLong` behind `underflow`. An ordinary definition there
    preserves the map editor bodies and adds a discarded function to
    Complete. With `/Ob1` it shrinks the campaign editor's `underflow`
    to a 448-byte section with 11 relocations and removes the separate
    `_mustGetC`. With `/Ob2` it restores `underflow` but leaves all
    three other differences above. Keep the two inline readers.
  - GetArmyName (CreatureType.h; DC 296..307 leaves 297..298
    unrecorded): its assert costs CombatMessage (0x492840) 100 -> 98.07.
* Ported since, all byte-neutral: CSpriteFrame.cpp's 71 (the renderers'
  only inline callee, Clip, expands under every budget), TTextResource's
  two scan-loop checks (Dreamcast leaves exactly textresource.cpp 87 and
  107 unrecorded), Bitmap16Bit(name, w, h)'s two extents, Remap's
  if/else green-mask checks, font::DrawCharacter's range check and the
  rest of GzBuf.cpp outside the inflate constructor (TGzDeflateBuf's
  sync and overflow deflate results, both destructors' End results,
  underflow's inflateEnd/Z_OK pair and its no-input branch).
  Loki's TTextResource::GetText assert is not ported: Complete's GetText
  is the TextResource.h inline Dreamcast records without a gap. Loki's
  `assert(0)` bodies of Bitmap16Bit/Bitmap24Bit::importPCXFile and ftol
  are the Linux port's stubs for code Complete implements.
* A Dreamcast line gap alone is weak: most gaps are braces, blank lines
  and comments. CodeView scope records are stronger. An empty
  coincident scope pair is a braced block that emitted nothing, and a
  local CodeView lists but no instruction touches was a dead store.

`homm3 hypotheses` padding probes (`(void)0;` repeated, 2 tuples each)
tell whether a root's cost is its only wall before any spelling is
chosen. Results for the 2026-10-10 cb windows:

| root | MAX | inside the window | residual |
|---|---|---|---|
| DisplayLCWinLoss (0x4f2960) | 81.85 | 100 | none: landed, see below |
| hero::initialize(short) (0x4d8720) | 97.36 | 99.97 | one commuted `[base+index]` in the inlined `_Eos` |
| CScenarioInfoDlg() (0x567290) | 99.46 | 99.92 | vptr store scheduling in an inlined widget constructor |
| VWDrawShroud (0x5f9940) | 88.36 | 97.92 | lookup and hflip reuse parameter homes; retail gives them locals (frame 0x10) |
| calculate_demand (0x428740) | 93.40 | 97.43 | 16-bit growth sum and register allocation |
| readTownData (0x5019f0) | 98.47 | 98.47 | already in its window; the alignment-byte slot |
| VWDrawAdvObjShadow (0x5f8be0) | 87.65 | 87.04 (lower) | the "incomplete" window does not reproduce |
| AI_AttemptMove (0x42fee0) | 87.70 | 77.01 (lower) | the "incomplete" window does not reproduce |

#### DisplayLCWinLoss

Dreamcast records zero-length scopes for the two non-allied paths at
0xe3604 and 0xe36c4. It names `bShowedEndMessage`, whose initialization
and three stores survive in SoD 3.1 at 0x592210. Neither Windows build
emits a player-identity test on those paths.

With those stores and no non-allied branches, the direct flag tests cost
539 tuples. At the first `SendPlayerLost`, the budget left for the
41-tuple `LossConditionStruct` constructor is only 35. The extra call
drops the match to 81.85%. The read-only locals (+6), explicit pointer
and integer tests (+6), and six comparisons of the byte flags against
`false` (+18) give 569. The first constructor now gets 42 tuples,
`(2 * 569 - 66 - 45 - 64) / 9 - 65`, so all three expand. The other
three charged calls are `OnSameTeam`, `GetTown` and `SendPlayerLost`.
The last 65 is the cost of `CPlayerLostMsg`.

The exact spelling is inferred. The same 569 and the same SoD body
also result from bracing the three cases and retaining two empty
`else` blocks with implicit flag tests. The explicit form needs no
empty branches or release-only expressions.

The remaining `HOMM3_RELEASE_VERIFY` carriers were re-examined once
plain `assert` compiled out (2026-10-11). An assert costs 2 tuples
whatever its expression, a VERIFY e + 3, so an assert can replace a
carrier only where the cost the carrier supplies is at most that:

| carrier | Dreamcast | as `assert` | without | verdict |
|---|---|---|---|---|
| TCSLock (mousemgr) | 292..293 unrecorded | 41 > 40: exact | 39: CheckUpdate 96.73 | assert |
| hero::GiveSS | 4628..4631 | exact | CheckLevel 51.95, SetSS 3.8, initialize | assert |
| hero::GetHeroSpellBonus (2) | 6429..6430 | exact | modify_spell_damage 32.59 | asserts |
| CDPlayHeroes::CompressMsg | 426 only | exact | exact | removed: neither line table nor codegen needs it |
| type_AI_creature_purchaser::do_purchase (2) | 2627..2628 | buy_creatures 51.62, value_of_hiring 79.17 | | VERIFY: the cost is expression-dependent |
| game::saveString | 2532 only | SaveSignPool 6.5, SaveRumours 27.56 | | VERIFY; nothing proves a statement |
| DisplayLCWinLoss (2) | empty else scopes | below 568 | 81.85 | removed, see above |

### 4.3 The historical titration (2026-08)

Before the front end was read, `cb` was measured through the budget rule
itself: with a small caller the budget is exactly 1000, so `expanded =
floor(1000 / cb)` and counting rejected sites brackets `cb`. `inline_model
--measure-cb TU --fn CALLEE --caller CALLER --sites N` automates one such
titration (**count rejected = out-of-line `call`s PLUS the tail `jmp`** —
VC6 tail-jump-optimizes a rejected final site). Its staircase (25-site
harness, statements `gA[i] = gA[i+1] + row;`) agrees with §4.2:

| statements S | expanded | cb bracket | tuple count |
|---|---|---|---|
| 1–2 | 25 | ≤ 40 (free) | 25, 37 |
| 3 | 20 | [48, 50] | 49 |
| 4 | 16 | [59, 62] | 61 |
| 6 | 11 | [84, 90] | 85 |
| 8 | 9 | [101, 111] | 109 |
| 12 | 6 | [143, 166] | 157 |
| 13 | 5 | [167, 200] | 169 |
| 14+ | 0 | **not a candidate** | 181: not saved |

The brace and else-arm observations of 2026-10-08 are the same rule:
braces around a single-statement `if` body add 2 to the enclosing
function's `cb` (so 4 to a small caller's initial budget), with no
instruction change. getHero's DC `else return &m_heroes[which];` arm raised
its inline cost, and each expanded getHero site now spends that much more
of its caller's budget. That moved CheckForArtifactWin's final
bitset::test site from 181 to 177 and completeCurrentMap's garrison
push_back from 64 to 63. A DC-scoped braced guard restored the first; the
second still lacks a source-backed change.

## 5. Validation record (2026-08-10, pinned SP3 CL under Wine)

Every case below is a real-compiler measurement; `--predict --selftest`
replays all of them through the pure model (9/9 PASS; during development the
gate demonstrably failed on wrong parameters, so it can fail). "Rejected"
always counts `call` + tail `jmp`.

1. **E1 / a06 `fill_plain`** — 9 sites, small caller: 6 expanded + 3
   rejected. Model: `floor(1000/cb) = 6` for the whole measured bracket
   cb ∈ [143,166].
2. **a06 `fill_storedec`** — 0 expanded + 9 rejected: the candidacy cliff
   (§4), reproduced by `candidate=False`. Its body counts 181 tuples, past
   the save limit of 175 (`fill_plain`: 154).
3. **E2 small-free** — `gAcc += a;` callee at 60 sites: 60/60 expanded.
4. **E3 caller-size coupling** — padding the *caller* flips 6→8→9
   expansions (pad 40→45→50); the model's `budget = 2×cb` coupling. At
   pad≈3000 the running-cap zone appears (6 expanded), at pad≈4500 the
   int16 wrap reverts to exactly the 1000-floor answer (6) — both shapes
   the model reproduces qualitatively (the pad statements' own cb is not
   modelled; the wrap and cap are).
5. **E5 nested division (the A9/do_general_melee shadow)** — `ff` calls
   `gg`×6, `gg` calls `hh`×3, cb(hh) ∈ [143,166]: model predicts every `gg`
   expands, and *exactly one* `hh` per copy (nested budgets
   1000/6=166 … 250/1=250 each fit one hh) = 6 expanded + 12 rejected.
   Measured: 11 calls + 1 tail jmp = 12 rejected. Exact hit.
6. **E6 STL flip** (§0 table) — same header, `_Tidy` fully inlined or
   fully called purely by caller size / site count.
7. **E7/E8** — the staircase and the S=14 cliff (§4).
8. **A9 `do_general_melee` (in-tree)** — candidate sites in tuple order:
   `kill`, `inflict_damage`, `kill`, `inflict_damage` (cb: get_total
   [46,47], kill [77,83] measured). Our observed structure — `get_total`
   expanded inside kill copy 1, a CALL inside copy 2 while kill itself
   expands both times — holds in the model iff the budget left at kill#2
   is in [80, 172), i.e. the `inflict_damage`#1 subtree spends 708–787 of
   the 1000 floor (window derived by running the model backwards from the
   observed decision; a full forward derivation needs cb of the
   `inflict_melee_damage` tree). Retail's side of the knife-edge
   (`get_total` expanded in BOTH copies) appears as soon as `caller_cb`
   rises (e.g. ≥ ~590: budget 2×cb clears the same site) — consistent with
   our reconstruction being statement-mass-lighter than retail's source, and
   with every callee-respelling attempt at this site failing (the body's
   bytes were never the input).
9. **`TBottomViewKingdom` (in-tree, 2026-08-14) — the site-count lever,
   isolated.** The sharpest confirmation of `budget / sites-remaining`
   from a real matching row, because the knob is the SITE COUNT alone
   with the caller's bytes held fixed. Retail keeps
   `vector<widget*>::size()` (`0x423110`) out of line inside `reserve()`
   where our compile expands it; `capacity()` is inlined on both sides,
   so retail's nested budget died between two 19-byte callees.
   Introducing exactly one extra **free** candidate (cb ≤ 0x28, so it
   takes no budget charge and emits no bytes — `Widgets.size()`,
   `capacity()` and `empty()` are interchangeable) moves the function
   94.06 → 98.52 and the residual from ten divergent blocks to two
   size-only ones. The rule's position semantics fall out exactly:

   | extra free sites | placed BEFORE `reserve(8)` | placed at/after it |
   |---|---|---|
   | 1 | 94.06 (inert, 3 placements) | **98.52** (8 placements) |
   | 3 | — | 95.88 |
   | 8 | — | 95.88 |

   A site before `reserve` cannot help because it raises the loop index
   and the count together, leaving `sites-remaining` at reserve
   unchanged; only a site at or after it raises the divisor. Sibling
   rows in the same TU show the same lever with their own thresholds
   (`TBottomViewTown` peaks at +3, `TBottomViewResourceMessage` at +5,
   `TBottomViewHero` is already at retail's count and only loses), which
   makes "the reconstruction is a few candidate sites lighter than
   retail's source" a *measurable* per-function quantity.

   **Negative control on the rival hypothesis.** The same four rows were
   swept with 45 include-set / handle-order probes (six declaration
   kinds at counts 1..256, two localities, plus eight mutations of the
   include list itself). All byte-flat, while `il-diff` proves each
   probe reached the front end (gl high-water +9, ex divergence across
   392 function spans; adding a header moved 118700 ex bytes). Inline
   structure in this TU is a C2 budget quantity and is not reachable
   from C1 handle numbering.

10. **The lever reaches the MEMBER-INITIALIZER prologue too (2026-08-14)** —
    and this retracts a published negative. `viewarmywindow`'s
    `TViewArmyWindow(int,int,int,unsigned char)` had been recorded as
    "97.1049 at +0,+1,+2,+3,+5,+8 — the body's site count does not reach a
    mem-init expansion". Re-run with real free candidates
    (`Widgets.capacity();`, cb ≤ 0x28, emitting no bytes) it goes
    **97.1049 → 99.9352 at +1**, flat at +2 and +3, and 92.8920 at +6. The
    divergent decision is the SECOND `std::string` member's constructor,
    which sits one index after the first in the same site list: their
    allowances differ only by `(n-1)/(n-2)`, and `cb` of
    `basic_string(const allocator&)` falls inside that gap, so the window is
    exactly one site wide. The prologue is therefore NOT accounted separately
    — it is simply at the head of the list, which is also why any body site
    helps there while §5.9's placement rule still binds for divergences
    further down. Whatever the earlier probe appended was not a candidate.

11. **The `viewarmywindow` +1 is LANDED and the row is EXACT (2026-08-14).**
    The site the model demanded is real: it is the elemental/version gate the
    Dreamcast build of that file does not have at all (`dc 0x19148c` line 284
    hands `traits->townType` straight to the portrait builder), spelled as a
    call to a free predicate. Every other statement of retail's body has a DC
    line of its own carrying the same call, so the post-DC edit was the only
    place left for a candidate site to hide — `docs/matching/dc-line-tables.md` is the
    instrument. Worth 97.1049 → 99.9352 alone; a second finding off the same
    table (the three `Influence[i] = -1` stores are a counted `for` loop,
    which VC6 unrolls back into retail's three stores and which recovers
    retail's EDX for the −1) took it to 100.0000. **A free candidate site is
    an instrument, not a fix** — it says the deficit is exactly one; the line
    table says which statement carries it.

12. **Per-row deficits measured with the same probe (2026-08-14)**, the other
    two still unlanded: `bottomviewsubwindow:??0TBottomViewTown` +2
    (95.6295 → 97.4523; re-measured 2026-08-14 after that row's
    `game::GetCurrTown` landing it is STILL +2, 97.3638 → 98.8631, flat at
    +3 — the accessor bought a site but not this one),
    `armygrp:?get_luck_description` +4
    (82.5689 → 90.1916). Every one of them is the same direction — **our
    reconstruction lets the allowance run one level deeper than retail's**
    — which is the mirror image of §0's under-inline guidance and the
    dominant residual class behind the EH-transcript rows
    (`docs/vc6/eh-cleanup.md`).

13. **A zero-byte real statement can select the exact nested frontier
    (2026-09-01).** `TSingleSelectionWindow::~TSingleSelectionWindow` first
    reached 96.98% with 33/34 exact CFG blocks. Its only residual was the
    final `m_fileHeaders` member teardown: our caller retained
    `~GameSelectionHeadersStruct`, while retail expands that outer destructor
    and retains its nested `~SavedGameHeader` call. A cleanup-region
    `inline_depth(1)` probe overshot in the opposite direction (two outer
    expansions), proving the nested frontier but not supplying a fix.

    Dreamcast's final line rows supplied the missing source fact instead:
    `del_Spr_from_Cache()` is guarded by `!m_flag65`. The Complete helper
    itself folds to no instructions, but restoring the real conditional moved
    C1 to retail's exact midpoint: 100% bytes and 34/34 exact blocks. This is
    the operational order for a reciprocal outer-under/inner-over report:
    inspect the Dreamcast line/scope rows for a missing real guard, helper,
    RAII boundary, or release-elided operation immediately before cleanup;
    use depth probes only to classify the frontier. Never retain synthetic
    free calls, expose a nested library internal, or apply TU-wide
    `auto_inline(off)` to manufacture the midpoint. `predict-inline` now emits
    this repair path when it can prove that the under-inline outer callee calls
    the over-inline inner callee.

14. **A tail-site probe does not identify a missing tail statement
    (2026-09-06).** `VWDrawGround` (`0x5fa1e0`) expanded its last clipped
    scaler where retail calls it. A temporary free candidate after the scale
    call could flip that decision, but Dreamcast supplied no tail statement.
    The natural correction came from two existing source relationships:

    - `CSprite::DrawTile`'s bitmap overload calls `GetMap`, `GetWidth`,
      `GetHeight`, and `GetPitch` (DC `CSprite.h:393`). Restoring those
      flattened accessors selects retail's clipped-scaler calls and raises
      57.8477% to 96.8937%, with one extra `GetMap` call remaining.
    - DC `viewwrld.cpp:1194-1258` puts the border arm before the normal-tile
      `else` arm. The reconstruction inverted them and returned early.
      Restoring the source order removes that final extra call: **100%**,
      64/64 exact blocks and six matching calls, with the original inline
      declarations retained.

    The probe isolated sensitivity to the site's allowance. It did not prove
    where the missing source fact belonged: earlier helper costs and branch
    order were sufficient. These measurements preserve one canonical scaler
    and bitmap accessor implementation; no synthetic tail operation remains.

15. **A flattened nested helper can make a natural outer expansion seem
    impossible (2026-09-06).** `HandleLowLevelMsg` (`0x552db0`) was capped at
    50.5525% behind a synthetic `RemoteCleanupInline` force-inline wrapper.
    Removing the wrapper while retaining its flattened chat loop leaves
    `RemoteCleanup` out of line and scores 32.7626%. Dreamcast provides the
    missing nested boundary: `RemoteCleanup` calls `CChatManager::ClearChat`
    at `remote.cpp:1412`. Restoring that ordinary call makes the ordinary
    outer cleanup expand and selects both retail deque `_Buyback` calls:
    **99.9543%**, all 26 blocks exact. No switch reordering or caller carrier
    is required. The standalone cleanup and ClearChat remain exact.

    The remaining ten differences are stack/frame operands. Passing
    `&CPingResponseMsg(...)` directly into the send call, instead of naming
    a local, restores retail's separate `[ebp-0x38]` response slot and
    `0x138` frame: **100%**. Dreamcast line 310 passes the constructor's result
    directly to `TransmitRemoteDataDPID`; only the chat buffer has a recorded
    local name. This is a VC6-accepted temporary-address expression, with
    lifetime through the call. The named-local control remains 99.9543%.

    All callers now use one ordinary `RemoteCleanup` definition.
    `LobbyLaunchConnect` and `HandlePlayerDead` retain their current exact
    bodies; `HandleMPlayerLaunch` falls to 84.5139% while its 100% MAX remains
    banked. That collateral does not justify restoring the synthetic wrapper.

## 6. What the model does not cover

* **The veto (`0x94964`)**: post-substitution re-walk, limit
  `(nargs+2)×3` over statement-class tuples, active only with option bit23
  clear; vetoed sites keep their budget charge. Under our `/O2 /Ob2` profile
  no experiment required it (E7's straight-line rejections are explained by
  candidacy), so `predict()` omits it; if a divergence ever needs it, the
  charge-without-refund asymmetry is the fingerprint to look for.
  `predict-inline --tu UNIT --root NAME` now observes it: the trace shim
  hooks both exits of `0x94964` and prints `VETO count/limit` or
  `kept count/limit` (`+eh` while the caller's EH allowance is unspent) in
  place of `ok` for every site that reached it. The count is the weighted
  statement-tuple sum of the substituted body (class `0x0c` +1, `0x0e` and
  `0x12` +2); the veto exit stops at the first count above the limit
  `(nargs+2)*3`, where nargs counts the call's qualifying arguments. With
  a caller whose body flags carry `0x18000` (EH state) the limit starts 6
  higher until the first class-`0x0e` tuple. A vetoed site prints the
  whole body's weighted total (the walk is finished past the stop) and
  `eh-spent` when the allowance was granted but consumed. Vetoed sites keep
  their own cb charge, but the budget their body spent is charged neither
  to the enclosing budgets nor to the running size (the replay models it;
  see "The replay" below). Measured in h3maped (/O1, so the veto is active):
  - `writeBitset<28>` passes the budget in `TWitchHut::write` (cb 98 of
    1000) and is vetoed 35/12; `_isHeroAvailable` is vetoed 55/12 in
    `canCreate` and 47/12 in `getAvailableHeroesInClass`. Retail keeps
    out-of-line copies of both helpers for other callers, so neither is
    `__forceinline`, yet the three callers carry the code in line: the
    original callers spelled the loop and the test themselves (all three
    now exact or label-only).
  - `TRawOStream::operator<<` is vetoed 18/12 eh-spent everywhere; ten such
    sites in `TMonster::write` charge 710 of its 1000 budget, which leaves
    `fill_n` at budget 34 against cb 43 where retail expands it.
* `predict()` still takes `cb` and `candidate` as inputs. They are no
  longer unknowns: §4 reads both from the front end (`homm3 vc6 cb`), and
  `predict-inline --trace` reads them from C2.
* `#pragma inline_depth` default byte is taken as 8 (documented VC6
  default; a05 proves the per-site mechanism, no experiment pinned the
  default since nothing in the corpus reaches depth 8).
* The `hidden-args` term of the arg-count check (`0x18d54` jump table) is
  assumed satisfied — the front end emits matching IL for legal calls.

## 6b. Library helper boundaries and diagnostic spellings

VC6's nested inline budget distinguishes a source helper from its expanded
body. For example, the pinned library implements `push_back` through
`insert`, string assignment through `assign`, and `clear` through range
`erase`. A retained `insert` or `assign` call in retail can therefore be
inside an expanded public helper. It does not establish the authored call.

Compare those spellings as diagnostics, then restore the call supported by
source evidence. Keep the canonical helper and investigate declaration/body
visibility, statement order, object lifetimes and the rest of the caller.
A score gain alone does not justify bypassing a helper, adding caller-side
argument copies, or replacing an operator with its implementation worker.

The historical army-window experiment illustrates the distinction. Seven
`text.assign(...)` spellings improved matching, but Dreamcast lines 427-470
prove seven assignments and the temporary string cleanup after each formatted
result. Restoring `operator=` changes a later nested append decision even
though the assignment call sequences still agree with retail. Inspect the
ordered named calls before attributing a change to the edited expression.

The converse is useful too: in `tryPlaceMine` (`0x545990`), restoring
`push_back(properties)` leaves insertion expanded but recovers the subsequent
`TRmgObject` constructor call (69.3906% to 71.5746%). The affected boundary
need not be inside the source helper being restored.

The source census ratchets end-position insertions and authored `std::_`
references separately. These are review candidates: a range insertion or a
retained library definition can be legitimate. The census excludes comments
and symbol strings; it does not prove an original source spelling.

### Array arguments and nested inlining

VC6 can charge more for passing a whole array row than for taking the
address of its first element. In the skeleton transformer constructor
(`0x5654f0`), `homm3 vc6 cb sacrifice_window --fn '??0type_skeleton_window' --explain --tuples`
shows `index convert arg` for `army_widget[group]` and `index arg` for
`&army_widget[group][0]`. Both expressions give the same unoptimized
argument address in the Chinese build.

The Chinese constructor at `0x651ea0` uses nine `push_back` calls. With
six first-element addresses at the two multi-slot `create_creature_icons`
calls, the root costs 1288. The ninth push leaves 36 units for a nested
`size()` costing 42 and the constructor scores 98.35%. Passing the rows
directly, as the adjacent altar does with its icon arrays, brings the
cost to 1294. That recovers the expansion and matches the constructor.

### A mutable bitset proxy also explains boolean argument homes

`TObjectType::setImageName` (`0x514610`) calls `bitset<48>::set` twice in
retail. Writing those calls directly expands both setters. Subscript
assignment instead expands `operator[]` and `reference::operator=(bool)`,
leaving `set` out of line and reproducing the two boolean argument stack
homes. With the cache accessor and separate final field copies already in
place, this change alone improves 73.2688% to 90.6206%.

The faithful trace at the subsequent 90.6364% temporary-lifetime checkpoint
measures the proxy assignment at cost 43. Its two nested setter budgets are
71 and 80 against `set`'s cost of 91. The cache accessor independently gives
its vector constructor budget 43 against cost 51; putting the static vector
directly in the caller expands that constructor and scores 87.9486%.

This function has no Dreamcast counterpart. The accessor is provisional;
the retained constructor, bitset calls and boolean homes are retail
facts. Later local-lifetime and packed-byte-index changes reach 96.0790%.
A second byte-verified trace has the same caller cost of 577, all 22 root
candidates, and every nested budget unchanged. These measured gains come
without changing inline decisions. The controls and remaining scheduling
differences are recorded beside the function in `src/Editor/objecttype.cpp`.

### The checked bitset accessor can recover another boundary

`GiveCrossoverArtifacts` (`0x487900`, Complete-only) reaches 99.41% from
94.50% by replacing the non-const subscript with `bitset::at`. In the pinned
Dinkumware header, `at` checks the index before constructing the reference
proxy; converting that proxy to bool checks it again through `test`. VC6
merges the range tests into retail's single branch while retaining the
`basic_string(const char*, allocator&)` constructor in the throw path.
The subscript control expands that constructor to `_Tidy` plus `assign`.
The checked spelling also restores EDI as the shared zero across the
artifact and recipient loops. Neither spelling changes the library's
out-of-range exception semantics.

Thus the accessor ladder also includes `at`; the earlier observation that
subscript leaves no deeper spelling should not be generalized to other
callers. Measure the actual overload and call site. Calling the same ordinary
artifact collector used by `SCampaign::pruneCrossoverHeroes` subsequently
restores the shared artifact stack home and the first `push_back`'s retained
single-element insert wrapper. All 38 CFG blocks and instruction rows then
agree. The 99.9872 report residual is the known ICF presentation: retail
labels the signature-identical wrapper as
`vector<type_dialog_resource>::insert`, while the candidate correctly names
the `type_artifact` specialization. This is not evidence for changing the
source element type.

### Constructed return values and local return objects differ after inlining

`SelectTerrainTransition` (retail `0x005b3e80`, 1,887 bytes) reaches 100%
with an ordinary static helper returning `TRmgTerrainFlip(x, y)`. Returning
a named flip local after assigning its two fields instead moves the caller's
two-byte temporary from `ebp-2` to `ebp-8` and its saved output pointer from
`ebp-8` to `ebp-4`. The total frame size remains eight bytes, so frame size
alone misses the difference. Both helpers expand under `/Ob2`.

Replacing the helper calls with direct construction is another negative
control: it keeps the temporary layout but changes the fourth reflection
loop's register allocation, scoring 99.7991%. Adding an explicit empty
destructor prevents the value-return helper from auto-inlining; the retail
array's registered empty cleanup therefore does not itself prove a
user-declared destructor. No inline pragmas or artificial caller operations
are needed. These are retail-supported source hypotheses; this Complete-only
function has no Dreamcast counterpart.

### Source arm order controls nested inlining before cold-code placement

`ReadRmgTemplateZones` (`0x00538480`, 1,671 bytes) demonstrates that retail's
physical arm order does not fix C1's source statement order. Its invalid-player
cleanup lies after the large parsing/insertion arm in x86. Writing the accepted
arm first, followed by `else { delete slot; }`, lets VC6 expand the connection
vector destructor; retail retains that call at `0x00538ab0`.

Writing the same filter as `if (invalid) { delete slot; } else { ... }`
restores the retained vector destructor naturally. With the diagnostic
three-argument `vector::insert` spelling, this moves 96.94682% to 98.08062%.
Restoring ordinary `push_back(slot)` then reaches 100%: all 1,671 raw bytes
match after resolving 33 relocations, including the embedded switch tables.
The extra STL boundaries also recover the retail growth temporaries and
registers; selecting the count-insert overload had only compensated for the
incorrect arm order. No new inline pragma or release-elided assertion remains.

A cleanup-only pin is an insufficient diagnosis: temporarily pinning the
implicit member teardown retains the vector destructor but leaves the growth
mismatch and introduces an unwanted spreadsheet subscript call. Inspect both
the ordered named call stream and the insertion expansion after restoring
source control flow. This function has no Dreamcast counterpart; the source
order is established by the VC6/retail controls, not a recovered line table.

## A missing helper can alter an earlier expansion

`game::InitNewGame` (`0x513320`) reached 100% by restoring the ordinary
`pick_alignment` call named at Dreamcast `newgame.cpp:284` and correcting
`TPlayerSlotAttributes::legalAlignments` to an unsigned word, as retail's
zero extension requires.

The helper call alone raises the current 18.7059% (prior MAX 26.5235%) to
95.0853% and removes all 39 surplus CFG blocks from the preceding
`NewSMapHeader` copy assignment. Its members now reach retail's nested
inline boundaries without a pragma. C1's caller-size estimate is made
before expansion: hand-flattening a later helper can change the initial
budget for earlier calls. Inspect positive source helper evidence throughout
the function, including after the first divergent statement.

The signed mask is an independent negative control: with the real helper
restored, it still chooses the wrong extension, registers, and temporary
homes. The unsigned declaration closes all 70 blocks. Both corrections
preserve one canonical helper and the normal compiler profile.

`TCampaignBrief::ScenarioStruct::Read` (`0x487e40`) gives a second case.
Retail's legacy-artifact loop compares both the source bitset pointer and its
position before dereferencing proxies: the existing `bitset_iterator` range
and `std::copy` restore this shape, raising 39.42% to 55.04%. The three packed
planes then share a value-returning reader, suggested by their repeated
temporary-to-member copies. Recovering that helper removes 17 surplus blocks
and reaches 70.55%; its name remains provisional because this Complete code
has no Dreamcast counterpart.

The remaining scalar evidence matters independently. Retail puts the absent
text-record cases first and retains each allocated record across the virtual
file reads. Those corrections reach 73.36% and 80.95%. Default zero construction
inside the packed-bit helper reaches 83.29%, while the unsigned-long `(0)`
constructor is the 80.95% control. The reader remains unfinished; these gains
do not establish that every remaining call boundary is correct. In particular,
its prerequisite append still expands the single-element insert that retail
retains. The explicit `VECTOR_INSERT_SINGLE` claim now leaves `0x48bf00`
unpaired until that body emits, preserving its historical MAX without borrowing
the count overload's identity.

### Canonical video cleanup helpers (2026-09-06)

`VideoClose` (`0x5975f0`) reaches 100% from 95.9231 when its copied resume and
Smacker teardown are replaced by ordinary calls to `VideoResume` and
`SmackManager::CloseSmacker`. `VideoResume` in turn calls `VideoSoundOnOff`.
The retained retail helpers and `ShowVideo`'s different expansions expose the
chain; Dreamcast's four-byte video stubs prove declarations and order only.

The earlier loop-spelling and cached-count probes could not recover the missing
top test in the flattened body. Restoring the helper chain does, with no inline
keyword or pragma. `ShowVideo` also needs the bitmap accessor calls described
[below](#bitmap-accessors-recover-three-different-cleanup-decisions) to recover
its three different nested expansions. Restoring other teardown callers was
byte-flat; their count did not explain those decisions.

### Campaign hero lookup and the packed-point accessor (2026-09-06)

`PlaceCrossoverHeroes` (`0x487290`) improves from 67.9283% to 98.0287% by
recovering its reverse-loop tests and two helper boundaries. Retail uses each
reverse loop's pre-decrement count as the condition, matching `for (i = size(); i--;)`.
That change alone reaches 74.5681%.

The all-pool search snapshots its hero-ID argument after the preceding erase,
keeps the current pool across the search, and retains both vector `size()`
calls. An ordinary `SCampaign::FindCrossoverHero(int)` reproduces that pattern
and reaches 87.2742%; the name remains provisional because this Complete-only
caller has no Dreamcast counterpart. Flattening the same loops with a cached
ID and pool reference reaches 75.0108% and expands both nested size calls.

Using the existing `cell(type_point)` overload instead of exposing its three
fields then reaches 98.0287%, restoring the retained `cell(int,int,int)` call
and the final vector-destructor calls. All 71 block flow shapes, 40 branches,
and three returns agree. This is further evidence that a small wrapper can
change later cleanup decisions as well as its own nested call. The remaining
stack/register differences are recorded beside the source function.

### Shared town-selection helpers in a new caller (2026-09-06)

`SetNewPlayerSlot` (`0x58e700`) had copied the bodies of `GetDisplayTown` and
`UpdateTown`. Restoring only the first call raises 68.8219% to 71.87% but
leaves `HasMultipleTowns` called and `CheckFaces` expanded. Restoring both
calls reaches 98.8866%, with retail's repeated `HasRandomAlignment` test,
expanded `HasMultipleTowns`, and retained `CheckFaces` call. The only remaining
instruction-sequence difference is a two-instruction loop-tail detour.

Dreamcast retains both helpers and their nested calls even though the older
`SetNewPlayerSlot` has a different ABI and much smaller body. The Complete
caller's own bytes establish where those shared helpers belong. No new
helper, pragma, or artificial branch is needed. NB11 enum `TTownType` also
supplies `eTownNeutral = -1`, which lets the reset use the existing enum ABI.

### Aggregate membership changes earlier STL inlining (2026-09-06)

`playerData::operator=` (`0x58f750`) reaches 100% from 70.2441% after
restoring its `AI ai` member. Dreamcast NB11 type `0x3591` supplies the
six-member, 120-byte record; Complete copies 30 dwords from `+0xf0` and
skips the preceding four-byte alignment pad. `playerData::Init` independently
clears that same record. The old flattened members generated separate copy
loops and copied the alignment pad as data.

This also restores both retained `_Construct<type_point>` calls inside the
earlier `shipyards` assignment, without changing that vector or its source
operations. All 51 blocks and 25 branches agree. Retail folds the nine-byte
construction helper onto `_Construct<widget*>`. Before diagnosing an STL
inline boundary inside a compiler-generated special member, recover its
complete member structure, including nested POD records and implicit padding.

### Time-helper argument evaluation and exit placement (2026-09-06)

`NormalDialogHandler` (`0x4f08d0`) reaches 99.58% from 71.3624% by
restoring both `15000 - GameTime::ElapsedSince(giNormalDialogStart)` calls.
Dreamcast kb.cpp:2377/2403 reuse the preceding ElapsedSince target register;
Complete snapshots the argument before `GameTime::Get`. Flattening this to
`giNormalDialogStart - GameTime::Get() + 15000` moves that load after Get.
The helper restoration also moves both ExitNormalDialog expansions and
restores the three return sites. Earlier early-return rewrites targeted a
symptom of the lost source call and could not recover that layout.

Restoring the helper's zero-first random-choice arm, visible in Dreamcast
kb.cpp:2345/2346 and retail, closes the remaining branch to 100%. All 31
blocks, 17 branches and 15 calls agree. No inline pragma or extra return
statement is required.

### Folded failure guard and implicit message cleanup (2026-09-06)

`TSingleSelectionWindow::BeginNewGame` (`0x58c570`) reaches 100% from
74.9022% by restoring two source facts. Dreamcast singleselectionwindow.cpp:
7871/7872 records `if (!SendPlayerPositions(0)) return false;`, even though
that helper returns true at line 6986. VC6 removes the runtime test, but
retaining the source guard and its cleanup path restores the earlier header
construction: `NewSMapHeader` stays a call and its assignment expands through
base assignment, two string assigns, and the bitset copy. The guard alone
reaches 94.0226%, with the original 17 blocks and nine branches unchanged.

The remaining difference comes from a written empty message destructor.
Dreamcast attributes `~CNewMapHeaderInfoMsg` to line 7886, the caller's closing
line; retail's standalone body and caller cleanups lack a derived-vptr store.
Removing the explicit declaration/definition and retaining the existing claim
as `IMPLICIT_DTOR` closes both the caller and the destructor (`0x58a300`,
97.0588% to 100%). Cleanup now retains the map destructor and expands only the
normal-exit vector teardown, exactly as retail does.

Negative controls are the original omitted guard and written destructor:
74.9022% together, 94.0226% with only the guard restored. Restoring the named
`CLaunchingGameMsg` and `iReturn` header-send local alone is byte-flat. There
is no inline pragma or invented assertion. A failure branch proven in the
older source must survive reconstruction even when constant-return inlining
makes it disappear from retail instructions.

### A fully expanded helper still determines register lifetimes (2026-09-06)

`combatManager::CalculateGainedExperience` (`0x46a350`) reaches 100% from
75.0110% by restoring the ordinary cpp helper `ExperienceValueOfStack(1-side)`.
Dreamcast cmbtmgr.cpp:4949 records that call; the helper at lines 2738..2752
owns the casualty loop, both `army::Is` calls and the defeated-hero bonus.
The caller adjusts retreat/surrender and town experience, applies Learning,
and assigns the result after the conditional at line 4963.

The flattened version had the same retail call multiset and branch flow,
but spilled the accumulated experience instead of `this` and the loop
counter. Type/order sweeps had left it at 75.0110% and misclassified the
residual as an allocator tie-break. Restoring the helper and field-accessor
boundaries reproduces all 17 blocks without an inline keyword or pragma.
A matching call multiset does not prove the source helper structure is
complete: a helper expanded on both sides can still delimit register lifetimes.

## A callee defined LATER in the TU still inlines

Measured 2026-09-06 (polish lane 44), pinned SP3 CL under Wine, on the real
tree. A pasted helper body is **never forced by definition order**: `/Ob2`
expands a callee whose *definition* stands below the call site, as long as a
declaration precedes it. C1 hands C2 the whole TU's IL before C2 chooses, so
the "define it above the caller" folklore does not apply to this back end.

The clean control is `binkmanager.cpp`. `NextBinkFrame` (`0x44daa0`,
`binkmanager.cpp:214`) carried the thirteen statements of `CloseBinkVideo`
(`0x44dcc0`, defined at `binkmanager.cpp:285`, seventy lines BELOW it)
written out longhand. Replacing them with the call is byte-flat -- 92.9245
before and after -- and `sema diff --calls` still shows the two
`_BinkPause`/`_BinkClose` pairs standing inline at `+0x173..+0x192`, i.e.
VC6 reached down the file, took the body, and emitted retail's expansion.
The only prerequisite was the declaration already in `binkmanager.h:124`.

So the helper-boundary rule in AGENTS.md is enforceable everywhere, and
"the definition comes later" is not a reason to keep a longhand copy.

### The census, and where the caller_cb lever actually bites

The tree-wide sweep for claimed helper bodies copied into callers (short
claimed bodies, normalised modulo identifier renames, matched against every
window of every other body) found six live sites. Every one is byte-flat
once restored:

| caller | helper | score, before = after |
|---|---|---|
| `advManager::Open` `0x406fd0` | `ForceNewHover` | 97.9312 |
| `advManager::DoAdvCommand` `0x407b80` | `ForceNewHover` | 94.3953 |
| `advManager::ProcessKeyPress` `0x408c40` | `ForceNewHover` | 97.6091 |
| `advManager::SetHeroContext` `0x417b20` | `DeactivateCurrHero` | 99.2746 |
| `NextBinkFrame` `0x44daa0` | `CloseBinkVideo` | 92.9245 |
| `VideoClose` `0x5975f0` | `CloseSmacker` | 95.9231 |

Retail expands the helper at all six; the call is the source fact and the
bytes do not care. The sixth row carries the census's only positive retail
proof, and it is worth the pattern: `ShowVideo` (`0x598af0`) expands
`VideoClose` three times, and its THIRD expansion at `+0x284` runs
`VideoSoundOnOff / service_sounds / CALL CloseSmacker / CALL CloseBinkVideo`.
A call to `CloseSmacker` standing *inside* an expansion of `VideoClose` can
only come from a `CloseSmacker()` call in `VideoClose`'s own source -- a
longhand copy there would have been expanded with everything else. **When a
suspected paste has a caller that retail expands, read that caller's call
stream: a helper call surviving inside the expansion proves the boundary.**
Its cost is `ShowVideo` 48.6988 -> 41.0154, TU collateral kept under the
"preserve proven helpers through score dips" rule; `VideoClose` itself is
flat and MAX is unmoved. That flatness is itself the model's prediction and
sharpens the polish-42 result (`CampaignHeaderStruct::Load`, +4.44 for the
same edit). The budget is `clamp(2 x caller_cb, 1000, 35000)`, so moving
mass out of `caller_cb` can only change an expansion decision while
`caller_cb` sits inside `[500, 17500]`. Below it the 1000 floor absorbs the
change; above it the 35000 ceiling does. `game::NextPlayer` (`0x4c6fe0`, 142
statements) is the ceiling control: restoring its pasted
`game::CancelComputerScreen` body is byte-flat at 81.3343, because that
caller is saturated. Do not expect a pasted-helper restoration to pay on a
very large or a very small caller -- take it for the source fact, and look
for the mid-band callers when hunting score.

### A shared reset pass changes the following vector boundaries

`CreateRiver` (`0x548df0`) and the retail route at `0x548500` begin with the
same invalid-position constructor, `GetMapItem(0, 0)` call, map-volume
calculation and predecessor/cost reset loop. Representing that pass as an
ordinary generator method, `ResetMovementCosts`, changes CreateRiver's
later STL expansions: all six seed inserts, both popped-element erases and
the worklist clear retain retail's call boundaries. The score rises from
71.4710% to 75.2265% with the same `0xbc` frame; all other current scores
stay unchanged. Flattening the pass back into the caller is the negative
control. The helper still expands under `/Ob2` and adds no retail claim.

The repeated retail sequence supports a shared operation. Its original
name and linkage remain hypotheses because Dreamcast has no RMG compiland.
A free helper taking the generator by reference produces the same bytes;
a map receiver scores 73.1583% and derives the map pointer before the
position constructor, unlike retail. This is another instance where
recovering a helper affects later calls even though that helper itself
emits no call. It does not justify arbitrary extraction to adjust the
inliner budget.

### Caller-state rejection before budget testing

`homm3 vc6 predict-inline 0x573670 --trace` now reports the collector gate
at C2 RVA `0x1a418..0x1a427`. It rejects the candidate when both
`currentFunctionBody->flags34 & 0x18000 == 0` and
`callee->flags73 & 0x300 != 0`. The passive hook at `0x1a412` observes
these values before the original load; it changes no gate input.

In `TSeerHut::DoSeerEvent`, body flags are zero and the two dialog helpers
have flags `0x568` and `0x5c8`. Both fail this gate, while `hasExpired`
and `getValue` pass. The rejected helpers never reach a budget test, so
changing their costs or their caller's budget cannot admit them through
this path. Existing EH-bearing `type_quest::loadFromMap` has body flags
`0x8000` and passes the gate. These observations support an EH-state
interpretation; the trace reports the bits and the specific gate, not a
complete classifier for every compiler flag.

Both traces preserve all 130,401 object bytes outside the timestamp and
reproduce their selected current function bytes. Source recovery must
account for the caller's real object lifetimes or a different evidenced
boundary; an unused object merely forcing an exception frame is not a fix.

### A reverted helper counts the caller's top-level sites (2026-12-06)

At /O1 the post-substitution veto reverts a helper whose substituted body
is too long. A helper that retail expands, with its own nested callee left
as a call, therefore tells how many inline sites the caller has: the nested
callee must be refused by budget, or the helper's count rises and the veto
reverts it. `TEditArtifactDlg::_isAllowed` (h3maped 0x40d9ae) calls
`artifactAllowedInSlot` (cb 51) first; its `operator[]` is free and
`bitset::test` costs 58. `test` expands while its share
`(1000 - 51) / n` is at least 58, the helper then counts 17 against 12 and
stays a call (85.21%). Retail has the helper expanded and `test` called, so
`949 / n < 58`: n is 17 or more top-level sites. The statements showed 14;
temporary end iterators add one and two accessors for the combination
data two more (`artifactCombination`, `combinationComponents`,
include/Editor/EditArtifactDlg.h). Any three free sites do it: the count is
evidence that helpers are missing, not of which ones. A site added inside
the helper ahead of `operator[]` does not help (the last site of a level
divides by one); `predict-inline --add` did not model the change, the
compile did.

### Live budget inputs from the unchanged compiler body

`homm3 vc6 predict-inline <selector> --trace` records C2's selected caller
and each reached inline-budget test. It uses the canonical temporary shim's
hooks at `0x1995c` (root size) and `0x19f8c` (site budget test), with verified
instruction bytes and the loaded DLL base. At the root ESI points to a body
whose first word is the symbol; symbol `+0x18` is its decorated name.
At the site EDI is the callee symbol; original ESP `+0x34`, `+0x48` and
`+0x30` hold depth, budget and remaining candidates respectively. The hooks
preserve integer registers, EFLAGS and Win32 last-error state. See
[shim.md](shim.md#4-gated-inline-budget-observations) for the shared overlay.

These records follow argument-count, depth and force-inline checks but
precede the budget/running-size checks and substitution veto. A recorded
`budget_allows` means only that the size test permits expansion. Confirm
the final boundary in the emitted assembly.

Both back ends replay the **same four captured C1 IL streams**. Full COFF
objects must agree outside the timestamp, and the selected function's
code bytes must also reproduce its current build object. Independent C1
runs are unsuitable for this oracle: the same RMG source path produced
different anonymous-namespace identifiers and BSS ordering/alignment,
despite identical initialized sections. Masking those differences would
weaken the gate; sharing the captured input avoids them.

For the 81.2445% CreateRiver candidate, C2 reports caller `cb=1530`, initial
budget 3060 and 128 reached tests. Each early vector destructor has
`cb=94`; its nested `_Destroy` has `cb=49` and receives 68 or 65, so both
empty bodies expand away. Retail retains these two calls. Later,
`TRmgMap` cleanup gives the deleting helper (`cb=97`) 91 units on
the failed-prototype path and 251 on final exit, explaining its retained
and expanded copies. Those later boundaries already agree with retail;
changing the caller's total cost alone can disturb them. Use the measured
distribution to test evidenced source boundaries, not to justify dummy
call sites or compiler-budget overrides.

The native negative control drops `-Gy` through the shim, requires this
captured-IL identity gate to reject it, then restores and verifies the
clean trace:

```sh
HOMM3_TEST_VC6_TRACE=1 python3 -m unittest homm3.vc6.test_inline_trace
```

## Ordinary definitions later in the same TU can inline

Complete retains the 91-byte fastcall guard-value helper at `0x545e00` and
expands its four threshold/scale table accesses inside several RMG connections.
In an earlier reconstruction the ordinary external definition followed
`createGroundConnection` and `createSubterraneanGate` in address order.
VC6 inlined it into both earlier callers and kept all 91 bytes of the
standalone body. The direct calls and missing jump at SoD 0x612ff0 now
support a file-local definition with the distance helper. Mac puts
those bodies together at 0x22ce7c and 0x22cef0.

A declaration followed by a later definition in the same TU therefore does
not establish an out-of-line boundary. Verify the actual caller expansion
before moving a body or changing a declaration. Restoring this shared helper
alone does not settle the callers' remaining STL and map-accessor decisions.

### An exact accessor can hide a different nested call

The by-value `TRmgMap::GetMapItem` at 0x5378e0 retains the same
39 raw bytes whether it computes the index directly or delegates to the
three-scalar overload. The delegation leaves `RepairWaterZoneBorders`
unchanged, but changes `CreateGroundConnection`'s first clear from expanded
`copy`/`_Destroy` calls to a retained range erase, as in retail
(76.75134% to 77.31306%).

The same change moves `CreateRiver` from 39.066925% to 33.67439%: final
map cleanup calls the vector deleting destructor where retail directly
invokes the array iterator, and a trailing vector `_Destroy` is retained.
These named sites show why an exact standalone body does not settle the
source call boundary. The candidate keeps one indexing formula through
delegation; its original source spelling remains provisional because the
DC corpus has no RMG compiland. Caller-specific residuals and prior peaks
remain recorded rather than being hidden by an inline directive.

### The by-value accessor's cost decides two retained map calls

`type_random_map::getMapItem(TRmgMapPosition)` keeps the same 39 standalone
bytes (the editor's copy 0x20) in every spelling, but its front-end cost cb
(`homm3 vc6 cb rmg --fn getMapItem`) moves each caller's budget trajectory. A
direct `return &m_mapItems[...]` costs 53, a cast of the index 54, a named
`int index`, `TRmgMapItem* item`, base-pointer or row local 58, an unsigned or
const index 59 and a second pointer local 63.

`CreateSubterraneanGate` (0x542080) retains two lookups inside its two
`PlaceGuard` expansions. With cb 53 the trace gives them nested budgets of 60
and 54, so both expand: two retail calls are missing, the frame is 8 bytes
under retail's 0x6c and the game scores 87.79%. With cb 58 the eight earlier
lookups consume five more each, the budgets fall to 55 and 56 and both stay
calls, as in retail: 100% in the game and the map editor (`int index`: 100% and
99.70%; the cast, cb 54, 98.21% and 100%; the editor's gate is also exact at
53). Shifting handles by 1..16 declarations
ahead of the class leaves the direct-return gate at 87.79%, so this is the
accessor's cost, not period-64 state.

The same cost is not free elsewhere. The game's `ConnectZones` and
`FloodWaterZoneDistances` and the editor's `PlaceObjectInZone` and
`TryPlacePrimaryTown` are exact at 53 and lose CUR at 54 and above with MAX
held (game 96.86% and 94.24%, editor 98.05% and 98.80%), while the game's
`CreateGroundConnection` and seer hut and the editor's town, island and seer
hut passes gain. A row-first split, and delegating to the three-coordinate
overload (cb 41), score 100%/95.6% and 91.1%/97.5% (game/editor). No single
cost keeps all of these exact. The source keeps the direct return (cb 53) and
the four exact callers; with a single terrain test the gate measures 98.00%
in the game. A budget difference in the gate or in those callers' recovered
source, not found yet, would lift the conflict.

### What reaches retail's two guard lookups in the gate (2026-11-28)

Measured on the source-slot form of the gate (98.00% in the game). The
committed source uses the `getTemplateZone()` source index and a named unsigned
selection instead, which measures 98.51% in the game and 99.71% in the editor;
the cost brackets below have not been replayed on that form.

Current source (single terrain test, direct getMapItem): the gate's cost is
1483 (budget 2966), `placeGuard` (cost 120) is reached at budget 640 and 425
with 3 and 2 sites remaining, and its lookups see nested budgets 57 and 50
against cost 53. Retail keeps both as calls and inlines the shipyard's
(nested 61) in the same `placeGuard`. Replaying the whole unit at each lookup
cost, all eight expansions agree with retail for costs 56..58 with the single
test and only at 58 with the repeated test (cost 1493: the gate refuses both
from 58, the shipyard's nested 58 is refused from 59). 58 is the cost of the
named-index, pointer, base-pointer and row-local spellings above. The game
score is 98.00% with one call missing and the terrain load; with the repeated
terrain test alone (cost 1493) both lookups expand (87.79%).

Replay of the /Ob2 trace (`predict-inline --tu rmg --json`, every rmg root, not
compiled unless stated) for what closes the gate without touching getMapItem:

- **Root cost alone**: 1432..1461 for the single test (22..51 fewer tuples).
  The lower bound is the candidates `push_back`'s single-element insert
  (cost 64), which needs a nested budget of 64. A by-value
  `TRmgZoneBounds::intersect` helper (cost 98) in place of the scoped
  snapshot and four max/min lines was compiled: cost 1418, both lookups stay
  calls, the insert stays a call too (99.31% game).
- **One more free candidate site after the second `placeGuard`** (nested
  budget `/ remaining`: 4 sites instead of 3 at the first call). Compiled with
  an unused accessor call as a diagnostic: 99.79% with the single test,
  100.00% game and 100.00% editor with the repeated test. Two extra sites
  starve the insert (63 < 64). Retail's unwind map has one state, so a hidden
  site cannot be an object with a destructor; nothing evidences the site.
- **`placeGuard` cost 164..172** (120 now) satisfies the gate and shipyard, but
  `createGroundConnection`'s second expansion then loses its `size()` unless
  that function's budget is 45 higher (its cap is 143 as it stands).
- **A callee's cost, every other rmg root unchanged in the game replay**:
  `setObstacleFill` 84..116 (73 now), `setPathClearance` 95..108 (73),
  type_object constructor 118..123 (96), `TRmgMapPosition::operator-=` 87..114
  (43), `getTriggerLoc` 44..52 (22), `TPoint::x/y` 44..71 (24). The editor was
  not replayed for these and none has an evidenced spelling.
- **getMapItem at 54 and above** needs `connectZones` +4 tuples at 54 but +42 at
  58, and `floodWaterZoneDistances` +42..+55 (it sits on the 1000 floor, so
  extra tuples add budget only past cost 500); each has a decision with
  margin 0 at 53, the signature of a source tuned to the threshold.

The editor's gate (`/O1 /Ob2` with the post-substitution veto) is exact with
the repeated test alone and, since it vetoes its `placeGuard` expansions, is
indifferent to the lookup cost: it constrains only the register load. The
editor's `placeObjectInZone` and `tryPlacePrimaryTown` do depend on the cost.

### A grid copy boundary changes neighboring STL decisions

The retained river-painter constructor at `0x55ee50` copies both components
of its virtual `GetSize` result before storing the adapter pointer. An
explicit `TRmgGridPoint` copy constructor restores all 118 raw bytes after
seven relocations. Implicit copying interleaves the adapter and second size
store (99.71%); moving that assignment into the base constructor body places
the vptr store too early (99.10%). Copy assignment is byte-neutral here.

The same declaration closes `TTerrainPlacementOp::changeTerrain` (`0x5b7520`,
362 raw bytes and 13 matching blocks) by restoring its retained set-distance
helper. It also raises the terrain-painter constructor from 23.33% to 91.22%:
both set initialization calls remain out of line and vector insertion expands.
These are consequences of a shared value-copy boundary; no STL body or inline
control changed. The map size accessor and terrain-brush destructor currently
dip, with their 100% peaks retained. `createRiver` remains at 85.9575%.

**Corrected 2026-09-12.** The grid copy constructor was the wrong boundary.
Retail's `at()` (0x4fa050) and `getSize` (0x532240) copy `TRmgGridPoint`
memberwise, which no written copy constructor reproduces in either field
order, and the retained 22-byte body at 0x4fa520 is the conversion from the
signed `TPoint` that refresh calls after the retained `TPoint::operator+=`
(0x4fa540). With the trivial copy the brush destructor, `at()`,
`clearRmgLineRectangle` and `getSize` are exact and the river-painter
constructor stays exact; `changeTerrain` and `buildNeighbourKinds` lose the
45-unit drains their decisions leaned on (81.33% and 77.66%) and need their
own budget evidence. The measured alternatives are recorded beside
`TRmgGridPoint` in rmg.h.

### Scalar read boundaries affect an earlier alternative branch

`TSeerHut::load` (`0x574a90`) reaches 100% from 35.38% when its single-byte
reads call an ordinary helper returning `unsigned char`. All reads keep their
order and width, including the discarded legacy byte. Later helper calls in
the modern-format branch change the budget available to the earlier legacy
quest constructor. Its four allocator constructors and artifact insertion
now remain out of line, matching retail; the frame shrinks from 0x1c to 0x14
and all ten CFG blocks and three EH states agree.

An unused helper leaves the flattened form byte-identical. Returning a masked
integer reaches 99.9309%. Deleting the entire modern branch from the flattened
form does not restore the boundaries: the quest constructor still has the
1000-unit floor budget to itself. That control tests caller size, but does not
rule out missing helper calls sharing the nested budget. The helper's original
name is unknown; Dreamcast's older reader handles a different 24-byte POD.

### Redundant source clamps can select an exact caller

Dreamcast's clipped view-world scaler clamps each destination coordinate
at both bounds (`viewwrld.cpp:190-198`), even though its entry guards make
the upper clamps redundant. Restoring those two `else if` arms closes
`VWDrawUnderlay` (`0x5f9ed0`) from 43.11% MAX to 100%: all 784 bytes match
after resolving 21 relocations. The retained scaler (`0x5f9d90`) still
matches all 316 bytes after eight relocations. VC6 removes the redundant
checks from that body, while their source cost changes its inline decision.

Earlier probes emitted extra checks and lowered scores. With the recovered
bitmap accessors and paired entry guards, that result no longer holds.
Revisit a rejected positive source fact when its compiler inputs change;
an earlier candidate's redundant branches do not prove a revision removed
the source statements. Omitting the clamps is the 38.55% current control;
independent upper-bound `if`s are byte-flat, but Dreamcast supplies the
`else` relationship. The road and river renderers dip to 98.25% and 98.08%,
with their 99.54% and 98.54% peaks preserved.

### Bitmap accessors recover three different cleanup decisions

`ShowVideo` (`0x598af0`) reaches 100% without changing its ordinary cleanup
helpers. Calling the canonical `GetPitch`, `GetHeight`, and `GetMap(0, 0)`
at its three buffer setup sites changes the root candidate count from 3 to
12 and the initial budget from 1000 to 1030. C2 then makes the three distinct
`VideoClose` expansions that retail requires:

| Close site | Nested budget | `VideoResume` (cost 103) | `CloseSmacker` (cost 62) |
| :--------- | ------------: | :---------------------- | :---------------------- |
| Initial close | 82 | Called | Expanded |
| Audio-open failure | 80 | Called | Expanded |
| Video-open failure | 105 | Expanded | Called with 2 remaining |

The final resume expansion leaves only one unit for its nested
`VideoSoundOnOff` (cost 57), so that call also remains, as in retail.
The accessor change alone reaches 88.66%; keeping the original x/y arguments
live through both final buffer calls reaches 95.42% and all 42 matching
blocks. Assigning the pixel format before the frame-advance flag closes the
remaining register schedule: all 901 bytes match after 91 relocations.

Only dimension accessors give 76.00%; only the map accessor gives 67.31%.
These controls identify the complete buffer interface and its actual inline
sites. Counting callers elsewhere in the TU did not restore these decisions.

### Repeated tile operations expose shared helper boundaries

`PaintPoint` (0x5b4b20) and both update paths in `PaintTransitions` (0x5b5a70)
write the adapter, then refresh the packed cache with validity first and four
field setters. An ordinary shared `SetTile(point, tile)` preserves that
operation and raises `PaintPoint` from 78.4213% to 92.2405%. Flattening the
body into its callers changes later set and gap-predicate expansions.

The same callers compute special-frame strength before loading the base-frame
rule's virtual receiver. A shared `SelectBaseFrame(point, terrain, oldFrame)`
captures the terrain index across that call and preserves this evaluation
order. With a named frame result and scoped neighbour points, `PaintPoint`
reaches 95.3146%. `PaintTransitions`, which initially fell to 38.6271% when
the tile writer was recovered, returns to 74.7320% with its proven unsigned
grid interface intact; its 74.7623% historical peak remains banked.

These are retail-derived boundaries with provisional names and no Dreamcast
counterpart. The remaining `PaintPoint` expansions are documented beside the
function. No inline keyword, pragma, or unused operation is added. Recovering
one common operation can expose another missing boundary in a different
caller; preserve the stronger interface while checking that collateral.

### Coordinate construction affects later nested calls

The grid translation used by `PaintPoint` can initialize its working value
with the retained two-reference coordinate constructor before applying the
offset. This leaves the arithmetic expansion unchanged but restores the final
`GetPackedCell` call at retail 0x5b509e, raising the caller from 95.3146% to
97.0506%. The first neighbour read still expands `GetPackedCell`, and the
inner set erase still expands the three-argument distance wrapper. Its frame
and original-x temporary remain different. This supports the constructor
boundary, without establishing original local names or a free/member addition
interface: a free addition taking both operands by reference is byte-neutral.

Named coordinate values, named cache indices, tighter tile scopes, separate
nearby assignment, and early-continue loop guards are also byte-neutral. An
explicit grid copy constructor instead introduces a retained call absent from
retail. Giving the shared tile writer a value argument adds an entry copy;
adding an aggregate packed-cell writer retains that method where retail has
field stores. Neither is evidence for replacing the existing writer interface.
Recovering the retained neighbour-queue body is neutral for `PaintPoint`, so
its former declaration-only state does not explain these remaining decisions.

### Measured budget comparisons in the terrain painter

The gated [C2 shim trace](shim.md#4-gated-inline-budget-observations) reads
actual candidate costs and budgets from the configured terrain compile.
For `TRmgTerrainPainter::paintPoint` (prior role `TRmgTerrainPainter::PaintPoint`,
retail 0x5b4b20) at the earlier 97.0506% checkpoint, the front-end caller
estimate is 933 and the initial budget
is 1,866. At the first eight-neighbour terrain comparison, `getPackedCell`
has cost 90 and budget 106 at depth 2. At the inner set erase, the three-argument
`_Distance` has cost 41 and budget 45 at depth 3; its four-argument child
has cost 45 but only 4 budget units. Those readings explain the two observed
unwanted expansions. The final rule read gives `getPackedCell` only 73 units
and correctly retains the call.

Both compiled objects agree outside the COFF timestamp. The painter's lowerCamelCase
method/type names and `m_` field prefixes leave all 70 emitted code sections
unchanged. Source-owned comments preserve the earlier provisional role names;
retail labels and checkpoint rows are regenerated from the new declarations.
The trace measures candidate compiler state, not missing retail source tokens.

A scratch counterfactual separates the two unwanted inline copies from the
storage residual. At the existing `0x19f8c` hook, reject the first depth-two
`getPackedCell` and the following three-argument `_Distance` by returning to
the compiler's rejection path at `0x19a94`. Charge their original costs (90
and 41) to the current budget before rejecting: their baseline child
expansions are all free, so this preserves the later budget decisions.
This is deliberately a modified-compiler experiment, outside the passive
trace command and the matching build. Its normal-shim restoration is mandatory.

The diagnostic reproduces all 56 named/virtual retail call sites in order,
including the correct distance overload, yet still has a 0x54-byte frame
(retail 0x50) and omits the original-x store at 0x5b4e3f. Thus neither storage
delta can be attributed solely to those inline copies. The ordinary byte-checked
`/Z7` object records the tile at EBP-0x54, the neighbour mask at EBP-0x38,
and all five scoped nearby points at EBP-0x28; it omits the optimizer's
unnamed temporaries, so those records do not identify the extra allocation.
A lexical `inline_depth(1)` at the outer terrain read is byte-neutral because
the nested call retains its own lexical allowance. Flattening just this read
and pinning its cache call changes the caller's budget and later calls, so it
is not an equivalent control. Both source pragma probes were removed.

### Recover the tile constructor and terrain predicate together

Superseded 2026-12-11 (0a90195cd): `_placeTile` (formerly `paintPoint`) now
compares the neighbour's terrain with the paint terrain in place, as the /Od
SoD 3.1 body does; `isPaintTerrain` had no native record and is gone. The
measurements below are kept as inliner evidence.

`paintPoint` now constructs a base tile from terrain/frame and tests matching
terrain through an ordinary `isPaintTerrain(point)` helper. That helper calls
both `getTerrain(point)` and `getPaintTerrain()`. Each operation has a meaningful
value; no dummy call, assertion, or inline control is present. Names and the
interface remain retail-derived hypotheses, since this TU has no DC counterpart.

The individual controls explain why a lower intermediate score did not reject
these boundaries. Before the point-copy recovery, the two-accessor predicate
alone restored the first cache call but freed enough budget to expand the final
one (96.6293%). The tile constructor alone prevented the inner tree find from
expanding (85.7667%). Together they retain both desired cache calls and expand
the tree find (98.2893%). The constructor's two-argument zero-flip form, explicit
default flip arguments, and the existing flip-value factory leave the score unchanged.

With the comparison-return predicate, recovering point-copy initialization
and the base tile's lifetime reached a full checkpoint of 99.5570%. The gated trace now reads caller cost 920, initial
budget 1,840, and base-tile constructor cost 52. The first cache read gets 48
units at depth 3, so the cost-90 `getPackedCell` stays out of line. The two
interior rule reads get 122 and 109 and expand it; the final rule read gets 77
and retains it. The inner distance wrapper still receives 47 for cost 41 and
expands, leaving only 6 for its cost-45 fourth-argument child. Its unwanted
expansion is still a real residual, despite report-level relocation agreement.

The trace object matches all 56,600 reference bytes outside the COFF timestamp.
Renaming the recovered terrain-tile type and its fields leaves all 74 named
function sections byte-identical. Full build and raw checks preserve the cache
reader/initializer, gap predicates, coordinate constructor/comparator, both
worklist destructors, and the exact 1,516-byte water-border repair.

### Recheck storage after changing a later inline decision

At the 99.5570% terrain-painter source, the retained three-argument `_Distance`
body reproduces all 43 retail bytes at 0x5b8c70, including the resolved iterator
increment call. The caller still expands that wrapper into the four-argument
version. Its identity is therefore independently established; report-level
relocation agreement does not settle the caller's overload.

A new scratch compiler control rejects only that eligible depth-three wrapper,
charging its original 41 units before the rejection. The source already retains
the first cache call, so the old two-site control must not be reused unchanged.
This diagnostic reaches retail's 1,483-byte function length and restores the
three-argument call. It also changes the earlier direction pointer from EDX to
EBX, changes the point-translation schedule, and changes the loop backedge's
registers. Both cache multiplications still load y before width. Correcting a
later inline decision can therefore change earlier storage; a near-exact
translation sequence is not an invariant across that decision. The diagnostic
object never enters objdiff or the checkpoint, and the normal shim is restored.

The ordinary TU definition of `getTerrain` preserves the 99.5570% caller and
both exact worklist destructors. Moving the body adds its ordinary candidate
section; all existing C++ function sections compared with the banked trace
retain identical code bytes. Retail proves the shared accessor role but not
an explicit source `inline` qualifier. Neutral source-form controls and
the point/flip-construction failures are recorded beside `paintPoint`, rather
than inferred to be compiler limitations.

### A guard-return predicate crosses the free-expansion cutoff

Superseded 2026-12-11 (0a90195cd): `_placeTile` (formerly `paintPoint`) now
compares the neighbour's terrain with the paint terrain in place, as the /Od
SoD 3.1 body does; `isPaintTerrain` had no native record and is gone. The
measurements below are kept as inliner evidence.

`TRmgTerrainPainter::isPaintTerrain` exposes the remaining distance-wrapper
boundary through ordinary source control flow:

```cpp
if (getTerrain(point) == getPaintTerrain())
    return 1;
return 0;
```

The comparison-return form costs 38 and is free under the cutoff of 40. The
guard-return form costs 47 and is charged. The unchanged `paintPoint` root
still costs 920, but the inner cost-41 `_Distance` wrapper now receives only
38 units and stays out of line, exactly as at retail 0x5b4f7f. The preceding
tree find still expands. This is a meaningful predicate body, with no dummy
operation, assertion, pragma, or compiler modification.

Keeping the separate named point return initially leaves 99.0163% because
this later call decision changes the direction-loop registers. Returning the
compound translation (`return result += offset`) after the recovered coordinate
copy initialization restores them and reaches 99.9204%. The point-addition cost
is now 60 rather than 63. The first cache read receives 46, the two interior
copies 115 and 108, and the final cache read 76, against a cost of 90. Both
distance calls retain the three-argument wrapper, at budgets 18 and 38.

The final passive trace reproduces all 56,910 object bytes outside the COFF
timestamp. A separate raw audit resolves all 61 named relocations in the
1,483-byte caller, admitting only the correct distance overload. Exactly eight
bytes remain different: the two cache products at 0x5b4f06 and 0x5b4fee load y
then multiply by width, whereas retail loads width then multiplies by y.
Every other opcode, immediate, stack displacement, branch/call target, and
data operand agrees. A lower intermediate score therefore did not refute
the corrected call boundary, and the old named-return result did not survive
that change in compiler state.

### Neighbour lifetimes and dimension accessors affect an earlier vector fill

`paintTransitions` (0x5b5a70) constructs scoped neighbour coordinates from
the current x/y values, then uses the canonical `operator+=` with a `TPoint`
offset. This restores retail's retained vector `_Ufill` call and raises
74.7320% to 81.5196%. Returning a translated point expression introduces
retained copy/translation calls absent from retail (74.9229%); constructing
each local through the point copy constructor gives 78.6334%.

Reading the painter's dimensions through ordinary `getWidth`/`getHeight`
accessors then reaches 84.0645%, with 68 blocks against retail's 66. The
unused-definition control is byte-identical to 81.5196%, so the accessor
calls, rather than additional declarations, explain the improvement.
The private TU build reproduces the successful 2240-byte probe body exactly.
These are provisional retail-derived interface names; this RMG compiland
has no Dreamcast counterpart.

The passive trace records caller cost 1907 and initial budget 3814. One
cache decision remains different: the right-edge southwest read gives the
cost-90 `getPackedCell` 104 units and expands it. The following bottom-edge
reads receive 127 and 145. The trace reproduces all 58,504 object bytes
outside the timestamp; source spelling and codegen for the remaining
decision are still unresolved.

### Restore the outer helper before diagnosing a nested inline limit

`consider_hiring` (0x431800) had copied `totalArtifactValue`'s two loops into
its body and pinned the equipped-slot valuation. Restoring the existing
ordinary helper call, proved by Dreamcast ai_player.cpp:4483, removes the pin
and raises 75.3838% to 89.7071%. The backpack valuation expands but its
`game::GetHero` stays out of line; the equipped-slot valuation remains a call.
The old flattened body could not reproduce those contextual decisions.

The final 100% source also preserves Dreamcast's player reference and named
creature-cost row (int-width in retail), initializes the best-town pointer
before the search object, and uses one best-value variable for both the
initial threshold and town search. From the single-best-value form at
95.8822%, omitting early best-town initialization gives 98.4815%; omitting
the named cost row gives 97.4007%. These source controls matter after the
helper boundary is restored, even where earlier flattened-body probes failed.

The pinned VC6 passive trace reproduces all 156,794 object bytes outside the
timestamp. The exact caller costs 559 with budget 1118. `totalArtifactValue`
costs 141 at depth 1. Its first cost-133 artifact valuation receives 244 at
depth 2 and expands, while nested cost-41 `getHero` receives 27 at depth 3
and remains a call. The equipped valuation receives 111 and remains a call.
All 41 retail blocks agree, with no remaining call-target differences.

## 7. Using it

```sh
# the validated rule, replayed:
python3 -m homm3.vc6.inline_model --predict --selftest

# what does the model say for a caller? (cb values from `homm3 vc6 cb`)
python3 -m homm3.vc6.inline_model --predict --spec sites.json
#   {"caller_cb": 235, "sites": [{"name": "kill", "cb": 80,
#      "sites": [{"name": "get_total", "cb": 46}]}, ...]}

# read any function's front-end cost, per source line (§4.1):
homm3 vc6 cb UNIT --fn NAME --explain

# diagnose calls and capture the actual C2 budget inputs:
homm3 vc6 predict-inline 0x548df0 --trace
```

The Ghidra evidence regenerates with
`python3 scripts/homm3/vc6/ghidra_scripts/inline_probe.py dump|refs|callers`
against the persisted atlas project (never re-analyze; `atlas --regen
--reimport` owns that).

### Canonical construction can restore a nested inline boundary

`advManager::DoEventArtifact` (0x49f7e0) reached 85.81439% from banked
78.1174% after recovering its nested helper calls and the source operations in
`advManager::GiveArtifact`. Dreamcast events.cpp:481 proves construction with
`ARTIFACT_NONE`; line 483 assigns `GetArtifactIndex()`. Replacing redundant
sentinel stores and a `memcpy` with those operations lowers the hand-over
helper's traced C2 cost from 133 to 113. Its direct free-artifact expansion has
budget 113, while the two skill-arm expansions have budgets 6 and 4. This
restores retail's expand/call/call decisions without inline controls.

Either redundant initialization or the `memcpy` assignment alone restores the
same 672-byte caller control, which keeps all three hand-over calls. The
canonical caller is 752 bytes including alignment, SHA-256
`8282bef18e0cd334fc454b975f8fb68cb53f1358c711d79fc616756b44e1198b`.
The remaining differences are early short loads and unmerged skill-success
tails. Inspect the callee's recovered operations before treating a small
nested-budget miss as unavoidable compiler state.

### A byte-inert caller probe does not establish the small-free class

The campaign-header destructor (0x4886a0) previously inferred that `freeData`
was in C2's cost-at-most-40 class because extra free/charged caller sites did
not prevent expansion. The 2026-09-07 passive trace measures cost **101** and
site budget **752**, with the state gate allowing expansion. Nested `clear`
expands `erase` at cost/budget 69/144, then retains `_Destroy` at 49/29.
Those observations replace the inferred cost bound; an unchanged result from
a caller probe alone cannot identify which inline gate admitted the callee.
The measured caller is 368 bytes including padding, SHA-256
`4cd34e2faf32b5283dd26976c49e3e8286cfb5f5487fbdca9eb0e067ba8f63df`.


### Default construction can differ from an explicit zero argument

`GameSelectionHeadersStruct` (0x578e00) reaches 100% when its nested
`NewSMapHeader` uses the default `std::bitset<156>` constructor instead of
`bitset(0)`. Both zero the bits. In the pinned VC6 BITSET, the unsigned-long
overload also contains a loop that loads set bits from its argument; C2 counts
that body before eliminating the loop for zero.

The passive trace measures cost 95 for the value constructor and 34 for the
default constructor. With `bitset(0)`, the second string assignment's
`assign(ptr, size)` gets budget 41 against cost 69 and remains a call, giving
73.1483%. Default construction gives the two sites budgets 68 and 137:
retail's first call remains, and its second expansion appears. The nested
`_Grow` stays a call (cost 301, budget 68). All six retail CFG blocks agree.

This closes a function previously attributed to unrelated declaration-state
changes. No added types, inline controls, or flattened helper bodies are
needed. The normal TU build and passive trace reproduce the exact 608-byte
padded caller, SHA-256
`1410609cf6a3b14cae54bc40945c85bd38d6c8d127bfc26973b5572f49918094`.


### Restore predicate calls before forcing a nested call

`combatManager::simulate_melee_attack` (0x4224e0) reached 100% after restoring
Dreamcast's `army::Is` and `combatManager::ValidHex` calls, the retail
positive post-decrement loop test, and the separate breath-coordinate
statements at DC ai.cpp:2473/2474. Replacing the predicates with raw shifts
and comparisons had left too much budget for the first nested fire-shield
calculation. The prior note incorrectly concluded that this site needed a pin.

The exact caller costs 376 with initial budget 1000. Inside the canonical
`simulate_simple_attack`, `compute_fire_shield_damage` costs 143: its multi-head
site receives 139 and stays a call; its plain-attack site receives 157 and
expands. Predicate/loop recovery alone reaches 97.0988%; separating the two
adjacent-cell calls fixes the remaining direction lifetime and reaches 100%.
All 36 retail CFG blocks agree. The verified padded body has 704 bytes and
SHA-256 `6abb39482afe1d855242d8803dc124a085ade6bfb86d3b1f6d5e8a8bfa134449`.


### Recover iterator traversal before tuning inline budgets

`InitializeArtifactTraitsTable` (0x44cd50) had flattened its Dreamcast-proven
static `InitializeArtifactTraits(int, const vector<char*>&)` and replaced the
Complete combination-artifact traversal with a scalar bit loop. Two invented,
compile-time-dead diagnostic calls had raised that version to 80.5129%.
Removing those calls alone gives 76.87327%; they have no source evidence.

Retail 0x44d063..0x44d0bf compares both a bitset owner and offset with an end
iterator, searches through `bitset<144>::test`, copies the found offset, then
checks the end again. A const iterator with `find_if` and an identity predicate
reproduces that sequence. Plain `find(..., true)` emits `cmp al,1 / je` where
retail uses `test al,al / jne`; putting find in the increment duplicates the
initial search and loses the shared loop. The iterator and predicate names are
provisional; their operations are supported by retail.

Keep the static helper's two parameters. Complete's pooled string copies can
stay in the caller, while the helper owns cost, slot mask, class and defaults.
This boundary, the iterator search, a component-traits reference and separate
name/description pointer loads reach 81.376236% without a carrier or pragma.
The remaining nested mask `_Tidy`/equality calls and late range-error code
still differ. A helper with an extra buffer reference and the iterator reaches
80.19802%; the scalar traversal with that helper reaches 73.65148%.


### Early returns in a source helper can restore its nested scan

`TSingleSelectionWindow::GetHeroName` (0x58d1f0) flattened `GetHeroInPos` and
reached 80.5798%. Restoring the call initially lowered it: with the recovered
caller scopes and named map references, C2 gave `GetPlayerInPos` budget 73
against cost 75, leaving that scan out of line at 64.6117%.

Dreamcast `GetHeroInPos` lines 8151..8162 first handles generated/random
heroes with two early returns, then returns the fixed hero or selected hero.
The assignment/else chain had changed that source structure. Restoring the
returns expands `GetPlayerInPos` naturally and raises the caller to 88.12766%.
Both map tree finds now stay out of line, as retail requires.

The remaining difference was independent of inlining: retail's fallback names
at 0x58d294 and 0x58d3b4 directly index the hero array. The introduced `getHero`
accessor added a -1/null check after each map call. One direct array access gives
94.11702%; both give 100%, with all 39 retail CFG blocks exact. Preserve the
selection helper and its scopes rather than flattening it to avoid the dip.


### Preserve the value-returning wrapper around min/max

`TViewWorldWindow::update_radar` (0x5fc8f0) stopped at 80.75% with four
16-bit selected-operand loads where retail uses DWORD loads before inserting
10-bit coordinate fields. The local clamp templates returned references to
by-value parameters. Those templates had collapsed two distinct interfaces.

Dreamcast `includes.h:97,114` records `int max(int,int)` and `int min(int,int)`;
their bodies call the reference-returning `_cpp_max`/`_cpp_min` selectors.
Using the existing `homm3_minmax.h` wrappers restores both the operand stack
homes and value-returning boundary, reaching 100% with all 17 CFG blocks exact.
The earlier cast/type-width probes targeted the consequence of the wrong
wrapper signature. Restoring the DC-proven `DrawWindow()` call is byte-neutral;
its ordinary body expands while `VWCompleteDraw` remains a call.


### Separate input/output cursors can identify a missing transform

`hero::update_spell_list` (0x4d95d0) reached 81.04% with hand-written spell-grant
loops. Retail keeps an input cursor and a separately homed output cursor in
each loop, alongside a bitset owner/offset. Its bounds check runs before the
logical OR, although the bit value test can still short-circuit. A scalar
`*dst = *dst || granted.test(spell)` loses both properties.

Binary `std::transform` with the existing `bitset_iterator<70>` and
`std::logical_or<bool>` reproduces the two loops and reaches 100%. The apparent
20-byte stack-frame deficit (0x48 versus 0x5c) disappears with the iterator and
algorithm locals; it did not require an extra container copy or artificial
lifetime extension. `logical_or<unsigned char>` emits identical bytes, so that
functor type cannot be distinguished by this match. Dreamcast proves the older
spellbook/artifact operation; Complete's generic and combination grant loops
are reconstructed from retail.


### Restore output stores before blaming an inline tail merge

`army::ValidAttack` (0x523bb0) stopped at 81.0407% with duplicated fragments
of `GetAdjacentCellIndex`. The source had flattened three adjacency calls,
the `ValidHex`/`hasArmy` predicates, and the output stores. Its comment called
retail's shared tail unreachable by VC6.

Dreamcast path.cpp:159..223 writes each adjacency result through the output
pointer, then validates and reads that location. Restoring those stores and
the canonical calls reaches 95.4651%; C2 now shares the wide-direction tails.
Dreamcast also initializes the adjacent-cell local before the wide-creature
branch. Restoring that lifetime reaches 100%, including retail's earlier
facing load. Replacing `GetAdjacentCellIndex`'s explicit bounds guards with
its DC-proven `ValidHex` call leaves the caller bytes unchanged. Complete's
`is_enemy` call remains: retail proves that revision of the enemy criterion.


### A do/while scope can retain invariant table stores inside the loop

`iconWidget::NextRandomFrame` (0x4eb060) stopped at 81.0449% with its local
odds table initialized inside a `for (;;)`, followed by a frame-count test
and `break`. VC6 moved every table store before the reroll loop, while retail
reinitializes the table on each attempt. Earlier goto, constness and inline
budget probes had not changed that motion.

Dreamcast's table scope closes at 0xd9e86 before the `GetNumFrames` condition
on source line 546. A `do { ... } while (getNumFrames(chosen) <= 0)` preserves
that boundary and reaches 100%. It also restores the 0x5c frame and the saved
`this` pointer because the repeated constants now live across `random`.
Reusing the result variable for the random roll, or spelling the transition
conditions as the Dreamcast conjunctions, leaves those exact bytes unchanged.
The table's const anonymous aggregate and ordinary helper calls remain intact.


### Error-arm helpers can determine later vector expansion

`TSingleSelectionWindow::OnGameHeaderInfoInitMsg` (0x58a440) flattened both
`CBadVersionMsg(version, text)` and `OnBadVersionMsg`, although Dreamcast lines
7031/7032 name those calls. Restoring the ordinary constructor alone raises
81.3049% to 94.8089%; restoring only the handler gives 87.5488%. Together they
reach 99.8008% and restore retail's later vector copy, erase and size calls.
The error arm's zero-register and text-load differences disappear too.

The last difference is statement order: retail loads `numMaps` before the
window's net-game flag store. Moving the count declaration before that store
reaches 100%; introducing a separate flag local instead gives 97.1951%.
The constructor remains an ordinary two-argument function with its CNetMsg
initializer and two bounded copies, at its original source position among
message constructors. No inline-depth control is needed.


### Return expression and original guard scopes jointly control tail merging

`combatManager::is_computer_action(const army*)` (0x474bf0) stopped at 81.3696%
with a supposed VC6 merged-return limitation. Its source had moved the
repeated go-solo/control guard after the switch and expanded the final logical
return into `if (...) return 0; return 1;`.

Dreamcast command.cpp:946..984 keeps that guard inside each arm, and line 989
returns the player/human logical expression. Retail distinguishes that final
full-EAX result from its earlier AL constant returns. Restoring only the guard
scopes scores 74.6377%; only the logical return scores 79.2391%. Restoring both
reaches 100%: VC6 merges the repeated guards while preserving the machine-arm
return blocks. The canonical `get_controlling_side()` call replaces the flattened
hypnotize expression without changing the exact bytes. Neither individual
score dip disproved the recovered source structure.


### Constructor return temporaries can remove a false register-allocation wall

`game::get_underground_gate_exit` (0x4cde40) stopped at 81.4103% with invalid
coordinates assigned into its result local before returning. That kept the
result's high word live across map indexing, introduced another saved register,
and reused the cached word where retail reloads an invalid-result temporary.

Dreamcast game.cpp:11666/11675 instead returns a three-coordinate `type_point`
constructor. Restoring those two returns alone reaches 100%. Retail's masks
prove the arguments are 255, not -1, despite the signed packed fields.
Restoring the remaining copy initialization, const `NewfullMap::cell(x,y,z)`
call through its private `zCell` helper, const game signature and separate
hero-trigger early return preserves the exact bytes. The recovered zCell
expression `cellData + x + y * size + z * size * size` and the factored
indexing form emit identical caller bytes. A combined hero/gate condition
is byte-identical as well.


### Restore an accessor before diagnosing distant intrinsic-copy joins

`TTavernWindow::SetRolloverText` (0x5d7920) stopped at 81.4136% with a folded
hero/name address and a different shared `strcpy` expansion. Restoring the
portrait's Dreamcast-proven `game::GetHero` call alone reaches 100%, including
the split `lea hero; add 0x23` and retail's gold/rumour/default copy join.
A named pointer to the flattened array entry had not reproduced that boundary.
Restoring the hire arm's getter leaves the exact bytes unchanged.

Complete retains one named recruit pointer across `getClassName`. Repeating
the getter inside both sprintf arguments, as in the older DC direct class-table
expression, retains two pointer calculations and null branches before the call
and scores 91.6049%.
Retail's saved ESI pointer proves the required lifetime. The different DC
broadcast-text and redraw arguments are also excluded by the retail call edges.


### Recover the induction type before spelling the optimized loop by hand

`town::get_build_cost` (0x5c1180, compact resource-list overload) stopped at
81.4912% with an explicit cursor and seven-entry down-counter. Its register
allocation was blamed on front-end handle state. Dreamcast town.cpp:2230
instead uses an indexed loop with a signed short resource id; its increment
sign-extends a word.

Restoring that loop reaches 100%: VC6 derives retail's cursor, down-counter,
and reuse of the dead building argument slot. An indexed int loop gives
77.4561%, so the induction type is essential even though retail's optimized
counter runs in a full register. Incrementing count in the amount subscript
or as a separate statement produces identical bytes. Restoring the proven
`EGameResource*` output signature and its enum conversion is byte-neutral.


### Loop scope and message-helper structure can jointly restore register roles

`THeroScreenWindow::update_slot` (0x4daf90) stopped at 81.7% with its saved
register permutation attributed to C1 handle state. The message helper had
an unsupported inline keyword, redundant constructor stores, and its final
`WIDGET_DRAWN` assignment moved outside the original branches. Restoring the
ordinary helper and Dreamcast's branch-local stores reaches 91.3%; restoring
`getArtifact` calls alone is byte-neutral.

Complete's reverse scan initializes to 19 and decrements before testing its
bitset. An index declared before `while (true)` reaches 100% with the recovered
helper, including retail's register roles and separate exit reloads. A `for`
with its index scoped to the loop scores 74.7688%, with the decrement either
as a statement or in test(). The DC-proven TArtifactSlot/TArtifact interfaces
leave the exact bytes unchanged. Preserve Complete's call to the extended
artifact-eligibility method in place of the older DC predicate.

## Fluent setters restore the caller's nested bitset decisions

The objects.txt row extractor (0x514b80) reached 100% from 81.7405% by
restoring ordinary fluent setters for passability, terrain, recommendations,
object type, subtype, slot category, and underlay. Retail retains the image
and trigger setters; its recommended-terrain intersection immediately before
an overwrite also exposes the invariant maintained by a terrain setter.
The full chain retains retail's bitset union and intersection calls while
expanding string destruction. With the same declarations, flattening the
setter calls and default-constructing the input masks scores 76.63784%.

The earlier three unsigned-long zero constructors had compensated for the
flattened boundaries. They score 87.57838% with the restored chain, whereas
default constructors reach 99.89189%. Converting the two nine-bit inputs to
ten-bit masks as temporary setter arguments reaches 100%; named conversion
locals leave different stack slots. The chain evaluates the recommended
terrain argument before legal terrain, explaining retail's conversion order.
Explicit bitset temporaries and implicit unsigned-long conversions emit
identical bytes. These setter names remain provisional for this Complete-only
compiland; no new retail function claims are needed.

## Preserve an aggregate assignment before forcing its setter inline

`AI_choose_destination` (0x42e0b0) had forced both ordinary source helpers
inline and pinned eight nested statements. Dreamcast's fieldlist already
identified `searchArray::valid_rectangle` as a `tagRECT`, but the header had
split it into four longs. Its reconstructed setter consequently performed
four assignments instead of the single statement at FindPath.h:258.

Restoring the aggregate and header assignment reaches 82.96397%, above the
81.88646% prior MAX, with ordinary `mark_strategic_map`/`unblock_lith` and the
proven `game::get_cell` call. The four-assignment ordinary form reaches only
78.54367%; its setter costs 62 in the trace against a budget of 47 and stays
out of line. Header and out-of-class aggregate assignments are byte-identical.
Removing the eight pins is also byte-identical after restoring ordinary
helpers. The missing fourth unblock cleanup call remains unresolved.

This TU's `cppMin`/`cppMax` selectors also returned references to their own
by-value argument copies. Reference parameters repair those lifetimes without
changing this function's bytes. Do not preserve dangling selector references
or replace an aggregate with scalar fields merely to avoid a header dependency.

### Artifact initialization can decide a later string cleanup boundary

`hero::initialize` (0x4d8720) had been described as a string-inliner wall:
retail retains two `basic_string::_Tidy` calls, while the reconstruction
expanded the first into a delete path. DC hero.cpp:1260-1262 proves a
`SetPrimarySkill` call and a signed-short loop index; restoring them first
reproduces the retail stats loop and raises 82.8591% to 85.6745%.

Changing the two artifact arrays from per-element default construction to
`std::fill` then restores both string cleanup calls and reaches 91.0235%,
without changing the string assignment. The remaining array pointer-end
guards differ from retail's counted loops. `fill_n` is not equivalent for
code generation: VC6 turns it into overlapping `rep movsd` fills (79.5302%).
An explicit `ARTIFACT_NONE` constructor and a literal empty string are each
byte-flat against the per-element-loop candidate. Diagnose preceding source
operations before treating a nested library decision as fixed compiler state.

### Compound bitfield updates can cross a nested constructor frontier

`advManager::ShowRoute` (0x418dd0) reaches 100% from 83.0188% by restoring
Dreamcast's canonical helper calls, function-scope locals, point assignment,
and separately evaluated route-array pointers. The private clearing helper
was a duplicate of `HideRoute`; restoring the member's own `CompleteDraw`
and `updateScreen` calls makes the earlier “unreachable constructor” diagnosis
obsolete. The point-site depth pin and both drawing-helper pins are removed.

With ordinary helpers, a single conditional expression for the DC `wStat`
local reaches 96.3861%. Writing the two bitfield coordinate steps as `+=`
then reaches 100%. Passive C2 traces show why: explicit `x = x + delta` gives
the constructor in `get_target` budget 62 against cost 59; compound updates
give it 58, so it remains a call. The later `get_location` constructor receives
66 and expands, exactly as retail requires. The prefix loop decrement is
byte-flat. Both source forms have the same coordinate semantics, but different
pre-inline costs; no dummy expression or artificial declaration is necessary.

The final production object matches all 47 CFG blocks, 30 branches and three
returns. Removing only the point pin had scored 79.3968%; restoring canonical
calls while leaving `HideRoute` flattened scored 60.9062%. Restoring the full
helper chain reaches 89.6300%, then removing the `CompleteDraw` pin reaches
95.2198%. Removing the `updateScreen` pin at that checkpoint is byte-flat.

### A generated destructor match does not establish its source owner

`get_cure_value` (0x439c30) reaches 100% after restoring `army::~army` as an
ordinary definition in `army.cpp` and reading the top-creature damage before
forming the healing sum. Retail places the destructor at 0x43d400, immediately
after `army::army()` and before `army::play_sample`. The earlier COMDAT pairing
correctly identified its member teardown, but attributed it to `ai_tactical`
because that object happened to emit an implicit copy.

The ordinary Army-owned destructor matches its retained retail body at 100%.
A same-TU definition is the negative control: VC6 expands it into the caller,
scoring 39.4773%, just like the implicit destructor. The separate owner retains
the call and reaches 97.6705% without an inline pin. This ownership is inferred
from retail order and the caller controls. Dreamcast attributes its older
destructor to an `ai.cpp` use site; that does not establish ownership in
Complete, which added resource-owning members.

The last difference is source evaluation order. DC 2196..2199 reads mastery,
then the top-creature damage, then forms the power sum. Naming the damage
before that sum restores retail's mastery in EDX and damage in ECX. A mastery
local alone and an unnamed min expression both score 86.8523%; compound-adding
power scores 93.7045%. The order with the earlier damage read reaches 100%.
The DC guard also assigns zero to the healed amount instead of returning;
retail merges that assignment into its common destructor path.

Equivalent control-flow spellings can change a helper's inline decision
without changing its retained machine code. In RMG's `selectPrisonHero`,
splitting `!disabled && --selected < 0` into a nested availability test,
decrement statement and negative test preserves its exact 113-byte body.
It also makes `TRmgPrisonDef::generate` retain the call at `0x5348dc`,
recovering 9.0702% to 63.7193% before constructor refinement. A `continue`
form has the same result; postdecrement and a shared-return form change
the standalone body. Diagnose source control-flow boundaries even when
the callee is already exact; emitted byte size alone does not fix the
compiler's inline cost.

A lexical scope without locals can also change the inline decision.
Dreamcast records the braced conditional assignment in `textWidget`'s
constructor at textwdgt.cpp:64..65. Restoring those braces preserves the
base constructor's 99.9130% bytes but makes `bitmapBackedTextWidget` retain
the base call at `0x5bc7ab`, taking the derived constructor from 0% to 100%.
A four-state control separates braces from assignment syntax: scoped
`m_text = text` and scoped `m_text.operator=(text)` both match; both bare-if
forms expand the base. Explicit default construction of the string is
flat. Preserve evidenced scopes even when they own no source locals.

A retained vector count-insert call does not identify the source overload.
RMG's `placeQuestGroup` at `0x54b300` needs a single-element source insert:
VC6 expands that wrapper and leaves the count insertion called, restoring
retail's boundary and reaching 93.5302%. Calling the count
overload directly expands it into allocation/copy/fill operations and gives
0%. Guard scopes and signed/unsigned index controls are flat. Inspect the
named nested call sequence before treating an emitted overload as the
source-level call.


### A declared-only selector can hide its proven value wrapper

The parked 33-byte clamp at `0x4e6750` is `t_limit` from Dreamcast
`includes.h:124-131` (`dc:0x20d2c`). Its public symbol
`?t_limit@@YAABHABH00@Z` identifies the integer instance returning one
of three incoming references. The scattered local copies and provisional
`cppClamp` declarations had obscured that identity. Retail corroborates the
parameter order, signed comparisons, returned pointer and `ret 4`.

Keep the template declaration. Neither the SH4 nor VC6 public spelling above
distinguishes a function template from a non-template integer overload:
Dreamcast's `std::copy` instances also have ordinary-looking names. A VC6
control gives the same public name, raw helper bytes and hero/viewarmywindow
scores for both forms. The mangled signature proves the instantiated ABI,
not whether the source declared a template.

Dreamcast `limit` at `includes.h:134` (`dc:0x1ef5c`) takes three integers
by value and passes their addresses to `t_limit`. `hero::GetLuck` and both
army-window rating widget helpers call that wrapper. Restoring the canonical
pair in `homm3_limit.h` naturally emits an exact `t_limit` from real callers.
The lower-bound-first if/else scopes agree with the DC source rows; writing
`maximum < value` reproduces retail's upper comparison. The equivalent
`value > maximum` control changes two instruction encodings.

The wrapper also explains `GetLuck`'s three temporary homes. Its DC local is
`int luck`; the previous reconstruction used `long` solely to induce an extra
conversion at the invented direct selector call. The recovered `int` and
`limit` call preserve 88.0650%. Calling `t_limit` directly lowers it to
87.7439%. The one-army and group constructors improve from 90.1633/90.9521%
to 91.2989/92.2569%; bypassing the wrapper gives 88.5008/90.1918%.

Across the affected include closure, `CheckApplyBadMorale` reaches 100% and
`SetupDynamicStuff` improves to 91.8605%. `TownQuickView`'s unchanged body
moves from 93.0922 to 92.8927%; its MAX/HIST remain 93.0922. Keep the shared
source declarations and measure that collateral rather than restoring local
variants to recover compiler state.


The same recovered wrapper resolves `hero::UpdateStats` at `0x4e16d0`.
Dreamcast `hero.cpp:4255/4262` explicitly calls `limit` after `GetLuck` and
`GetMorale`. Replacing the former nested `cppMin(cppMax(...))` calls reaches
100% from 86.0900%. The old reconstruction's extra intermediate load and
store were evidence of a wrong source helper chain, rather than an
unexplained branch-threading limitation.

`hero::UseSpell` also calls a by-value wrapper: Dreamcast line 1505 names
`max`, which calls the reference selector `_cpp_max`. Using the canonical
`homm3_minmax.h` wrapper preserves its 100% match while removing a local
helper that returned a reference to one of its own by-value parameters.
Include the wrapper header after Windows headers so its macro cleanup is
still effective at the caller. Placing it before those headers lets the
Windows `max` macro replace the source call: `UseSpell` falls to 77.0690%,
and its expansion in `fly` falls from 32.6234% to 29.7013%. Correct ordering
restores both previous scores. Every other hero function is byte-flat,
including the two parked hero register-allocation cases.

`match_puzzle` (`0x52cf10`) supplies a concrete argument-copy example.
Dreamcast names two `RECT` locals and global by-value `min`/`max` calls.
Direct internal selectors, explicit `long` conversions and extra caller
locals had recreated only part of that expansion. Restoring the two objects,
recorded assignment order and canonical point/map helpers raises 92.4089%
to 95.3093%. Merely writing `min`/`max` without including their owning header
instead invokes the Windows macros and drops to 73.7542%. Source helper
visibility and object ownership must be checked together.

### Check overload resolution before changing inline budgets

`hero::Fly` (0x4e59a0) had fallen from 100% to 32.6234% even though its
two-statement source still agreed with Dreamcast. A non-const one-argument
`GetManaCost` facade shadowed the const facade proven by `Hero.h:707`.
The tree also carried separate ordinary non-const and inline const bodies
for the three-argument operation. Retail x86 does not establish that
constness distinction; Dreamcast proves one const interface.

Consolidating those into one ordinary const body restores 96.6753%, keeps
the retained mana-cost body at 100%, and restores the point-constructor and
map-cell calls in `fly`. The remaining call was `GetSpellSchoolLevel` where
retail retains `getSpellLevel`. Dreamcast lines 6074 and 6076 put mastery
resolution and cost lookup in separate statements. Restoring that local
recovers all 248 bytes of `fly` while the 239-byte mana-cost body stays exact.
Both `int` and `TSkillMastery` locals work; nesting the call in the array
subscript is the 96.6753% negative control. Other hero scores are unchanged.

Preserve the shared interface, source statement boundaries, and ordinary
helper body. A second overload can silently select a different expansion;
an inline keyword or a flattened caller can conceal that modelling error.

### An earlier pin can suppress a later retained container helper

`readMapPlayerSlot` (0x4c3ef0) expanded the nested hero-identity vector
`_Destroy`, despite its retained retail body at 0x4cfec0. Removing only the
inline-depth pin around the earlier feature-bit test naturally emits all
35 bytes and changes the caller from 67.55869% to 71.60329%. Removing only
the custom-name reader's pin is flat; removing only the shared assignment
pin does not emit `_Destroy`. Removing all three still emits the exact
helper. The caller and shared assignment-caller collateral are recorded
beside their source operations in game.cpp.

The relevant boundary can precede the container operation. Inspect earlier
pragma controls and the named call sequence before attributing non-emission
to the container declaration or adding an emission caller. Here the retained
loop calls a destructor whose retail ICF name is `Sign::~Sign`; its code and
operator-delete relocation are identical to the hero-identity destructor.
That callee identity must be checked before treating the call-name mismatch
as different behavior.

### Release-elided preconditions can retire small-helper overrides

The `GiveSS`, `get_normal_cursor`, `do_purchase`, `compressMsg` and
`GetHeroSpellBonus` controls in [the union/pragma audit](../reconstruction/union-pragma-audit.md#small-helpers-release-verification-recovery)
replace five `auto_inline(off)` regions with meaningful
`HOMM3_RELEASE_VERIFY` input/array preconditions. Each has a possible leading
CodeView gap and a deletion-only negative control. Their bodies remain exact;
every raw section byte, relocation destination and function location in the
affected TUs also agrees with the pinned controls. The gaps do not recover
assertion text, and these results do not license inserting arbitrary void
expressions or asserting optional inputs.

The `get_normal_cursor` hypothesis was subsequently retired: recovering its
native shipwreck trigger check leaves the invariant deletion score-flat across
advmgr. The condition is positive DC/Mac evidence; the line gap alone never
proved VERIFY. See the linked audit for the reproduced control.

Do not conflate release-elided code with preprocessing it out entirely.
`HOMM3_RELEASE_VERIFY` retains the real expression as a void evaluation for
VC6, whose optimization emits no code here. A macro that discards its argument
before compilation cannot supply the same compiler input. Nor does a successful
codegen control identify the historical macro spelling.

The live byte-gated `CheckLevel` traces under the old pin and the `GiveSS`
verification both report caller CB 1452, budget 2904 and the same seven budget
tests. Their `GiveSS` candidate entries never reach a budget test. That rules
out explaining this pair merely by a larger caller budget; it does not yet
identify the complete upstream eligibility decision. Inspect named candidate
sites and saved-body state before turning this observation into a general
inliner rule.

Byte-elided predicates can still perturb unrelated allocation: splitting
`GiveSS`'s combined range check, or combining `GetHeroSpellBonus`'s separate
bounds, changes an unrelated `GiveArtifact` section without changing the
desired call boundary. Measure the full TU, preserve proven source scopes,
and keep checks tied to actual invariants. Assertion spelling is a hypothesis
constrained by source and retail evidence, not a generic substitute for a pin.

### I/O result locals and signed byte conversions preserve saved helper bodies

The three string serializers at 0x4bb990, 0x4bbb60 and 0x4c6010 each record
an `int count` in Dreamcast, with the I/O assignment and result test on separate
source lines. The reconstructed inline-in-condition spellings omitted that
compiler input. Restoring count removes both reader auto-inline fences with
the entire game object unchanged. The writer additionally needs its meaningful
stream verification; either change alone fails to preserve the out-of-line
calls in `SaveSignPool` and `SaveRumours`.

The object writer at 0x503640 is a useful negative control against the idea
that adding count always solves this boundary. Count alone fails, and the
Dreamcast-proven plain-char buffer alone fails. Both together preserve all
mapcell-object bytes and retain `saveMapObjects`'s call without a pragma.
The signed conversion is meaningful source typing even though its final byte
store is identical. No assertion is inferred from either reader/writer's
borrowed boundary row.

Static membership and reference arguments also survived the retail check:
`game::loadString`, `game::saveString`, `NewSMapHeader::readString`, and
`NewfullMap::saveObject` retain all raw section bytes, function locations and
relocation destinations after explicit source-backed symbol migrations.
Two-register `/Gr` is not proof of a free function or a pointer parameter.
The finite families and negative controls are documented in the
[audit](../reconstruction/union-pragma-audit.md#serialization-locals-and-interface-recovery).

## A forwarding overload is not a default argument (2026-12-04)

Two declarations give callers the same short call:

```cpp
void UpdateScreen() { UpdateScreen(0, 0, 800, 600); }      // forwarding overload
void UpdateScreen(int x, int y, int width, int height);

void UpdateScreen(int x = 0, int y = 0, int width = 800, int height = 600);
```

They are one program and, to the inliner, different input. Measured with
`homm3 vc6 cb` on a harness under the game profile (`W::U()` forwarding four
constants, `W::D` with four defaults, `W::G()` forwarding one):

| body | cb |
|---|---:|
| the forwarding overload `U()` itself (frame 12, `this` 5, the call) | 33 |
| caller of `w->U()` (the overload) | 21 |
| caller of `w->D()` (the defaults) | 29 |
| caller of `w->U(0, 0, 800, 600)` (written out) | 29 |
| the one-constant overload `G()` | 27 |
| caller of `w->G()` / of `w->G(0)` | 21 / 23 |

A defaulted argument is charged exactly as a written one: two tuples per
constant, at the call. The declaration costs nothing. So against the default
arguments a forwarding overload changes three inputs of the rule in section 2:

1. **The caller's own `cb` is lower** by two tuples per constant per call.
   Where that caller is itself a candidate elsewhere, its cost crosses
   thresholds: the `cb <= 0x28` free class, the `budget < cb` test, and the
   budget each expansion leaves for the sites behind it.
2. **Each short call is one more candidate site.** The overload is an in-class
   inline with a saved body of cost 27..33: below `0x28`, so it is always
   expanded and never charged to the budget. It still counts in `n`, which
   divides the budget of every nested expansion in that caller
   (`budget / (n - k)`), and it adds its `cb` to `running`.
3. **The real call sits one level deeper.** After the expansion the call to
   the long function is a depth+1 site; where that function's body is visible
   it competes for a nested budget instead of the caller's.

The bytes at the call itself are the same either way, which is why an exact
caller says nothing about the declaration. The difference shows in a third
function. `swapManager::DrawSwapWin` holds one `UpdateScreen()`; it cost 47
with the overload and 55 with the defaults, and retail's expansions inside
`swapManager::OnWidgetDeselect` need it in 52..64 (`IsLeftHero` stays a call
inside `GetOtherHero`, `CNetMsg`'s constructor expands). With the overload
`OnWidgetDeselect` read 88.95%, `IsLeftHero` had no body and
`advManager::SetHeroContext` read 96.65%; with the defaults all three are
exact and the other 35 short callers keep their bytes (e4b1a5f69).

### Evidence that decides which one the source had

A cost that fits is arithmetic, not evidence. Before changing a declaration:

- **Retail** has no body for the short form, and every caller of the short
  spelling, in every unit of every image, passes the same constants to the
  long function. One caller that passes something else, or a retail body, is
  an overload.
- **Dreamcast's CodeView method list** of the class names every *declared*
  method, emitted or not (`homm3 default-args forwarders` prints it). Only
  the long signature there means default arguments in that source. Both
  signatures mean two declarations there, and the change then needs the
  reason Complete differs: `UpdateScreen()` has a Dreamcast body (0x19b1f0)
  that translates the console's combat viewport, code Complete does not
  have. An overload listed without a Dreamcast body was inline there, or
  declared and never defined.
- **Loki** (`h3maped`, g++ 2.95) mangles each function's parameter types and
  emits no symbol for a default argument: one symbol with the long signature
  and none with the short one is default arguments, both symbols are two
  functions. An inline overload leaves no symbol either, so read the callers.
- **Mac** callers load the constants ahead of the call to the long function
  (`homm3 mac calls <VA>`), as they would for either declaration; a Mac body
  for the short form is an overload.

The reverse holds too. Where the tree declares default arguments and a native
build declares both signatures, or the tree writes at each call what a native
inline overload held, the overload is the lead and its cost is missing from
the callers (`homm3 default-args reverse` and `missing`).

### Testing it

Replace the overload with the defaults (call sites keep the short
spelling), rebuild every unit that includes the header in every image and
compare all of their functions: the callers of the short form, the callers
of *those* (where the cost moved) and exact functions that call neither
(CUR noise from the changed member count goes to
[link-layout's count-sensitive table](../reference/link-layout.md)).
`homm3 vc6 cb UNIT --fn NAME` reads a caller's cost under both declarations
and `homm3 vc6 predict-inline <selector> --trace` the budget at the site
that moved. A Dreamcast claim on the removed overload becomes a
`config/source/dc_only.tsv` row, and its `owner_placements.tsv` row goes
(411813804).

The sweep, its tool and what it found are in
[pattern sweeps](pattern-sweeps.md#default-arguments-and-overload-sets-2026-12-04).

## A callee's IL cost is a lever its own bytes cannot show

`homm3 vc6 predict-inline <callee> --trace` prints the callee's C1 IL size
(`caller cb`), the quantity C2 charges against every caller's budget. Two
spellings of one body can be byte-identical and still differ by tens of
units, so a byte-exact callee can carry a wrong cost and misprice every
caller's `budget < cb` test. Bracket the cost from the callers' retail
decisions instead of the callee's bytes.

`hero::IsWieldingArtifact` (0x4d91f0) was exact at cost 133. `hero::GetLuck`
(0x4e36c0) retail-calls its seventh site after six expansions (`1000 - 6*cb <
cb`, so cb >= 143) and then calls `town::HasBuilding` (`1000 - 6*cb - 45 <
68`, so cb >= 149); `hero::applyCreatureStatBonuses` (0x4e6120) still expands the copy
nested inside `get_hit_point_bonus` (`449 - 2*cb >= cb`, so cb <= 149). An
if/else block (+8), a named combination index (+5) and a repeated traits
lookup (+3) land exactly on 149 with the standalone body unchanged; getLuck
closes from 88.0650% to 100% and applyCreatureStatBonuses stays exact, while 150
drops it to 86.88%. `town::HasBuilding`'s if/else block form raises its cost
60 -> 68 (retail 62..84 from the same two callers; `town::BuildBuilding`'s
site budgets, retail calling at 72 and expanding at 82, narrow that to
73..82 and stay open at 99.55%).

Measured cost increments on those bodies: a block scope +2, an `else` block
+8, `? 1 : 0` on a comparison +4, `!= 0` on a call result +3, `!= false` on a
bool +3, `static_cast<bool>` +2, a named local -3 relative to a repeated
lookup, a function-scope loop counter -3 relative to a for-init one. Braces
around a `return` inside a loop also change the inlined loop's CFG, and an
if/return-0 tail lets C2 self-inline a recursive call, so check the
standalone bytes and the callers' skeletons after every step. Sweep the
callers' whole units: `hero::get_luck_description` (93.7%, unproven) and
`town::BuildBuilding` moved with these costs, the exact rows did not.

### The save cliff decides "refused far below budget"

A retail call to an ordinary (not `inline`) callee that no budget explains is
usually a body C1XX never saved. `predict-inline --trace` lists every
candidate's flags: `0x6a` is an auto-inline candidate with a saved body,
`0x2a` has no `0x40` and is never tested. Measured in events.cpp: cost 174
is saved, 176 is not. Read the flags before modelling budgets, then cross
the cliff only with evidenced source: every brace must match a Dreamcast
scope pair (see docs/matching/dc-line-tables.md, "Braced bodies").

- `advManager::DispatchEvent` (0x4a84f0) expanded five ordinary visitors
  near budget 9000 while retail called them (88.58%). The four primary-skill
  visitors' Dreamcast else-scopes and braced else-dialogs raise them to
  176..177. Campfire's first dialog has one scope (unbraced); its missing
  cost was the Dreamcast return type of `ExtraInfoUnion::GetCampfireResource`
  (`EGameResource`, not `int`). With that, all five retain calls (100%).
- `combatManager::find_spell_target` keeps the Dreamcast named result (173,
  still saved). The braced Sacrifice arms that took it to 177 have no
  Dreamcast scope pair and were reverted in the round-6 audit;
  `ValidSpellTarget`, `InitiateSpell` and `cast_spell` returned to 73.65%,
  90.79% and their pre-cliff values.
- The sell-artifact `ComputeTradeRatios` keeps its Dreamcast market-value
  row; its braces were unsupported and reverted, so the sell handler's first
  `SetupNewTrade` site (budget 165) again expands it (93.60% -> 83.13%).
- In game.cpp's save helpers, braced returns cost 2 each and were not
  adopted.

Missing accessor and helper calls are the first hypothesis for a wrong
cost, before any brace. Each inline helper call adds IL to its caller and a
candidate site to C2's divisor even when it expands to nothing new:

- `ExtraInfoUnion::GetCampfireResource` returning the Dreamcast
  `EGameResource` (not `int`) is what crossed the campfire cliff.
- `combatManager::FreeIcons` pasted `->dispose()` where Dreamcast calls
  `ResourceManager::Dispose`; the existing inline helper restores retail's
  retained `vector::_Destroy` call (94.33% -> 99.94%).
- Passing a local `SLimitData` by value to `UpdateCombatArea` moved
  retail's register allocation in the missile animators (99.98% -> 95.14%),
  while the same call on `m_extent` raised `army::attack_wall`
  (89.90% -> 90.91%). Measure each site; a by-value temporary is a real
  codegen fact, not budget noise.

### A saved body is charged even where its call stays (2026-12-04)

The save cliff has a second consequence, on the far side of the call. C2
does not substitute some saved bodies: a function that returns a class
object through the hidden pointer and owns destructible locals
(`type_quest::getProgressDialogText`, `getTimeLimitText`, flags `0x56a`)
passes the budget test, **has its cost subtracted from the caller's budget**
and is still emitted as a call. The whole-unit trace shows the charge as the
budget step at the next site (913 -> 796 past a 117-unit getter whose call
remains). The site also counts in `remaining` for every earlier sibling.

So a retail call to an ordinary function says nothing about whether that
function was a candidate. One brace pair decides it:
`type_skill_quest::get_skill_string` (0x56dfa0) cost 176 with its
single-statement `if` braced and 174 without. Its own bytes are the same.
At 176 the body is never saved, its two callers see no site and no charge,
and both miss retail's decisions; at 174 each call is charged 174:

- `type_skill_quest::setDefaultText` (0x56e0d0, 49.31 -> 100): the second
  `assign(str, pos, n)` sits at (949 - 174) / 3 = 258 < 307 and stays a
  call. Two earlier lanes had read the same window (41..645 charged before
  the second assignment) as "a missing free site" and as a duplicated
  accessor.
- `type_skill_quest::doProgressDialog` (0x56dad0, 88.95 -> 100): the
  site and its charge leave both expanded copies of the shared dialog helper
  under the vector allocator constructor's 51.

Before looking for missing sites or accessors in a caller, list the
functions it calls out of line that are defined earlier in the same unit
(or `inline`, or file-`static`) and read their costs with `homm3 vc6 cb`:
a callee at 175..180 is one brace pair, one for-init counter or one named
local away from being a charged candidate, and a callee at 170..174 one
such edit away from not being one. Every brace still needs its evidence
(a Dreamcast scope pair where one exists; here the class is Complete-only
and Mac's exact body is brace-blind, so the two callers' retail decisions
are the evidence, and the loop's own braces stay undecided: 172 is exact
too).

### The retained final `string::assign` has no shared cause

Five callers keep `basic_string::assign(str, pos, n)` (cost 307) out of line
where VC6 expanded it. In each, it sits at depth 3 under `operator=` (29) and
`assign(const&)` (35). Both are free, so no header cost is charged and no
callee cost fits all five. The traces need different local facts:

- `type_skill_quest::setDefaultText` has 316 at the second assignment and
  needs one more candidate after it, or 29 more units charged before it.
- `type_quest::loadFromMap` needs two or three more candidates after the last
  temporary's destructor.
- `hero::initialize` has 431 at its assignment. It needs two more candidates
  after it, or a caller cost of 805 or less against 1055.

A dearer `assign(const&)` would also refuse skill quest's first assignment,
which retail expands. `readMapPlayerSlot` (313, 74.02% -> 95.89%) closed on
two source facts that add candidates after its feature test. Mac constructs
an unused string and destroys it after the loop; Dreamcast names it strTemp.
The feature test also reads through the bitset reference proxy. Check Mac for
ctor/dtor pairs that no call consumes. They mark unused locals whose extra
destructor sites move Windows budgets.

A corpus-wide counterfactual (2026-10-07) rules out a library or rule-level
cause for this family. All 135 game units were traced with `--fn @`
(identity gate passing), giving 3139 byte-exact roots whose recorded
decisions are retail's. Replaying the recorded site trees under the §2 rule
reproduces the logged budgets at 117,033 of 117,318 sites. All 285
mismatches fall in 14 of 6211 roots, mostly `_Sort` copies and map-header
readers. Only one byte-exact root changes a decision, so the baseline has
one false contradiction. Each hypothesis below fixes some of
hero::initialize, `type_skill_quest::setDefaultText`, `SendChat` and the
two `type_quest` string loaders. The final count is the exact roots it
would change:

| hypothesis | exact roots contradicted |
| --- | --- |
| `assign(str, pos, n)` cost 317 / 347 | 8 / 31 (`type_map_hero_info` ctor, `type_dialog_icon` copy, `vector<string>::erase` expand at 314..316) |
| `assign(const str&)` or `operator=(const str&)` charged (41) | 48 / 44 |
| `assign(const char*)` 41, `assign(const char*, n)` 83, `const char*` ctor 117 | 59 / 34 / 15 |
| `~basic_string` 41, `_Tidy` 201 | 87 / 134 |
| nested divisor `remaining + 1` | 706 |
| one / two extra trailing depth-1 candidates in every root | 547 / 673 |
| unsaved same-TU callees counted in `remaining` | 87..94 |

Every retained retail `basic_string` member is byte-exact, so its code
cannot differ from the pinned SP3 `<xstring>` either. Each wall therefore
needs its own source fact. One free, saved depth-1 candidate after the
assignment fixes hero::initialize, setDefaultText and SendChat. Two after
the first temporary's destructor fix both `type_quest` loaders. In each
function, these changes flip only the retail boundaries. A candidate before
the site does not work: it raises earlier remaining counts and leaves the
final divisor unchanged. `PerWeek`'s `clear_recruits` needs the opposite
change: fewer remaining candidates or more budget.

## The vector single-insert wrapper is refused only one level down

Dinkumware's `vector::insert(iterator, const T&)` is a 64-unit wrapper around
the 469-unit count insert. Written as `v.insert(v.end(), x)` it sits at depth
1, where the /Ob2 size test (`budget < cb` against the caller's whole budget)
always expands it, so the emitted call is the count insert with an extra
`push 1`. Written as `v.push_back(x)` the wrapper sits at depth 2 with budget
`d1 budget / sites remaining`, which refuses it whenever that quotient is below
64 and yields retail's `call insert(iterator, const T&)`.
`drawIslandBoundary` (0x53cd30) closed from 99.4615% to 100% on that one
change: its seed push had 1051/23 = 45 and was refused, while the two later
pushes had 79 and 82 and expanded, all as retail. `positionZone`'s two pushes
still get 64 and 70 after the change, so they stay expanded; two more
candidate sites after the first push, or a smaller caller, would refuse them.
Read the retail call form first: `QAEPA...PAU3@ABU3@@Z` is the wrapper,
`QAEXPA...IABU3@@Z` the count insert, and ICF folds equal-sized element types
onto one name, so compare the signature shape, not the element type.

Two practical notes for the trace tool: concurrent `predict-inline --trace`
runs on the same unit collide (every trace after the first reports no
budget data), so scan a unit serially; and any `build --fast` of that unit
while a trace runs invalidates the trace's object gate the same way.

### Whole-unit traces: `predict-inline --tu UNIT`

`homm3 vc6 predict-inline --tu rmg` replays the unit's captured IL once
through clean C2 and once through the tracing shim, applies the same
whole-object identity gate as `--trace`, and records every root's budget
tests in one pass (about 30 s for rmg's 497 roots, against one compile per
function with `--trace`). Each root is marked stale when its bytes differ
from the build object. Without further options it lists, per root, the
traced callees whose retained-call count differs from the delinked retail
function, with their budget tests. `--callee TEXT` prints one callee's sites
in every root with both call counts (the constructor-family view: which
callers retail refuses at which nested budgets), `--root TEXT` prints a
root's full trace, `--filter TEXT` limits the traced roots, and `--json`
writes everything. A callee that retail reaches through an ICF-folded label
of another name counts as a difference; read those sites by hand.

Solving the budget rule by hand over these traces closed three rmg rows in
one lane (2026-10-08):

- `placeZoneTreasures` (73.2 -> 99.95): retail needs both vector `_Destroy`
  calls refused in the early-return destructor, the first discard's reset
  expanded with its object clear expanded, and the second discard's reset
  expanded with every nested call refused. One free predicate site in the
  step loop (after the early return) divides the destructor's budget by five
  instead of four; the same predicate in the first loop lowers the caller's
  own cb (its budget is 2 x cb) and loses everything, and so does a range
  reference that retail does not have (it re-indexes the range per call).
- `TRmgTreasureGroup::reset` (71.5 -> 100): two accessor sites starve its
  erase chain, and multiplying the two accessor results directly instead of
  through locals keeps its cost at 130, under both discards' budgets.
- `writeMapHeader` (93.5 -> 97.4): an inferred `setAvailableRmgHeroes`
  wrapper nested the hero transform one level deeper than retail (Mac also
  expands the transform in the body), and the open-coded final zero writes
  were one site short of starving the artifact copy's `test`/`set` calls.

A useful corollary: shrinking a caller (an inline helper replacing open
code) costs twice its cb reduction in budget, so a site added for its
remaining-count effect can still lose by making the caller smaller. The
converse bites as well: each accessor call added for its site raises the
caller's cb a little, so a budget that was one unit short can stay short
until one more site is added (canPlaceTreasureGroup needed 16).

#### The replay (`homm3.vc6.inline_replay`)

The full rule, validated against every root of two whole-unit traces (rmg
497/497, town 90/90: each recorded budget, verdict and running size):

- running budgets and nested bodies as above;
- the root's running size starts at its cb; every expanded site adds its
  cost, and a site costing over 40 adds it again once per enclosing
  expansion (a constructor expanded inside a derived constructor counts
  twice);
- once that size reaches 35000, nothing more expands, although later
  sites are still budget-tested. initializeObjectGenerators reaches it
  after about 100 of its 127 generator push_backs, so the tail keeps every
  push_back and constructor call; retail reaches it one statement later;
- (2026-10-25) a site refused by a gate C2 tests after the budget, an
  argument-count mismatch (0x19faf) or the alternate path's statement
  walk (0x93d62), is budget-tested but never charged; the shim now logs
  both (`args=`/`alt=` on the site record, a `reject ... why=context`
  record);
- under /O1 (the editors) a vetoed site keeps its own charge, but its
  body's spending reaches neither the enclosing budgets nor the running
  size, and the call stays.

The last two rules close the editor gap. Before them the replay reproduced
355/461 h3maped rmg roots and 1012/1255 GameMap roots; the veto rule alone
gives 461/461 and 1236/1255, and the gates the rest (auto_ptr copies passed
by value and `getPDocument()` inside such argument lists are the editor's
context refusals). The full per-unit table is in
[inline-solver.md](inline-solver.md#replay-fidelity).

`--tu` prints how many roots the replay reproduces. With `--root TEXT`,
`--add INDEX:COUNT` (free sites after a trace index; repeatable),
`--remove INDEX`, `--cost CALLEE:CB` and `--cb N` replay a what-if and list
the decisions that change, which is how the site counts above were found
before compiling. Children of a refused site are borrowed from another
traced expansion of the same callee when the unit has one; otherwise a
what-if that expands it counts only its own cost. `--solve` searches these
edits automatically ([inline-solver.md](inline-solver.md)).

What-ifs that did not close (2026-10-08):

- initializeObjectGenerators: retail's push_back threshold crossings match
  a replay with about eight more remaining sites after the last
  threshold-sensitive push_back, but the size cap then falls one statement
  short of retail's; no cb or site change satisfies both.
- createRiverToOutlet: refusing all three operator+ constructors, keeping
  the early-return `_Destroy` calls out of line and expanding the final
  position-vector destructor (retail's tail merge) has no single free-site
  placement; the early-return `_Destroy` and the delta constructor conflict.
- writeMapHeader: one fewer free site between the 156-bit encoder and the
  artifact copy fixes the encoder's `test`, but no single deletion/addition
  pair also gives retail's one extra range-error string expansion.
- tryPlaceMine: placeGuard's getMapItem needs three more sites after the
  call, but accessor reads there raise cb enough to cancel them.

## Free accessor sites are the lever behind retail's refused calls

A nested body budget is `(site budget - callee cb) / remaining sites`, and
every inline candidate site counts in `remaining`, including free ones
(cb <= 40, never subtracted). So when retail keeps a call that we expand,
the missing ingredient is usually candidate sites after the call: the inline
accessors and small helpers a period class would have. The quad-edge Voronoi
code in `rmg_support.cpp` (a Graphics Gems IV port; no Dreamcast counterpart)
closed on exactly that:

- `removeEdge` (0x5fd5b0, 76% -> 100%): `edge->getTwin()` after `detach()`
  makes ten remaining sites instead of nine, so detach's nested budget drops
  from 104 to 93 and the second splice (65) is refused after the first.
- `TRmgVoronoi::TRmgVoronoi` (0x5fd010, 80% -> 100%): `getTwin()` in the four
  fan splices and a `connectEdges` helper for the diagonal give the first
  createEdge expansion 13 remaining sites (nested 64, so its second insert
  wrapper still expands) and the diagonal a nested budget of 197 - 98 = 99,
  which refuses createEdge (107) and the second splice while expanding the
  first. The bracket needs splice at cost 63..71: `std::swap` of the
  predecessors plus a manual successor swap costs 65 with the same bytes
  (two std::swap calls cost 52, four temporaries 77-82).
- `addSite` (0x5fd790, 45% -> 91%): with accessors, `connectEdges`, a ccw
  layer under RightOf and the inline line equation, 22 sites follow the
  segment predicate, and every retail call decision reproduces.
- `buildVertices` (0x5fdb40, 32% -> 88%): retail's seven retained operator
  calls sit one level down, inside a three-point free helper (cost 171) whose
  nested budget is (958 - 171) / 8 = 98 thanks to seven accessor/setter sites
  after it; the first subtraction (51) expands, the rest are refused.

Two limits seen on the way. C1XX stops saving a body somewhere above cb ~200:
member helpers reading `m_next->m_twin->m_sitePosition` chains, or the same
arithmetic with inline dot products, were never candidates (callee flags
`0x2a`, no `0x40`), while the by-value form with a dot helper (171-179) was.
And callees with flag `0x100` (createEdge, which allocates) are gated out of
non-EH bodies before any budget test: addSite calls createEdge regardless of
budget, while the EH-bearing constructor budget-tests it.

Byte-identical spellings carry different costs, so bracket a callee from its
callers' retail decisions and then pick the spelling in the bracket (splice
above; `TRmgHalfEdge` constructors 132..157 and 87..112). Accessors
returning `TPoint` by value versus `const TPoint&` also changed addSite's
coincidence test (both coordinates loaded before the compares) and its
copies inside the circle test.

### Leads from the 2026-09-11 RMG trace scan

A serial `predict-inline --trace` pass over the 82 rmg/rmg_terrain/rmg_support
rows below 96% found that most residuals are register/slot allocation with
every call decision already matching; the accessor-site lever applies where
the trace lists UNDER/OVER callees:

- `filterZonePositions` (0x53b2f0, 94.45% -> 98.85%): the first expanded
  `countPlacedZoneConnections` had a nested budget of exactly 42 with the
  connection-vector `size` at cost 42 (slack 0); reading the two later zone
  sizes through `TRmgZone::getTemplateSize()` adds two sites, lowers it to 40, and
  retail's four size calls all reappear.
- `TRmgMapPosition::TRmgMapPosition(int, int, int)` is retained at 0x5355c0,
  directly before `canFitObject`, so it belongs in `rmg.cpp`; it lives in
  `rmg_support.cpp` today so no rmg.cpp caller can expand it. Moving it makes
  it a candidate at every three-argument construction: canPlaceObject
  86.68 -> 91.18, createMonolithConnection 86.74 -> 88.81 and createRoads
  72.69 -> 80.44 gain, but connectZones 93.62 -> 83.24, commitTreasureGroup
  99.91 -> 93.30, canPlaceTreasureGroup 99.99 -> 96.90, createRiver,
  markRiverCoastTarget and createRiverToObject lose 6-12 points, so the move
  needs those callers' site counts settled first. Not adopted.
- `openConnectionPath` (0x5408e0): retail calls the by-value-position
  `getMapItem` overload at the entry lookup (budget 1120, cb 41) and expands
  the same call at the loop end; no budget rule explains the first refusal,
  so it is a non-budget gate to identify.
- `TLinePlacementOp::_placeLine` (0x4fa3c0): retail refuses the first
  `TRmgGridPoint::operator+=` (cost 43) inside the first neighbour pass at a
  site whose budget is 187 here; only a helper around that pass (nested
  budget below 43) would reproduce it.
- `isOuterCornerOnDiagonalEdge` (0x5b6ba0): retail refuses the second `getPackedCell`
  (nested 148 here) while expanding the third; four more candidate sites
  after the second terrain query would do it.

### Leads from the 2026-09-12 terrain painter families

Seven source families (about 350 states) over `rmg_terrain` after the grid
point became trivially copyable. What they settle and what they leave:

- `buildNeighbourKinds` closed (plain point locals plus a helper cost of
  87..104); `paintPoint` reached 98.68% and now has one wrapper expansion
  and its downstream direction-pointer register left.
- `getPackedCell` (cost 90) and `initializePackedCell` (128) have no
  byte-identical spelling with a different cost: the reference, pointer and
  unindexed forms break the retained 0x5b48d0 body, and the three fill
  spellings are one object. The six callers where retail calls
  `getPackedCell` but expands `initializePackedCell` elsewhere
  (`paintTransitions`, both diagonal checks, `getSpecialFrameStrength`,
  `paintRectangle`, `computeAdjacentSimilar`) therefore need their own
  site structure, not a cheaper cache pair.
- `queueOtherTerrainNeighbours` (63.63%): retail refuses three cardinal
  inserts' pair constructor (cost 41) and the cache reads (90) through the
  north-east arm, then expands the south-east fill (128). With the budget
  model that needs more than 41 remaining candidate sites at the first
  insert and about 695 units at the last read; the traced body has 25
  sites and 351 units. Closed in the second round below.
- `recalcLineShape` (71.92%): retail calls `TPoint::operator+=`, the
  grid conversion and `at()` from a loop body whose own budget is above
  700, so those three sit in a nested context under 42 units in retail; the
  signed-point arithmetic reproduces the operand shapes but not the nesting.
- `changeTerrain` (81.33%) needs the erase body under 231 units: ten more
  units in `finish` or the painter's `changeTerrain`, or one more site after
  the erase. `size()`/`empty()`/`!= 0` spellings are one object; direct
  initialization or an iterator local in `finish` drops its body-saved flag
  (0x40) and stops it inlining anywhere.

### Second terrain round, 2026-09-12: what the accessor lever settled

- `changeTerrain` closed by cost alone: the painter's changeTerrain at 43
  units gives finish 957 and the erase(key) body 234; any byte-neutral
  cost from 53 (a returned previous terrain is 54, parameter copies 53,
  const-reference parameters only 47) puts the erase body at 230 and keeps
  the tagged `_Distance` a call. finish is rigid at 169 in every
  byte-identical spelling; direct-initialized or iterator-local copies drop
  its body-saved flag, and splitting paintTransitions out costs the brush
  destructor.
- Both diagonal checks and `paintRectangle` closed through sites, not
  costs: grid-point and TPoint coordinate accessors, the width and height
  accessors and an else-chain clamp give the first neighbour query ten to
  twelve remaining sites so its cache read stays a call (isOuterCornerOnDiagonalEdge
  89.7 -> 100 once the first point is constructed from both clamps, since
  constructor arguments evaluate right to left; isInnerCornerOnDiagonalEdge 70.3 ->
  100 with one point reused through the setters and the last read spelled
  `getPackedCell(p)->getTerrain()`, whose two depth-one sites replace the
  candidate site the dropped second point took with it). A helper's cost
  is subtracted before the division by the remaining sites, so a small
  terrain-test wrapper around a read cannot starve that read.
- Store order of reference-bound arguments follows the order the argument
  temporaries are created: `clamp(value, 0, maximum)` stores the literal
  before the value, while evaluating `maximum` and then `value` into locals
  ahead of the call stores the literal last. isInnerCornerOnDiagonalEdge's second
  query needs the latter and its first query the former.
  `paintRectangle` needs two candidate sites from its terrain test on (a
  direct field compare and the base-tile block as a helper), and that
  helper alone drops the body under the saved-body cliff so the brush
  wrapper expands it; walking the rectangle through the accessors keeps
  it unsaved (72.8 -> 100).
- The saved-body cliff bites in both directions: a body of 157 units is
  saved and expanded by its wrapper; 193 is not. A tiny painter `getFrame`
  sibling of getTerrain and a secondary-queue helper both compiled as
  non-candidates when defined next to their callers, so a new helper's
  candidate status has to be read from the trace before its budgets mean
  anything.
- `queueOtherTerrainNeighbours` (63.6 -> 100): the eight arms need the
  remaining-site count to fall steeply, from over 40 at the first insert
  to two at the last read. Reading every coordinate through the grid
  point's accessors in the guards and the constructions (five or six free
  sites per cardinal arm, four to six per diagonal) does exactly that with
  the insert called directly: pair copies 32/35/39 refused then 46
  expanded, reads 31..68 refused then 105 and 463 expanded, the last fill
  at 186. A secondary-queue helper nesting the insert (78.2) was a dead
  end: it divides the helper's own budget, so the north/south arms lose
  the whole insert (54/62 against 64) and no site count gives the
  north-west arm 105 while the north-east read stays under 90. Model
  first, then probe: a simulator of the running-budget arithmetic over
  candidate site structures (scratch qo-sim) found the accessor structure
  before any compile.
- `paintTransitions` (84.1): retail refuses all twelve pre-loop reads and
  expands only the last two; ours expands three earlier ones (nested
  budgets 104/127/145 against 90). The point constructions and edge-count
  indices are the natural accessor sites; a family over their placement
  is the next step.
- `TLinePlacementOp::_placeLine` (80.6): retail calls `TPoint::operator+=`
  once inside the first neighbour loop where our nested budget is 110
  against 43; that needs about twelve more remaining sites, the same
  shape of gap as `recalcLineShape`. Closed further below.

### Third terrain round, 2026-09-12: the budget model as a simulator

The running-budget rule reads, in full: every site list (the caller's
depth-one sites, and each expanded body's own sites) has a running budget;
a site whose cost is over 40 is refused when that running budget is below
its cost and otherwise subtracts its cost from every enclosing running
budget; an expanded site's body gets `(budget - cost if over 40) /
remaining siblings including itself` as its own running budget. A short
replay of a `predict-inline --trace` tree under that rule (scratch
`sim-tree.py`, validated against every traced row) predicts the decisions
of any site insertion before compiling, so a family only needs to spell
the structures the replay admits. What it found:

- `queueOtherTerrainNeighbours` and `computeAdjacentSimilar` need the
  remaining-site count to fall steeply through their arms. Point accessors
  in every guard and construction do it for the first; for the second the
  clamped coordinates held as two corner points whose accessors feed the
  diagonal temporaries (three sites per diagonal) and one reused point
  moved through its setters for the cardinal reads (kept in a block so the
  diagonal temporaries take its slot, retail's 0x30 frame) match every
  read and fill decision. A reused point for the diagonals is unconditional
  and changes the flow; conversion-built temporaries give the same sites
  with a larger frame. 99.27%: the south-east fill's SIB order and cell
  base register are C2 state that no declaration order moves.
- `getSpecialFrameStrength` keeps two reads per arm: the frame read sits in
  a `getFrame` sibling of `getTerrain` so its cost divides like the terrain
  read's, and each neighbour is constructed at the cell and stepped by one
  setter from the parameter's coordinate (the point's own coordinate shifts
  in place and keeps the terrain parameter in EBX where retail keeps the
  rule pointer). 100%.
- `paintTransitions` needed five more candidate sites after its twelfth
  read: point accessors in the edge-count indices, loop increments and
  neighbour constructions; constructing each neighbour directly from the
  offset coordinates instead of a compound add settled the registers. 100%.
- The pattern-table constructor: indexing the fixed table at every use
  anchors the strength-reduced scan at the X-flip byte as retail; a named
  entry pointer anchors it at the Y-flip byte. 100%.
- The line painter (`recalcLineShape`, `TLinePlacementOp::_placeLine`):
  the sum, conversion and factory sites of a neighbour query can only be
  refused from a nested context, so an ordinary `getNeighbourLineType` helper
  on the painter interface held them (that provisional wrapper was later
  replaced by Loki's `computeAdjacentLines` loop helper, also exact); the current tile's frame and flip
  accessors give the refresh's tail the sites the helper's budget divides
  by, the proxy's initializer-list copy keeps the walker's compound add
  retained, and a plain copy of the selected pattern lets retail's EDI
  survive `rand()`. 74 -> 97.35 and 80.6 -> 87.1; both residuals were
  callee-saved role swaps at entry (see regalloc.md, B1). The walker then
  closed (100): a rectangle constructor taking its size as a grid point
  materializes the one-cell rectangle's two unit extents from one register
  copied into another, the painter alias and availability mask scoped to
  the first pass give retail's frame, and naming the converted sum inside
  `getNeighbourLineType` orders the neighbour proxy's stores (painter before
  the coordinates). Refresh keeps its entry swap.
- Callee IL cost as the lever (terrain `paintPoint`, 98.68 -> 100): the
  loop erase's `_Distance` wrapper had to be refused while the final
  insert's pair copy stayed expanded, and no site insertion did that; the
  replay showed that only a predicate costing 41-52 units in place of the
  free 38-unit `isPaintTerrain`, or a caller 17-26 units cheaper, flips
  exactly that decision. The guard-return spelling costs 47 and closed the
  row, byte-identical in its own expansion. Simulate the callee's cost
  (`cost=needle:cb`) before spelling it.
- The painter constructor (97.92 -> 100): the dimensions as one grid-point
  member assigned from the virtual size result, with the packed-cell count
  as the product of the ordinary width/height queries; those two free
  sites leave the product reading the width back from the member, which
  retail's first block does.
- A helper wrapping a read cannot starve it: the helper's cost is
  subtracted before the division by its remaining siblings, a few units.
- The STL `_Tree::insert` row (79.8) is an exception-frame difference:
  retail compiled the instantiation before the grid-point comparator's
  body, so the `_Lockit` scope needs a frame; our comparator, a regular
  function or an inline one emitted at its first use, is compiled first
  and known not to throw. Only declaring it restores the frame (100%) but
  removes the body the `_Lbound`/`_Ubound` instantiations expand. Retail
  places the comparator between the two `_Distance` instantiations, but
  spelling it inline in either header, as an in-class friend, or inline
  early in the file leaves every row byte-identical (2026-09-12). The
  mechanism, measured on small units through `cc_wrap`: C1XX writes an
  inline function's body right after the function whose processing first
  needs it; template member bodies always go to the deferred region, and
  an inline comparator referenced only from `less<T>::operator()` lands
  there too (after `insert`, which then gets its frame) unless the
  instantiation batch runs at the end of a regular function, which
  happens once enough distinct instantiations are pending (a unit with
  vector/list/set traffic in its constructor pulled the comparator out
  right after the first set user). In `rmg_terrain` that batch runs at
  `paintPoint`'s end, so the comparator is compiled before `insert`;
  every `paintPoint` edit that defers it (dropping the secondary find
  guard, an arm, the loop or the tail) also changes `paintPoint`'s
  retained calls, and the trigger is not monotone in the number of set
  calls. Those concrete-owner probes did not resolve the boundary.

  The Complete-only point owner was subsequently reconstructed as a genuine
  coordinate class template, with `TRmgGridPoint` naming its unsigned
  specialization and the ordinary free comparator a function template.
  Its two-reference constructor ABI and comparator's placement among STL
  instantiations support this provisional source model; no Dreamcast RMG
  counterpart establishes the original name or template declaration.
  In the actual TU the comparator now emits after `insert`, preserving the
  retail lock unwind frame while both bounds still expand its canonical body.
  Finite two-state context `f90c26c9b4d2c18fef9d` reproduces all 342 insertion
  bytes, both 89-byte bounds, the 32-byte comparator and both retained
  constructors. Across all seven header consumers, insertion alone improves
  from 79.8254% to 100%; `find` remains 99.4634%. No inline keyword, exception
  specification, explicit instantiation or production normalization change
  is involved. See the generic ownership decision in `source-families.md`.

### University constructor: source ownership recovers the missing expansion

`type_university_window::type_university_window` (0x5ef500) is exact with
ordinary, canonical `set_hotkey` and `push_back` calls. The earlier 88.1533%
object had a cached skill-record reference. A passive C2 trace reproduced
that object: caller `cb=3046`, initial budget 6092; the final hotkey's nested
three-argument integer-vector insertion had `cb=469` but received 427.
The named call stream confirmed that this insertion was retained where
retail expanded it. The later widget-vector insertions already expanded;
the historical last-rollover-only diagnosis was stale.

Direct `m_skills[i]` accesses recover that expansion at 95.2402% without
changing helper declarations or flattening their bodies. The remaining
retail pointer temporaries require typed background and button locals. Two
additional source facts close the constructor: reread the input university's
skill for the button constructor, and save the second background in the
existing `widget* newWidget` before its two insertions. Dreamcast line groups
147 and 199..201 corroborate these operations; the separate `back()` calls
at 188/248/256 are preserved at their own sites.

The owning function records the finite source-family controls. The result
is 145 matching CFG blocks and 154 positional calls. Integer/pointer-vector
`size`, `_Ucopy`, `_Ufill` and empty `_Destroy` spellings differ because
retail folded byte-identical helper bodies; comparing those bodies resolves
the call alignment. A cached record is therefore a source hypothesis, not
a harmless simplification when diagnosing the caller's inline budget.


### Combat creature captions: argument lifetimes affect a later expansion

`TCombatCreatureSubWindow::TCombatCreatureSubWindow` (0x46ceb0) is exact
with named text-resource results before the six caption `sprintf` calls.
DC573/578/583/588/593/598 records the resource accessor followed by
formatting. The local spellings are inferred; no named locals survive.
A passive trace of the earlier direct-argument form reproduces its C2
object: caller `cb=2146`, initial budget 4292. In the compact spell loop,
the first nested `vector::size` receives 36 against its cost of 42 and
remains a call, whereas retail expands it.

The 64-state argument family preserves every allocation expression and
canonical `push_back`. Five or six captures recover the exact expansion;
fewer leave the extra call. All seven distinct objects were reproduced.
The retained six-caption form matches 130 CFG blocks and all instructions,
with 105 positional calls after verifying the existing STL ICF aliases.

Naming the allocated caption widgets also crosses that inline boundary,
but is a different source hypothesis: its allocation temporaries occupy
EBP+1c instead of retail EBP+18. All 64 result combinations and a 47-state
scope follow-up stop short of exact. A near-100 score here therefore needs
raw stack-operand review; recovery of the helper expansion alone is not
proof that the allocation source is right.

### File-local class bodies and C1 inline eligibility

`highScoreManager::AddScoreToHighScore` (0x4e91d0) remains exact with a
canonical `CHSInputDlg(40)` whose constructor body is inside the class defined
in hiscore.cpp. Dreamcast places every method of that class and CHighScoreEdit
in hiscore.cpp, with no header owner or external authored consumer. The class
body supplies implicit inline eligibility; no explicit `inline` declaration
or duplicate class view is needed. DC301 forwards the caller's character limit
to the edit constructor, independently of the widget vector's reserve count.

The ordinary out-of-class constructor control drops the caller to 48.6331%.
Its passive VC6 trace reproduces the C2 object: callee flags `0x52a` lack the
saved-body bit `0x40`, so it never reaches the caller's inline-budget test.
Restoring the file-local class body recovers the exact expansion while keeping
the resource accessor and `maxChars` forwarding. This is an eligibility
problem, not a request to pad or shrink the caller. In-class placement is an
evidence-backed source hypothesis; the DC method-origin records do not recover
the missing class braces themselves.

The smaller ordinary `CHSInputDlg::OnOK` and `THighScoreWindow::DoModal`
helpers auto-inline in their retail callers without an explicit keyword.

### Repeated source calls survive a lower matching score

InitializeArtifactTraits has four independently attributed vector subscripts
at DC artifact.cpp:153/155/157/159, each reading the class character before
the R/J/N/T test. The C++ reconstruction cached that character once. Restoring
resource[21][0] in all four tests preserves those source calls; Complete's
column 21 replaces the port's column 20 after its added equipment slot.

The two-form control reproduces 81.9921% with the cache and 80.8218% with
the source calls, preserving all seven exact artifact siblings. The lower
score does not contradict the recorded calls. The recovered form is retained
and the prior peak remains available for further work.

A byte-verified passive trace separates the change from the unresolved
boundaries. The outer initializer stays at cb=1056 and initial budget=2112;
the helper rises from cb=330 to 351 and its child budget falls from 65 to 64.
The bitset proxy assignment still costs 43 against 23 remaining, while the
nested _Tidy and equality bodies are rejected at budgets 6 and 4. Restoring
the source calls alone does not reproduce retail's expansions.

Removing the existing explicit bitset<19> class instantiation is another
independent control: the initializer stays at 80.8218% and _Tidy remains
available, but the retained set body disappears. The old comment attributing
the declaration's necessity to _Tidy was obsolete. DC artifact.obj emits only
the bitset members its code calls, so nothing supports the instantiation and
it has been removed; the out-of-line set/==/flip/none bodies the retail images
retain are absent until the proxy-to-set decision is recovered.
Keep these source boundaries and their order separate from the constructor's
large-body eligibility requirement.

### A row helper that no editor budget reaches

Complete's InitializeArtifactTraitsTable (game 0x44cd50, h3maped 0x4036a8,
h3ccmped 0x4028d0) expands the DC/Loki InitializeArtifactTraits row parser in
every retail image, but the reconstructed ordinary helper is 318 cb:

- Under `/O1` option bit23 is clear, so the collector never considers a callee
  at cb >= 128 (table row above). Neither half of the parser fits alone: the
  slot-mask part is about 145 cb and the class part about 140.
- Splitting it further does not help. Every retail image expands the row's
  bitset `_Tidy` (cb 72) and `operator==` (cb 75); with the parser's site at
  26 of the caller's remaining sites (budget 1940) the helper body gets about
  70, which its eight nested sites divide below both. The game's own `/O2`
  trace refuses them for that reason (`_Tidy` budget 7, `==` budget 10), so
  any helper boundary keeps those two calls out of line.
- An `/O2 /Ob2` h3maped profile for the unit is no way out: it drops every
  other artifact row, most to 0% CUR, so the editor profile stands.
- `__forceinline` on the helper (failed probe) changes nothing in h3maped,
  where `/O1` never expands it, and lowers the game initializer to 88.84%.
- h3ccmped compiles the file `/O2` without `/Ob2`, so only inline-marked
  callees are candidates there; retail's expansion in that image is the
  evidence for the helper's `inline` keyword, which the game's `/Ob2` budget
  and the map editor's `/O1` limit ignore.

Flattening the parser into the caller scores higher in all three images, but
removes the DC-proven helper boundary; those peaks stay HIST only. This is a
compiler-state limit of the reconstruction, not evidence against the helper.

### Caller lifetime changes can leave nested decisions unchanged

TCampaignWindow's constructor (0x45ea40) currently expands SCampaign's
header-owned constructor where retail calls it. Forty-eight meaningful
reset-scope, widget-result and registration-pointer variants produce 24
objects, with ten reproduced elites; none exceeds 84.3047%. All seven exact
siblings hold. Four further assignment-form variants produce two reproduced
objects: explicit operator= is flat, and binding the temporary through a const
reference reaches only 81.8376%.

Passive traces reproduce the authored object and one named-widget variant.
The caller's cb rises from 1403 to 1451, and its initial budget from 2806 to
2902. SCampaign's cb226 constructor fits both. Its child budget rises from
198 to 205, but the final vector<int> constructor still costs 51 against only
1 or 8 remaining. The vector<widget*>::reserve expansion likewise retains
size(), whose cb42 exceeds its remaining 27 or 28. These caller-local changes
move the budgets without changing the disputed decisions. They provide no
reason to alter the canonical constructor's ownership or generated assignment
and destructor, and none of the alternative bindings is retained.

### Ordinary helpers can preserve callers while adding retained candidate bodies

`strip::DrawNumber` and `strip::DrawSelector` were declared ordinary in the
class, but their definitions had acquired `inline` solely to suppress object
emission. Dreamcast places both bodies in `strip.cpp` (124 and 253), and retail
expands their calls inside `DrawIcons`. A 12-state control also removes copied
message initialization and obsolete portrait casts. All five tracked functions
retain their scores across every state. Removing both `inline` keywords
preserves their bytes and relocations while adding two standalone candidate
bodies without changing the expansions.
Keep the ordinary definitions and original source order; candidate retention
alone does not establish a standalone retail address or justify a claim.

The same pass restores `heroWindow::BroadcastMessage(message&)` and its
Dreamcast-proven `GetWidget(m_focusId)` call at window.cpp:391. The two-state
getter control preserves all existing function instructions. Updating 352
reference call sites in 19 sources and rebuilding 90 affected TUs preserves
all existing function bytes across the complete 152-object comparison. Three
window EH labels change spelling; the raw code, EH data and relocation
section/offset/type/storage destinations remain identical. The reference
parameter and canonical helper require neither pasted search code nor an
inlining directive. Complete's body has no counterpart to Dreamcast's
combat-over branch at line 413; that platform difference stays documented
beside the owning function.


### A retained sibling changes the AI selector expansion (2026-09-20)

`philAI::DoAI` (`0x525e80`) reaches 100% when the ordinary movement
helpers recover their Dreamcast file-static linkage, reference parameter and
definition order together with the selector's separate priority rejections,
staged values and the caller's nested guards. The first movement phase keeps
its selector call; the second expands it while retaining `GetTown` and
`getHero`. The standalone selector (`0x526a90`) and inner movement helper
(`0x5267b0`) remain exact. No inline-control pragma or release assertion is
needed.

The byte-verified C2 trace explains the interaction. The outer movement
helper previously had no saved body (callee flags `0x28`). With the recovered
interface and visibility it has flags `0x48`, cost 596, and counts as an
eligible sibling even though neither call expands. The first selector costs
473 against a child budget of 396 and stays out of line. The second gets
689, expands, and divides its remaining budget by two eligible siblings:
`getPrimarySkill` receives 108 and costs 81; the remaining 27 refuses both
`GetTown` (45) and `getHero` (41). Merely relocating the earlier external
pointer-parameter bodies did not restore that sibling.

The two remaining stores independently distinguish source order: Dreamcast
assigns the minimum skill sum before the selected hero, but both Complete's
retained selector and its caller expansion store the selected hero first.
Restoring that order closes the final 99.9236% selector / 99.9559% caller
differences. The earlier pointer/reference audit suppression cited a generated
candidate symbol as if it were a retail symbol; restoring the proven
reference removes that unsupported exception.


### Returned scalar values recover save-header cleanup (2026-09-20)

`SavedGameHeader::Load` (`0x4bc750`) reaches 100% through one ordinary
`readValue<T>(TAbstractFile*)` template for its six unchecked native scalar
reads. Each call reads into a local and returns that value; short/char
conversions and discarded read counts remain unchanged. The checked ID read
also restores Dreamcast's named count. All 62 blocks and 26 named calls match,
including the shared failure cleanup. No reader specialization is retained in
the candidate game object. The helper's spelling and free-function binding
remain inferred from the scalar operations and lifetimes.

Flattening those operations into primitive caller scopes scores 83.6714%;
sharing procedure buffers with a named ID count scores 81.9600%. Returned
values reproduce the exact result both with and without that named count.
The historical exact implementation used four empty helper calls before the
final return. Those calls diagnosed an inline-decision sensitivity but were
not recovered operations; the real scalar-reader boundaries replace them.


### Separate read, decode and application responsibilities (2026-09-20)

`game::Load` (`0x4bcda0`) reaches 98.1693% with ordinary snapshot
application and packed-bit decoding helpers. The caller keeps the saved
header alive, tests its read before applying state, and owns the bitset's
construction, packed byte read and final member copy. The decoder owns only
unsigned bit assignments. Its interface and the application helper's name
and external binding are inferred, without standalone retail claims.
The native output-reference scalar reader preserves the actual byte count;
its returned-value overload keeps `SavedGameHeader::Load` exact.

The remaining retail expansion is `load_vector<type_university>`. The prefix,
stack slots, packed proxy call and cleanup already match. Sharing a complete
packed reader with campaign changes the call boundary; sharing unsigned
indexing with mapcell contradicts its signed division instructions. Broader
native range/scalar readers expand the university call but alter the final
failure cleanup or `IsLocalHuman` decision. Named fill objects likewise
change the otherwise matching vector lifetimes. None of those diagnostic
variants is adopted. No inline-control pragma or release assertion is added.

The serializer result contracts also follow the raw Dreamcast public names:
`generator::load/save`, `type_creature_bank::load/save` and both object-vector
templates return `bool` (`_N`), despite the primitive display's byte alias.
Their retained object bodies are byte-identical after this signature repair;
score history follows the retail RVA across the regenerated labels.


### Windows viewport helpers and cross-TU visibility

`army::Fly` (0x4b4a40) reaches 100% with one canonical Windows renderer
implementation visible through cmbtmgr.h. The CE renderer scrolls, clips and
translates a viewport; Complete presents the accumulated screen rectangle
without those operations. Preserve the extent-to-four-int
`UpdateCombatArea` call and give the Windows leaf its four-int Window call.
The coordinate `ScrollTo` facades are visible in cmbtmgr.h: Complete
combat missile callers also preserve the seven-coordinate source call
across translation units, with its fixed-viewport operation folded away.
The older drawing.cpp:679/680 body constructs the extent and delegates;
Mac's contiguous drawing bodies leave no standalone facade in that source
order slot. One class-visible body preserves the canonical path without
adding an explicit inline keyword. Header placement is a platform inference,
recorded in the source catalogs, not recovered lexical text.

Both const-reference and by-value extent controls reproduce Fly, so Fly
alone cannot establish the parameter type. Other Complete callers do: an
expanded by-value `SLimitData` parameter still gets its own sixteen-byte
copy, which moves the frame and callee-saved register roles. The Windows
extent overload therefore takes `const SLimitData&` and calls
`updateScreen` once instead of forwarding through the four-int overload,
and the seven-argument coordinate `ScrollTo` is a fixed-viewport stub
like the extent one. Every extra expansion level in that chain costs the
missile animators the budget for their final bitmap Draw's `getMap`.
Together these reproduce the three combatManager missile animators,
army::animate_missile, army::attack_wall, PowEffect, DrawFrame and
updateMouseGrid (91-98.5% under the CE chain); earthquake rises
89.14 -> 91.21% and Fly is unchanged. Defining the stub in the class body
rather than with the other out-of-class Windows definitions perturbs
events.cpp's unrelated DoCombat (95.53 -> 95.36%) through TU state.
The narrow family
reproduces three distinct objects across all 22 affected TUs; all 1102 Fly
bytes and 54 relocation operands agree with retail. Ordinary definitions of
its two local search helpers and removal of the redundant outer loop block
also preserve all five exact Fly targets (four states, two reproduced objects).

## Array initializers: an entry type's constructor is a site per element

A namespace-scope array initializer is its own `$E` body (a cb-16 wrapper
expands it at depth 1), so its site list is the element constructions.
Temporary copies into a plain class array are bitwise and add no sites, and a
variadic builder is never collected (flags without 0x40). When retail refuses
a nested expansion that no spelling of a plain array refuses, test an entry
type with a one-argument constructor taking the built value: each
`Entry(value)` adds a free (cb 30) site after the value's construction and
emits only the copy.

The slot-class table at 0x44cc00 needs `_Tidy` below 72 at the empty entry;
the plain array gives it 742 (1000 minus the cb-258 initializer, one site).
With fifteen entry constructors the empty mask's constructor is the first
of sixteen sites and `_Tidy` gets 637/16 = 39, reproducing all 336 bytes.
The game-context table at 0x4ecd00 needs all four `set` calls refused; with
eight sites they get 29, 35, 46 and 82 against cb 91 while `_Tidy` still
expands, reproducing all 224 bytes. An entry constructor taking the
unsigned long instead of the bitset gives 272 bytes. CodeWarrior reserves a
second stack temporary per element for such an entry type, which Mac's
artifact initializer shows (entries 8 bytes apart) and its game-context
equivalent does not.

How readers name the bitset matters as much: a `std::bitset` member adds
access cost to every reader, and in `UpdateMainWindow` that changes its
expansion into `OnSetAsHostMsg` (100% to 25.5976%). Deriving the entry type
from the bitset leaves the readers' source and costs unchanged.

### Recover the shared operation after a string assignment

`CheckCombatCheatCode` (0x472010) and `CheckAdvCheatCode` (0x402450)
recover their complete retail instruction streams when their final game and
campaign cheat marking uses one canonical `markGameAsCheated` helper. Mac
expands the same operation at 0x908..0x930, 0x8004c..0x80074, and inside the
combat kill-side worker at 0x75a40..0x75a60: store the game flag, test the
campaign global, reload the game global, and store the campaign flag. That
second global load supports a free operation, rather than a member caching
`this`. The name, shared boundary, and ODR-safe inline header placement are
inferred from the three expansions; the older Dreamcast handlers have direct
owning-source rows and do not prove an inline declaration.

Superseded (2026-12-11): the /Od SoD 3.1 build has no free marking helper.
All fifteen sites (both chat handlers, `cheatKillSide`, thirteen menu
cheats) store gpGame's flag in place and set the campaign's through an
`SCampaign` member (od:0x41d3f0, our `setCheater`); that form keeps every
one of them exact in retail.

The preceding passive C2 trace reproduces the compiled object and measures
caller cost 309, at the 1000 budget floor. Its assignment is the last candidate;
`_Grow` receives 210, `max_size` spends 41, and `_Tidy(false)` costs 152,
so the remaining 169 admits the expansion that retail does not make. Direct
reference use and `getText` alone leave the cleanup expanded. Restoring the
real marking operation after assignment retains that cleanup call naturally;
no library body, inline control, extra operation, or artificial scope changes.

The final combat body agrees across all 448 bytes outside its 25 matching
relocation sites. The adventure body agrees across 1,491 bytes and 89 matching
relocation sites. The fast comparison's sole remaining difference is the
queued `GiveArtifact` pointer-to-const-reference symbol rename: one combat
call and four adventure calls all target retail 0x4e3070. The kill-side body
and every other preexisting emitted body in these three TUs are unchanged;
the adventure TU additionally emits the retained string `_Tidy`. All 1,510
previously scored Mac pairs remain available with unchanged scores.

## Separate admission guards can recover a nested exception constructor

`VictoryConditionStruct::CheckForArtifactWin` (`0x5f1610`) reached 100%
by spelling its ordinary wrong-condition, null-player and disabled-player
rejections as separate guards. A joined short-circuit guard produced the
same game-path instructions but left `out_of_range`'s constructor as a call
where retail expands it and calls `logic_error` at +0x4c1.

The joined form's trace gave the final `bitset::test` 153 budget units,
its `_Xran` 95, and the nested 58-unit `out_of_range` constructor only 30.
The separate guards supply ordinary source control flow, not dummy work.
DC lines 32..41 distinguish the condition rejection from player admission;
Complete Mac 0x1fd5d8..0x1fd618 also retains separate failure paths. The
six-state guard/erase-result family reproduced the exact Windows form with
all helper calls and the iterator assignment retained. Nine component-test
variants alone did not resolve the exception-constructor boundary.


## Conditional helper results can change nested expansion

`town::get_castle_growth_bonus` (`0x5bf570`) emits the same exact retained
Windows body with early returns or a conditional result. The latter lowers
its VC6 inline cost from 84 to 72. Inside `get_growth_rate` →
`getAssembledLegionBonus` → `get_castle_growth_bonus`, this changes the first
`HasBuilding` budget from 53 to 68, admitting its 62-unit body and improving
`get_growth_rate` from 90% to 97.8947%. Both retained bonus helpers stay exact.
DC lines 1503/1504 and Mac 0x1b4c20 support the same ordered castle/citadel
queries and zero fallback; no helper body is pasted into its caller.

The caller's remaining six instruction differences concern the final
short-valued generator-bonus addition. Explicit narrowing, a named short
consumer and alternative Grail return forms did not close that residual.
The source-family controls reproduced the adopted improvement.

## Packed-bit reader: distinguish depth from budget

`hero::load` (0x4d7a20) retains the canonical `readPackedBits` →
`decodePackedBits` → bit proxy assignment chain. A reproduced C2 trace gives
the caller cost 964 and initial budget 1928. In its range-error path,
`basic_string::assign(const char*, size_t)` reaches depth eight with budget
319 and cost 69; the exception's string copy constructor also reaches depth
eight with budget 474 and cost 68. Their nested copy, end-marker and cleanup
operations exceed the default depth, rather than failing those budget tests.
Increasing caller statement mass cannot remove that boundary.

The historical 100% loader used a decoder loop pasted into `readPackedBits`
(`0fe618767`, with the final library pairing in `d989f8297`). Restoring the
decoder call in `ecaa9d412` left 94.9221% with the old peak retained. Keep the
canonical chain: neither that old peak nor the trace justifies flattening a
helper or adding an inline-depth pragma.

The campaign editor supplies a complementary budget example. Loki's retained
`readBitset<9>` (0x837b920) and `<48>` (0x837b630) extract each bit with a
right shift and `& 1`. Restoring that expression in the canonical pointer
helper lowers its VC6 cost from 89 to 87. Five expansions in
`TScenarioCrossover::read` before its 129-to-144 copy save ten budget units:
the copy enters with 391 instead of 381 and gives proxy assignment 43
instead of 41. Assignment then expands, while its nested `set<144>` stays
called, as at native 0x40817e. The newly emitted 96-byte specialization at
0x40f940 is exact. This is a recovered helper expression, not a forced
template instantiation. The containing reader is still non-exact; its
right-shift loop differs from retail's mask/test sequence, and the new
helper boundary does not establish a complete caller reconstruction.

## Single-edit replay scans and what they settle (2026-10-09)

A whole-unit trace plus `inline_replay` can test every single source-shape
edit of a divergent root in milliseconds: removing one candidate site with
its subtree, inserting free sites after any site in a game-owned body, or
moving the root's cb. Two filters keep the output honest. Count a retail
call that reaches an untraced label with the same leading name as an ICF
fold (ProcessHover's `_Destroy`, check_trade_supply's `insert`), not a
decision difference. And mark any fix that newly expands a site the trace
refused: its children are unknown, so the predicted call counts are
incomplete.

Across the 54 game units with non-exact rows, the scan settled two cases:

- `game::PerWeek` (0x4c8780) needed one fewer root candidate after
  set_recruits so the nested clear_recruits gets 117 against its cost 116.
  Dreamcast game.cpp:8563 takes `&heroes[i]` in the weekly-visit loop, and
  retail walks the rows without getHero's guard; the direct row closes it.
- `DisplayLCWinLoss` (0x4f2960) needed more caller cost; DC 3467/3472 and
  3519/3524 record coincident scope pairs (braced bodies) on both remote
  game-over arms, and restoring them raises 79.09 -> 81.85%.

Most remaining divergences want a caller-cost increase of 10..80 units.
Blanket bracing supplies that and lifts readTownData, LoadMap,
TViewArmyWindow::WindowHandler and type_monster_quest::setDefaultText by
5..9 points, but Dreamcast lists single scopes (unbraced bodies) at those
statements, so the braces are not evidence (see dc-line-tables.md, "Braced
bodies"); the leads are recorded beside each function.

## Campaign editor: missing free sites are accessor and helper calls (2026-10-24)

Several h3ccmped residues replay to retail's exact decisions only when the
root has more free (cb <= 40) candidate sites after a given point: earlier
nested shares (budget / sites remaining) shrink until retail's first
refusal appears, and the budget those refusals save lets a later site
expand. `predict-inline --tu UNIT --root NAME --add INDEX:COUNT` locates
where the sites must fall. Where the reconstruction reads a field directly,
an inline accessor or helper is the natural carrier and costs no code:

- TScenarioPropsCrossoverPage::_setCrossover (0x42a0d0) needs two after its
  first getBRetained: TScenarioCrossover's set accessors, 74.58 -> 100.
- TCampaignScenarioMap's constructor (0x40a1f0) needs three after the heroes
  map's pair destructor (or two before the map plus one after the loop):
  TPlayerInfo's inline setters, 88.63 -> 99.91.
- TScenarioPropsGeneralPage::OnOK (0x42b7c0) needs two after the region
  string construction: the page's scenario helpers, 84.95 -> 88.67.

Since resolved: TMFCFileBuf's constructor (its RTTI-listed private
TUncopyable base supplies the site), the starting-hero _insertChoice (the
hero mask's bracket-assign proxy) and the prologue page's OnOK (a
TScenarioPrologue operator!=). Still open with the same shape: the map
header reader's string reads. TScenarioCrossover's constructor, read and
write have no free-site solution: they need cost changes instead.

## A shared inline's cost is a constraint from every TU that uses it (2026-11-28)

`game::RandomizeEvents` (0x4c0cc0, 93.69%) keeps five calls we expand
(`SetWagon(resource, amount)`; the witch hut's bitset<28> constructor,
`operator[]` x2 and `reference::operator=`). With the root's 259 traced sites
saved (`predict-inline --tu game --json`), `--load` replays each hypothesis in
under a second and the exact fits are narrow windows, all of them an extra
310..350 units spent before the witch hut (its nested budget must fall from
302 to 42..82 and the wagon's from 95 to under 87):

| lever | exact window | ours |
|---|---|---|
| root cb | 2734..2753 | 2907 |
| `--add 235:K` free sites after the witch hut, with root cb | K=1 2778..2794, K=2 2824..2836, K=3 2870..2876, K>=4 none | 2907 |
| `NewfullMap::cell(x, y, z)`, six d1 sites | 55..57 | 37 |
| `~type_creature_bank` / `type_creature_bank()` / `vector<type_creature_bank>::push_back`, five d1 sites | 62..69 / 123..130 / 62..69 | 35 / 61 / 37 |

Matching the decisions is the whole gap: with a dead carrier in `cell()` the
function reaches 99.99% to 100.00%, its stream equal to retail's but for
trailing padding, ICF-folded labels and (with a live carrier) one SIB operand
order. The loop-head `z` in `edx` and the swapped `x`/`y` frame slots were
consequences.

Three reusable results from trying `cell()` as the carrier:

- **A release-elided VERIFY is not codeless; a dead arm is.** Every `x`/`y`
  read in `static_cast<void>(x < m_size && y < m_size)` keeps the argument as
  a second use, so `cell(x - 1, y, z)` materializes a `lea` instead of folding
  the `-1` into the displacement (98.13% against 99.99% for a member-only
  check), and member reads of `m_size` hoist loads in functions such as
  `advManager::GetCell` (100 -> 94.46%) although no decision moved. A
  constant-condition arm, `static_cast<void>(1 ? 0 : (x < m_size && y))`,
  costs the same tuples and leaves the bytes: 100.00% here, no hero change,
  only decision flips elsewhere.
- **Cost is shared; decisions are per site.** The cost-56 `cell()` flips
  `zCell` to a call in 15 `advManager` roots (nested budgets of 72 and 86
  against `zCell`'s 59) that are exact at 37. Built across 24 units that call
  `cell` or `getCell`, the neutral carrier (non-const overload only; the
  const one adds nothing) takes 25 rows from exact (14 advmgr, 3 ai_player,
  2 puzzlewindow, one each in game's own `ClaimShipyard`, mapcell, overview,
  philai, events, town) and lifts one CUR (customcampaign
  `initializeCrossoverHero` 96.16 -> 97.31); live carriers add artifact
  losses (22 advmgr, 3 mapcell, 5 hero). Replay `--cost` on every including unit's trace
  (`predict-inline --tu U --json`, then `--root` per symbol) before spending a
  shared accessor's cost on one caller; a window that no other TU tolerates
  says cell() is not that cost in retail.
- **Nearby functions can pull the opposite way.** `ValidateVictoryLossConditions`
  (same TU, no decision change at any cost) gains 98.16 -> 99.94 whenever a
  live check reads all three coordinates and loses (96.26) when it reads only
  `z`, so a score move in a sibling is not evidence for the carrier.

## Spellings that change a root's cb and not its /Od body (2026-12-13)

The Chinese SoD 3.1 `/Od /ZI` body fixes a function's locals, statements
and calls, yet several spellings of that same body give Complete's inliner
another root size (`homm3 vc6 predict-inline --tu UNIT --root NAME` prints
`cb`; `--solve` names the window retail's decisions need). Measured in
`ai_player`:

- `type_point start(expr);` against `type_point start = expr;`: +8.
  `AI_choose_destination` needs 1116..1123 for the loop's out-of-line
  `type_point::operator==`; copy initialization gives 1111, direct 1119.
- `for (int k = 0; ...)` against `int k; for (k = 0; ...)`: +3.
  `type_AI_player::calculate_demand` needs 1199 or more for sort's
  `_Unguarded_insert` expansion; the hoisted counter gives 1196. The SoD
  frame order says where a for-scoped declaration can stand (the counter's
  slot follows the locals declared ahead of the loop).
- A compound statement around a single-statement body: +2 a pair.
- No change: a scalar's initializer against a later assignment, `NULL`
  against `0`, `> -1` against `>= 0`, either operand order of a 64-bit `&`.

So a Complete drop that follows a SoD-exact rewrite is first a budget
question: read both cb values before changing the statements back.
