# The C2 register allocator - preference ranking, assignment order, why-reg v2

Historical experiment filenames below refer to the searches recorded here.
Per-function behavioral fixtures have been retired, as have generators for
completed matches; their last versions remain in Git history. New matching
uses VC6/retail comparison and the JSON runner. Keep any targeted behavioral
diagnostic under ignored `build/`, rather than maintaining a mock game suite.

Phase 4 of the vc6 area, deliberately a MINIMUM SLICE: reverse-engineer
enough of C2's register-assignment ORDERINGS and TIE-BREAKS to predict the
behavior catalog's **B1** class (the whole-body ESI/EDI/EBX role swap - the
modal plateau wall), plus the corners the same mechanism explains for free
(B8 zero-CSE register choice, B14 EAX-first naming lever, B15's eager char
homing). Spill heuristics, coalescing and the full allocator are explicitly
NOT modelled. Subject: the pinned **C2.DLL 12.00.8447** (hash-gated via
`_toolchain.PINNED`, image base `0x10700000`; all addresses below are RVAs).
The initial measurements are from 2026-08-10; later findings are dated below.
All use the pinned binaries under Wine.

## TL;DR

* C2 numbers the eight GPRs **machine encoding + 1**: 1=EAX 2=ECX 3=EDX
  4=EBX 5=ESP 6=EBP 7=ESI 8=EDI. The numbers are the symbol HANDLES of
  eight pre-created register symbols in the back-end symbol hash.
* There is **one fallback preference order**, a 0-terminated dword table
  `{1,2,3,7,8,4,6}` = **EAX, ECX, EDX, ESI, EDI, EBX, EBP** (const in
  `.rdata:0xa09f0`, runtime copy in `.databe:0xadff4`), consumed
  **first-fit** by regasg.c. The selector can first honor a preferred register
  or rotate through EAX/ECX/EDX (section 3a). Call-crossing values lose those
  three registers; byte-sized values lose ESI/EDI/EBP, ESP is excluded, and
  EBP is available only when frameless.
* Small standalone probes follow **creation order**: three call-crossing
  values take ESI, EDI and EBX; swapping their creation order swaps bindings.
  This is the minimum model, not a complete allocator description. The
  real-TU trace in section 3b also shows priority ordering, interference
  constraints and register costs deciding callee-saved assignments.
* The IL `sy` stream exposes named locals' front-end handle order, but this
  is not a general optimizer allocation order. The first-assignment controls
  in section 3 and shipyard's passive observations below bound that
  interpretation. Moving a bare declaration can change the front-end handle
  while leaving every register decision unchanged.
* The earlier B1 cases show register permutations with unchanged schedules.
  The minimum model labels some of these **C1 handle-state** cases when
  aliases are copy-propagated. That label is a hypothesis: unchanged
  schedules do not exclude changes to interference, costs or assignment
  priority, and do not uniquely establish a handle-order cause.

## 1. Method

1. **Navigation by the atlas.** `build/vc6/c2-tu-map.tsv` places
   regasg.c at `0x8941f..0x8cf95` (ICE anchor `0x8b906`) and color.c at
   `0x8e1f7..0x8f5e3` (anchors `0x8e474/0x8e877/0x8e9de`).
   `ghidra_scripts/regasg_probe.py` (read-only over the persisted
   `build/re/vc6/` project) dumped decompilation + disasm of both
   neighbourhoods and the register-set library they call into
   (`build/re/vc6/raw/regasg/`).
2. **Structure recovery.** The dumps expose a bitset-over-registers
   library (sorted 32-bit chunk lists; the iterator returns members in
   ascending numeric order), per-register state arrays indexed 1..8, and
   an allocatable-register test `reg && reg < 9 && reg != 5`.
3. **Table discovery.** A raw imm32 scan of the pinned bytes (same
   channel as the atlas corroboration - no Ghidra) located the dword
   sequence `1,2,3,7,8,4,6,0` twice: a const copy with a begin/end
   pointer pair, and a `.databe` runtime copy read exactly where the
   regasg.c decompilation walks a preference list.
4. **Identity proofs, two independent channels.**
   - The listing name table `.rdata:0xa9194` = `["eax","ecx","edx","ebx",
     "esp","ebp","esi","edi"]` is indexed `[0xa9190 + reg*4]` (byte-
     verified `8b 04 95 90 91 7a 10` = `mov eax,[edx*4+0x107a9190]` at
     `0x74b23` and five sibling sites, mdlist.c) - so internal number 1
     prints "eax", 8 prints "edi".
   - regasg.c `0x8c1dc` removes exactly registers {7, 8, 6} from a
     pseudo's candidate set when its width field is 1 byte - and
     {ESI, EDI, EBP} are precisely the three x86 GPRs with no 8-bit
     subregister.
5. **Behavioral oracle.** Standalone probes against the pinned SP3 CL
   (historical `/ML` probe: `/O2 /Ob2 /Oy- /Op /ML /Gr /GX /GR- /D_WINDOWS`)
   measured the assignment order, its overflow, the byte-width exclusion
   and the creation-order flip (section 4).
6. **Real-case validation.** The model was run against retail via the
   delinked target objects on two catalog B1 rows and one deliberately
   reopened B14 row (section 6).

## 2. Address ledger (C2.DLL 12.00.8447, RVAs)

<!-- c2-role: site 0x8be6c rebindRegisterPreferenceLoop -->
<!-- c2-role: site 0x8c1dc chooseCandidateRegister -->
<!-- c2-role: function 0x3356b bindTemporaryRegister -->
<!-- c2-role: site 0x3356e storeTemporaryBinding -->
<!-- c2-role: site 0x323fe storeIndexedTemporaryBinding -->
<!-- c2-role: global 0xac380 currentFunctionBody -->
<!-- c2-role: global 0xa09f0 initialRegisterPreferenceOrder -->
<!-- c2-role: global 0xadff4 registerPreferenceOrder -->
<!-- c2-role: global 0x9d6ec registerBindings -->
<!-- c2-role: global 0x9d6c8 registerConflictSets -->
<!-- c2-role: global 0xac730 registerDescriptors -->
<!-- c2-role: global 0xa9194 registerEncodingNames -->

These inferred role labels are supported by the reads and probes below.
The `site` labels name observation points, not recovered function starts;
their physical intervals may be fragments of larger compiler functions.

| what | where | evidence |
|---|---|---|
| preference table, const `{1,2,3,7,8,4,6,0}` | `.rdata 0xa09f0..0xa0a10` | imm scan; begin/end pointer pair at `0xa0a14/0xa0a18` |
| preference table, runtime copy | `.databe 0xadff4..0xae010` (0-terminated) | read as `DAT_107adff4` + walker `&DAT_107adff8` |
| the first-fit walk (re-bind) | regasg.c `0x8be6c` (reads table at `0x8be77/0x8be92`) | decomp: walks the table until `binding[reg]==0 && !conflict(reg)`, then re-binds |
| the first-fit pick (candidate set) | regasg.c `0x8c1dc` (reads table at `0x8c1de/0x8c1e3`) | decomp: candidate set = all table entries; byte-width removes {7,8,6}; pick = first table entry in the surviving set |
| per-register binding array `binding[reg]` | `.bssbe 0x9d6ec` (dword[9], index 1..8) | `(&DAT_1079d6ec)[reg]` = owning node, 0 = free |
| per-register conflict sets | `.bssbe 0x9d6c8` (ptr[9]) | `DAT_1079d6c8 + reg*4` |
| machine-register descriptor array | `.databe 0xac730`, stride 0x54 | flags byte at +5 (`0xac735 + reg*0x54`), dword at +0x34 |
| register-name table (listings) | `.rdata 0xa9194`, indexed `[0xa9190 + reg*4]` | sites `0x74b23/0x74fe9/0x7505e/0x752ec/0x75315/0x75394/0x753c1/0x7542e` (mdlist.c) |
| back-end symbol hash (registers = handles 1..8) | buckets `.bssbe 0x9d88c` (1024 entries; key at sym+0x1c, chain +0x2c) | lookup fn `0x232ec` (`[handle & 0x3ff]`) |
| allocatable test `reg && reg<9 && reg!=5` | regasg.c neighbourhood `0x8bde7` (Ghidra body fragmented) | ESP(5) never allocatable |
| node class table / per-class register sets | `.rdata 0xa09c4` (`[u16>>12]`), `.bssbe 0x99034` (`[class*4]`) | color.c reads both |
| color.c anchors: pressure walk / spill driver / live-range splitter | `0x8e474` / `0x8e877` / `0x8e9de` | `0x8e877` counts {7,8,6} membership separately; `0x8e9de` executes the split when pressure exceeds the limit |
| regasg.c ICE anchor (coalesce/rewrite walk) | `0x8b906` | uses `0x9d6ec`/`0x9d6c8`; byte-width `{7,8,6}` conflict add |

`homm3 vc6 atlas` row `0xadfe4` (the census's `ehexcept.c|regasg.c` writer
cluster) sits 16 bytes before the runtime preference table - the "list/
regasg allocator state" neighbourhood the atlas flagged is exactly this
block.

### Passive temporary-binding observations

```sh
homm3 vc6 trace-registers rmg --fn createShipyardConnection
```

This captures the manifest source/profile once, then replays identical C1
streams through unmodified and instrumented C2. The whole objects must agree
outside the four timestamp bytes before `bindings.txt` is published under
`build/vc6/shim/gate/register-trace/<unit>/`. Both replays use the same output
path because `/Z7` includes that path in its object metadata. A changed byte,
failed compile, or missing observation rejects the report. The hook-free shim
is restored in `finally`, including failure paths. The normal matching object
is never replaced.

The two guarded stores are `0x3356e` (`binding[ESI] = EDX`) and `0x323fe`
(`binding[EAX] = EDX`). The first belongs to the complete routine at `0x3356b`:
it stores the binding, marks the register descriptor used through `0x3359b`,
and returns that descriptor. The second is an independently observed store;
its label does not claim the surrounding routine's complete purpose. Each
snapshot records the selected register and the binding table **before** the
store. `currentFunctionBody` supplies the containing function's actual mangled
name. Value category at `+4` and handle at `+0x1c` are captured together, avoiding
stale identities from reused heap addresses.

These are compiler temporary identities, **not recovered C++ local names**.
Category 3 names an expression temporary. This does not observe all coloring,
spills, releases, or register occupancy; an empty binding-table slot does not
prove that the corresponding machine register is available for any value.
In particular, the two older first-fit sites at `0x8be6c` and `0x8c20d` did
not fire for the shipyard function, while the two stores above produced 151
observations. That result limits the explanatory reach of the simple model
below; it does not explain the late `guardValue`/`entranceX` allocation.

A scratch `/Z7` control also produced 151 events, with whole-object equality
under instrumentation and the same 1472-byte candidate function section as
the release compile. Its generated temporaries still lacked source-local
names. This control therefore does not authorize labeling those handles as
`guardValue` or `entranceX`. The candidate section includes alignment padding;
the authoritative retail function remains 1456 bytes.

### Back-end order after coloring, traced (2026-12-07, lane OW)

`HOMM3_VC6_COVER` + `HOMM3_VC6_COVER_SEQ` (the trace shim's ordered entry
log with each entry's return address) over `commitTreasureGroup` (rmg)
gives the per-function order after global coloring. In the allocation driver
(`0x2d401..`): `0x22463` priority (14 calls), `0x2450d` list, `0x245c3`
coloring (43, one per decision), `0x24877`, then `0x32467` rewrite of the
group operands, once. The per-function back-end driver `0x643b4` then calls,
in order:

| call site | routine | what it contains |
|---|---|---|
| `0x6859c`/`0x685a3` | `0x9ab4`, `0x319ef` | `0x325be` (block walk), `0x32bfb`, `0x3232d`, the local binding walk `0x323c8` (every rotating request: `0x33273` from `0x32424`, the binding store `0x3356b`, `0x1f828` from `0x3245a`), `0x32c60`, `0x32f17` |
| `0x685c7` | `0x31ae7` | `0x1f902`, `0x32fbc`, `0x3311e` |
| `0x685da` | `0x31e76` | `0x31ef3`: `0x32062`, `0x32170`, `0x322b9`, `0x3230c`, `0x48e7b`, `0x49336`, `0x49846` |
| `0x685ed`/`0x6860d` | `0x335b0`, `0x335cd` | `0x34a2f`, `0x33bc5` (the `0xa47e..0xab75` cluster), `0x345a5`, `0x3460d`, `0x1f878` |
| `0x68644` | `0x3465c` | `0x34681` ... |

The loop-exit loads (state-oracle.md) are emitted somewhere in this chain;
which routine appends them, and whether a later one (a scheduler) reorders
them, is still open. The next step is a differential: two compiles of one
function that differ only in those loads, compared by this sequence.

## 3. The model

Implemented pure and compiler-free in `scripts/homm3/vc6/_regmodel.py`:

```
PREFERENCE = (eax, ecx, edx, esi, edi, ebx, ebp)      # the 0xadff4 table
for pseudo in creation order:
    take the first PREFERENCE register that is
        not already bound,
        not EBP unless the function is frameless (/Oy),
        not EAX/ECX/EDX if the pseudo crosses a call,
        not ESI/EDI/EBP if the pseudo is byte-sized;
    none left -> frame-homed
```

Consequences within this minimum slice:

* scratch values follow this order only on the fallback path; the preferred-
  register and rotating paths below can override it;
* call-crossing values: ESI, then EDI, then EBX - the observed B1
  register population everywhere in the corpus;
* a hoisted zero (B8) enters the same walk: EAX in a leaf, the first
  free callee-saved under calls;
* a byte-sized call-crossing value's candidate set shrinks to {EBX} -
  measured: VC6 frame-homes it at its definition and lets the widened
  reload take the normal walk. This is the mechanism BEHIND B15's "VC6
  homes char locals far more eagerly than ints".

### 3a. Volatile-register rotation is active in a real TU (2026-09-07)

The selector at C2 RVA `0x33273` has three paths before spilling:

1. Honor the pseudo's preferred register (`pseudo+0x2c`) when it is free and
   absent from that register's conflict set. This does not advance the cursor.
2. When the dword at `0xac0b0` is nonzero, start at the cursor stored at
   `0x9d710` and cycle through the table's EAX/ECX/EDX prefix. Skip occupied or
   conflicting registers; after success, advance to the following register,
   wrapping to EAX. If none qualifies, continue to the fallback.
3. Scan the full preference table from its beginning.

The binder at `0x3356b` receives the selected register in ECX and the pseudo
in EDX, then writes `binding[register]`. Entry hooks at these two RVAs expose
the cursor, preferred register, pseudo ID (`pseudo+0x1c`), and binding without
changing compiler decisions. Preserve GPRs, EFLAGS, x87 state and last-error
state, and verify the resulting object against an uninstrumented replay of
the same captured IL.

`TObjectType::setImageName` at retail `0x514610`, compiled with its configured
`/O2 /Ob2 /Oy- /Op /MT /Gr /GX` profile, produced 36 requests and 36 bindings
through this selector. Rotation was enabled. Its first four requests had no
occupied registers:

| Request | Cursor before | Selection | Cursor after | Path |
|---|---|---|---|---|
| 1 | EAX | EAX | ECX | rotation |
| 2 | ECX | ECX | EDX | rotation |
| 3 | EDX | EDX | EAX | rotation |
| 4 | EAX | EAX | EAX | preferred register |

The complete 156,637-byte object was identical outside its four timestamp
bytes. A separate `/Z7` replay also passed full-object identity (421,028
bytes) and reproduced the normal function's bytes. The latter exposes
candidate statement origins for the allocation requests. The controls are in
`build/least-matched/object-image-20260907/register-rotation-trace/`.

The lookup's reference-return and value-return controls make the effect
observable in this caller. With a reference return, request 7 allocates EDX
for the mapped-value load at node offset `+0x1c`, advancing the cursor to EAX.
The value-return control lacks that request: it has 35 requests and reaches
the following allocation with the cursor still at EDX. Its full 156,709-byte
object also passed replay identity. The score falls from 96.6403 to 87.8696;
the changed scratch allocation follows from a missing request, rather than
requiring a different register preference table.

Consequently, another allocation or a change between preferred-register and
rotating selection can change subsequent scratch-register choices. An empty
binding array does not imply EAX will be selected: both the cursor and the
conflict sets matter. `_regmodel.assign` remains a model of the documented
call-crossing slice; it does not model this cursor or the complete selector.
No modified-compiler result is a matching checkpoint.

The local selector does not account for every emitted register. A second
byte-verified trace at `0x323c8` records operands as the binding-update walk
receives each instruction. In the same function it visited 251 instructions,
with the same 36 selector requests and 55 writes of already assigned registers
at `0x323fe`. The registry's `_Last` load at function offset `+0xd0` already
has EAX assigned to a local temporary (backend ID `0x105`, symbol kind 4).
It does not pass through the scratch selector. The cache's `_Last` load at
`+0x140` does: request 10 selects EDX for a kind-3 pseudo. The two similar
loads therefore require different allocation evidence; cursor arithmetic
alone cannot explain both.

The instruction trace reproduced its complete 421,030-byte `/Z7` object
outside the timestamp and the normal function's 800 bytes including padding
(SHA-256 `bf79c365b8fa6c15b2139eca7ade8fef3b8ab10fd1daff5d8c6eb8903c005314`).
Controls are under
`build/least-matched/object-image-20260907/instruction-binding-trace/`.
At this checkpoint, naming the append position, using `push_back`, assigning
the iterator in the insert argument, and naming the caller's index reference
are byte-identical. These spellings do not change the observed ownership.

Hook boundaries must preserve branch-entry addresses. The binding store at
`0x323fe` is seven bytes; `0x32405` is a branch target. A nine-byte trampoline
that also steals `mov esi,[esi]` at that target makes the traversal loop
without advancing on its skip path. The seven-byte hook leaves that target
intact and passes the object-identity check.

`homm3 vc6 states SEL --knob rotate` logs every rotating request of one
function and replays it with the cursor moved one step before request n
(`HOMM3_VC6_ROTATE`, hook at `0x332d5`; [state oracle](state-oracle.md)), so a
one-step rotation residual is located by request number before any source
probe.

### 3a-1. An inlined getter's result does not advance the rotation (2026-11-29)

**Symptom.** From one instruction onward, every scratch register is one
rotation step off (EAX -> ECX -> EDX -> EAX). The first shifted instruction is a
plain member load that retail keeps in EAX:

```
retail                              candidate
mov eax, [esi + 0x2f0]              mov ecx, [esi + 0x2f0]
mov ecx, [esi + 0x2ec]              push ecx
push eax                            mov ecx, [esi + 0x2ec]
call getScenario                    call getScenario
```

Calls, control flow, frame and callee-saved registers all agree. Later temps
(window handles, vtable loads, static-init copies) are the same loads in
rotated registers.

**Cause.** A member read written directly as an operand (`f(m_index)`) is a
rotating request (path 2 above): it takes the cursor's register and advances
the cursor. The same member read through an inlined accessor
(`int index() const { return m_index; }`, `f(index())`) arrives as the
inline's return value. That value takes EAX and the cursor stays where it
was, so every later rotating request lands one register earlier. The source
difference is invisible in the instruction list: both forms emit one load.

**Measured.** h3ccmped `TScenarioPropsGeneralPage` reads its scenario index
at 0x2f0. Routing `_getScenario()`'s argument through an inline
`_getScenarioIndex()` took four functions to 100.00% in one edit: OnInitDialog
94.25, OnImportButton 98.26, OnRefreshButton 99.89 and OnExportButton 95.54
(OnOK 88.67 -> 92.54, and 100.00 with the spellings noted beside it).
Before the edit `homm3 vc6 trace-registers` showed the candidate's twelve
selector requests in OnImportButton in strict rotation; retail's registers
need the scenario load out of that sequence. `homm3 vc6 compile-m` gave one
assembly per function over 64 declaration offsets, so this was never handle
state, although earlier notes said so.

**How to recognise it.**
1. Run `homm3 vc6 compile-m UNIT --score`. `M=1` for the function rules out
   declaration-count state; the difference is in the source.
2. Read the diff with literals visible (`homm3 sema diff VA --why-bytes`, or
   the raw normalized objects; `--asm` masks them). Look for the first
   register-only difference: a `mov eax, [reg + disp]` in retail whose
   register differs in the candidate, followed by the same instructions in
   rotated registers.
3. The displacement names the member. Check how the class reads it elsewhere.

**What to do.** Read that member through an inline accessor at the first
shifted site, and at every other site where retail holds it in EAX. A direct
read is still right where retail's register follows the rotation. Give the
accessor the owning class's natural name; mark it inferred when no native
build records it.

**A getter is also an inline site.** Each getter call is a candidate in the
caller's inline budget, so adding one can turn a later expansion into a call.
In `TScenarioPropsGeneralPage::OnOK` the getter at the old-campaign lookup
gave retail's registers but made six top-level sites share the budget left
after the description string, and `string::_Tidy` (cost 152) stopped
expanding at 846 / 6 = 141. A short-lived local copy of the member
(`int scenarioIndex = _m_scenario;` just before the lookup) has the same
register effect without the site and is exact there. Check
`homm3 vc6 predict-inline --tu UNIT --filter NAME` after adding a getter.
A plain integer cast of the member does not have the effect; the value has
to be copied into a new variable or returned from an inline.

**Limits.** The effect needs the getter to be expanded inline and its result
to be free to take EAX. When EAX is busy (a pending call result, for example)
the value falls back to the rotation and the two forms can emit the same
code. The reverse residual also exists: a candidate accessor where retail
reads the field directly leaves the candidate one step *behind*.

**Second measured case (2026-12-06).** `TViewArmyWindow`'s battle
constructor (0x5f3360) passes the luck to its description from a local read
just before the call (`int currentLuck = getLuck();`) and limits the member
directly inside `create_luck_widget`: 99.02 -> 100%. The getter written as
the argument gave retail's registers at the call but was one more top-level
site, and `reserve`'s `_Ucopy` (cost 60) stopped expanding at
(2408 - 169) / 22 = 101 less `capacity`'s 42. Dreamcast's line table
points at such a local: a row of its own that reads the member between the
previous statement and the call (line 102 there, against lines 100 and
107).

**Third measured case: a forwarding query one getter too deep
(2026-12-06).** `ScenarioStruct::getStartOptionCount/getStartOptionPlayer`
forwarded through the inline `getStartOptions()` (`return
getStartOptions()->getCount();`). With the member read directly
(`return m_options->getCount();`) the scenario pointer that feeds the option
load moves one register back: Select (retail EAX) 97.87 -> 100,
UpdateAllyEnemyFlags (retail ECX) 99.90 -> 100 and pruneCrossoverHeroes
99.95 -> 100, with every other caller unchanged. Earlier probes had varied
the caller (getScenario(), a named scenario local, direct m_scenarios[]) and
stayed flat: when the rotation step sits between two nested inlines, check
the inner forwarding body too, not only the caller's spelling.

**Fourth case: a dead getter result (2026-12-10).** The RMG's
`openConnectionPath` kept one rotating request too few ahead of its second
`setPathClearance(1)` tile load (99.90; the state oracle said one request
fewer before request 5 gives 100). The /Od SoD 3.1 game's body stores
`getMovementCost()` into two locals that nothing reads, before the
predecessor copy and after the step (a check the release build compiles
out). Restoring those two dead stores gives 100: the stores vanish at /O2,
but their expanded getters still change the request sequence ahead of the
tile load. When a
residual needs a value the code never shows, look for a dead local in the
/Od body.

### 3a-2. A local that one statement takes the address of stays in memory (2026-12-06)

**Symptom.** Retail stores a pointer local to its frame home and reloads it
before each use, where the candidate keeps it in a callee-saved register and
spills other values instead. Classic Mac shows the same local stored and
reloaded at every use; CodeWarrior does that only for an address-taken local.

**Cause.** One function-scope variable serves two places, and one of them
takes its address: `CampaignHeaderStruct::load` (0x488880) appends each new
record with `push_back(scenario)` (a `const T&` parameter) and reuses the
same pointer in the later map loop. A block-scoped pointer per loop is two
variables, and the second is promoted to a register.

**What to do.** Look for the statement that binds the local's address (an
append, an output or reference parameter of an inline helper) and declare
one variable for both uses. In `load` this made both loops instruction for
instruction retail's (88.80 -> 93.87%; the rest is inline budget).

### 3b. Global assignment uses register costs (2026-09-07)

Before the local walk, `0x245c3` assigns a register to each selected live-range
group. Its candidate set is at `group+0x20`; the chosen descriptor is stored
at `group+0x10` (`0x2475e`). It clears the nine-dword cost array at `0x9d868`,
adds competing groups' copy costs and singleton-candidate penalties, then
subtracts the current group's copy preferences. It picks the eligible
register with the lowest signed cost; ties follow the constant preference
table. This is distinct from the local selector's rotating cursor.

A hook at `0x24754` records that final decision before the candidate set is
freed. `0x32467` later rewrites group-valued operands using the chosen
descriptor; calls from `0x32526` to `0x1f828` expose that connection. The
`setImageName` trace records 23 global assignments, visited in descending
order of the priority field at `group+0x0c`, rather than source-definition
order. Replaying minimum-cost selection over the recorded sets and costs
reproduces all 23 choices. Examples:

| Value | Eligible registers | Relevant costs | Choice |
|---|---|---|---|
| loop index `cell` | EBX, ESI, EDI | EBX=2000; ESI=EDI=0 | ESI |
| `maskFile` | EBX, EDI | EBX=1000; EDI=0 | EDI |
| parameter `name` | EBX, ESI, EDI | ESI=1800; EBX=EDI=0 | EDI |
| registry end temporary | EAX, ECX, EDX, ESI | all zero | EAX |

The already rejected loop-local counter control (92.0079%) provides a
second trace. Its index is still assigned ESI first. The later initialization
shortens its live range: `maskFile` now permits ESI as well as EBX and EDI,
with unchanged costs, and chooses ESI. The name parameter also chooses ESI;
`this` then has only EBX/EDI available and chooses EDI. Moving an initializer
therefore changes interference and costs without changing which of these
values is processed first. Declaration/handle order alone is insufficient.
All 22 choices in this control pass the same minimum-cost replay.

Both instrumented `/Z7` objects reproduce their uninstrumented replays outside
timestamps (421,023 and 421,144 bytes respectively), and each function agrees
with its normal-profile compile. Artifacts and the 45-choice replay are under
`build/least-matched/object-image-20260907/global-color-trace/`. The current
function remains at 96.6403%; none of these diagnostic hooks changes a
compiler decision or constitutes a matching checkpoint.

#### Tracing it: `homm3 vc6 color-trace` (2026-12-07)

```sh
homm3 --image h3ccmped vc6 color-trace 0x00408dd0            # order, priority, costs
homm3 --image h3ccmped vc6 color-trace 0x00408dd0 --probe --save base
homm3 --image h3ccmped vc6 color-trace 0x00408dd0 --only 6,8 --verbose
homm3 vc6 color-trace --show base                            # saved, verbose
homm3 vc6 color-trace --compare base variant                 # align by footprint
```

The forcing shim's `0x24748` hook (decision-forcing.md, stage C) also logs
the cost array `0x9d868` (nine signed dwords, indexed by register number)
and the group pointer. Each row prints C2's processing order `k`, the
priority at `group+0x0c`, the eligible registers with their costs and the
choice; every row is checked against the lowest-cost/preference-table rule
(`!!` marks a row the rule does not reproduce). Groups have no source names:
`--probe` forces each decision to its next eligible register (one replay per
decision) and lists the instructions that move, which names the group, and
scores that alternative against retail's strict stream (`<<<` marks a
decision retail made the other way). `--only K,...` probes a subset. Forcing
changes neither source nor TU state; it only shows which group's priority,
eligibility or cost to move with a source hypothesis. A replay recaptures
the unit once (a few minutes for a large TU); probing costs one C2 replay
per decision.

First use, `TScenario::_TImpl::setMap` (h3ccmped 0x408dd0, 96.90%): 78
decisions, all reproduced by the rule. The ESI/EDI swap is an order
difference between three groups that share the bonus branch:

| k | priority | ours | members (footprint) | retail |
|---|---|---|---|---|
| 6 | 83 | ESI | `pOldMap`'s wrapper, the new player's index×7, the building-bonus loop index | EDI |
| 7 | 81 | ESI | the hero-bonus loop index | EDI |
| 8 | 81 | EDI | the zero constant and `pBonusOptions` | ESI |

ESI is eligible for the zero/`pBonusOptions` group only while neither of the
other two holds it, so retail must color it first: forcing k=6 and k=7 to
EDI lets it take ESI and lifts the strict similarity 0.8456 -> 0.9808. The
source target is that group's priority above 83 (or both others below 81)
with the same instructions. Spelling the bonus loop `while (i-- > 0)` lowers
k=6 to 81 but changes the loop code; re-reading the player through
`pBonusOptions->getPlayer()` after `setPlayer` leaves the priorities
unchanged (the read is forwarded before coloring); testing the player first
and taking `pPlayer` once after the join raises the group to 89 (0.9511)
but adds the reload retail does not have.

#### The priority (2026-12-07)

`group+0x0c` is computed per register class by `0x22463` (called from the
allocation driver at `0x2d4c7`; the "groups" are back-end symbol records,
the same objects `0x2450d` collects from the symbol hash and `0x2371a`
inserts into the coloring list). It walks the function's basic blocks and,
for every symbol live in a block:

```
priority = sum over live blocks b of   m_b * r_b   if the symbol is referenced in b
                                       -m_b        if it only lives through b
m_b = (values b touches) * 2^depth(b)     depth: block byte +0x6e (loop nesting)
r_b = the block's reference count (+0x18; 2 per occurrence)
```

The three update sites are `0x22d4c` and `0x22d6b` (referenced: `prio +=
m*refs`, refs reset) and `0x22d99` (live-through: `prio -= m`). The
block factor is not its instruction count: at `0x22570` it is the
population of a register-class operand set the walk fills (`0x22779`) plus
the length of the block's referenced-symbol list (flag 8, `0x2262a`),
times the loop weight; a block of seven instructions can weigh 5. The list is
kept in descending priority, ties by `+0x40` descending (`0x2371a`). So a
value earns priority for references in long and loop-nested blocks and loses
it for every block it is merely carried through, each weighted by that
block's size. Source edits move it only through the IL that survives to
allocation: copies, dead initializations and re-reads that CSE removes do
not count (setMap round 5); moving real operations between blocks does.

Each color row also carries the symbol's handle (`+0x1c`) and its tie key
(`+0x40`), printed as `h<handle>/t<tie>`: between equal priorities the larger
tie key is colored first. In setMap the zero/`pBonusOptions` group is
`h17/t61`, behind the hero-bonus index `h1d/tb9` at the same 81, so it needs
a strictly higher priority than both index groups.

`homm3 vc6 color-trace SEL --priority` (shim env `HOMM3_VC6_PRIO_TRACE`)
prints each decision's terms (`b13:+8x4 b16:-6 ...`, block ordinals in walk
order) and checks them against the priority; a symbol C2 walks twice keeps
its last walk, and `!!` marks the few rows whose walk the log cannot
separate.

setMap's zero/`pBonusOptions` group shows the mechanism exactly:

| block | ours (81) | `pPlayer` first (92) |
|---|---|---|
| b13, bonus-branch entry (`pBonusOptions` loaded, the old player's index) | +8x4 | +10x4 |
| b16, after the old town ternary (the new player's address) | -6 | -3 |

Computing `pPlayer` first moves the new player's index and address
values from b16, where the group is only carried, into b13, where it is
referenced: +8 and +3. CC3's test-first form (89) gets its +8 elsewhere:
the `setPlayer` arm shrinks (`b18:+5x2` -> `+2x2`) and the join block
that re-reads `pBonusOptions->getPlayer()` and recomputes `pPlayer`
references the group (`b19:-2` -> `+6x2`). Retail emits neither the early
address nor the reload, so its extra weight must come from one more value
in a block that references the group (b13 or b18: +4 each) or from a
reference in b19 that leaves no instruction. Retail needs at least +3 over ours (above the 83 of
the building-bonus index, `b27:+14x4` in its loop) with the old town test
still emitted first.

What a block's factor counts (setMap, lane FS, 2026-12-07; the shim's
`prio` rows list every symbol a block references, `refs=0` included):

* constants are symbols of weight 0 and count toward the factor: the
  bit-field masks, `-1`, the zero, and address constants such as a
  `dynamic_cast`'s RTTI operands. One used in a loop is referenced in the
  loop's preheader; one used in two loops in their common dominator (the
  source type's RTTI address of setMap's two bonus loops lands in the
  town test's block). So a literal shared or not shared between two uses
  moves the factor of blocks that show no instruction for it;
* a call result bound to a named local and then tested is a symbol where
  the unnamed test of the result is not (a named building-bonus cast
  result raised that block's factor from 14 to 16). Copies of values that
  already are symbols (a named reference, pointer, count, bool or index
  copy, `for` against `while`, `--i`) change nothing;
* a reference bound to `base + offset` is a value of its own only when the
  base is in memory (setMap's `heroes` off the frame-homed `pPlayer`); off
  a register base it is folded into its uses.

The tie key looks like the position of a symbol's last definition (blocks
in order, backwards inside a block; inferred from setMap's keys, not read
out of C2): a loop index carries the position of its in-loop update, a
pointer defined once that of its definition, and a coalesced temporary
that survives its named local keeps the same key. A single-definition
symbol then loses every tie against a later loop's index.

#### The register cost, read out of C2 (2026-12-07)

`0x245c3` (group in ECX, register class in EDX, one stack argument: the
set of interfering groups) fills the nine-dword array `0x9d868` and picks
the register. Everything that can make a register dearer is in it:

```
cost[R] = 0                                               (0x245cc)
for each interfering group N in the set, if N[+0x3c] > 0: (0x2467a..0x2469c)
    for each preference p of N (list N[+0x34]):           (0x24643..0x24678)
        if p.register is in N's candidate set (N[+0x20]):
            cost[p.register] += p.weight
    if N has exactly one candidate register S:            (0x246a5..0x246e7)
        cost[S] += 100 * N[+0x3c]
for each preference p of the group itself:                (0x245f9..0x2461d)
    cost[p.register] -= p.weight
choice = the first register of the class's order table (0x107a0a14[class],
         zero-terminated) that is in the group's candidate set and whose
         cost is strictly below the best so far           (0x246f0..0x24742)
```

A preference is a node `{next, register descriptor, weight}`; `0x230c9`
adds one (weight 1, or +1 on an existing node) and does nothing for a
group that already has its register. There are two sources and no other:

* the priority walk `0x22463` (calls at `0x226a9`, `0x227ff`, `0x22905`,
  `0x22931`, `0x22d23`): a move between the symbol and a physical register.
  The traces show a call's result (a count taken from `size()`: EAX -1)
  and its `this` argument (ECX -1 per call); the five sites were not
  decoded one by one, so which other fixed operands (shift count in CL,
  the EDX:EAX of a division, ESI/EDI/ECX of a string operation) reach
  them is an expectation, not a reading. One per occurrence; the loop
  depth does not weigh it;
* after a group is colored (`0x24853`): every member of the set `0x9d860`
  gets one preference for the register just chosen. The set is filled at
  `0x23a5b` and `0x23e01` while the group's tuples are walked; as far as
  those two sites were read, a member is an uncolored symbol that a move
  connects to the group and that does not interfere with it. This is the only way a
  callee-saved register is ever preferred or made dearer, string
  operations aside.

So a register costs a group more when an interfering neighbour wants it
(a call's `this` in ECX, a result in EAX, a copy partner of something
already in that register) and the neighbour could still take it, or when
a neighbour has nothing else left (100 times the neighbour's `+0x3c`, a
weighted count the priority walk keeps, updated at `0x226d9`, `0x2286d`,
`0x229c2` and `0x22c33`; the 1700..13300 on EBX in setMap are neighbours
that can only have EBX, `this` among them). It costs less when the group itself moves to
or from it. Not in the cost: the save of a callee-saved register, block
weights, and neighbours that are already colored (their register is
simply taken out of the candidate set, `0x24775`..`0x247c4`). Equal costs
go to the table order, ESI before EDI before EBP in the traces, so two
callee-saved candidates at cost 0 always give ESI: order (priority, then
the tie key) decides who meets that choice first.

The tie key is written at `0x2cefe`, in a walk over definitions: the
group of the defined live range takes the walk's running ordinal, each
definition overwriting the last. That is the "last definition" the keys
show. Re-read (lane OS, 2026-12-07): the ordinal is a block counter, not
a tuple counter. `[esp+0x20]` is incremented once per visited block
(`0x2d05d`, the only write; the walk follows `block+0x0c` and skips blocks
without flag `+0x09 & 1`), and the block's definition list `+0x1c` (kind
1, opcode `0x107ae040`) stamps every defined symbol's group with it. So
two definitions in one block give the same key, and only a definition in
a later block can raise a group's key. The coloring list insert
(`0x2371a`) orders by priority descending, then by this key descending
(unsigned), as stated above.

setMap as the worked case: the hero loop's index is colored at 87 ahead
of `pBonusOptions` (same 87, smaller key) with ESI = EDI = 0 and takes
ESI. For ESI to cost it more, `pBonusOptions`, `this`, the `end()`
temporary or another neighbour live across that loop would have to be a
copy partner of the one group already in ESI by then (the starting-hero
loop's index, priority 129) or be left with ESI alone; for EDI to cost it
less the index itself would have to be moved to or from the group in EDI
(the starting-hero arm's hero value, 122). No statement of the bonus
branch can copy to or from a local of the starting-hero branch, a fixed
ESI/EDI operand needs a string instruction retail does not have, and the
index's type does not enter. The cost side is closed for this function;
only the order can produce retail, which is the priority tie. A counted
`for (i = n; i > 0; i--)` over `i - 1` does split the index and color
`pBonusOptions` first (79 against the split parts), but keeps `i` and
`i - 1` in two registers (94.47).

#### Cached constants are split pieces colored by the same driver (2026-12-11, lane OM4)

A constant held in a callee-saved register (`xor edi, edi` ... `push edi`,
`mov ebx, 1` on both edges into a join) is not chosen by a pass after
coloring. Every distinct constant has one pseudo (handle-period.md), and
its live range is cut into pieces before the coloring list is built; each
piece is a group of its own (`group+0` is the constant's pseudo, so
`HOMM3_VC6_COLOR_DUMP` names it) and goes through the allocation driver's
loop (`0x2d401..0x2d784`) like any value. In oldmain 30 of the 192 color
rows are such pieces (the zero alone has eleven, 2..90 uses each).

* **Weight** (`group+0x3c`, filled by the priority pass `0x22463`): each
  use adds its saving times `2^depth` (`0x23031`/`0x23685`, at `0x229b2` and
  `0x22c1b`), each load of the constant (opcodes 0x163/0x164) subtracts its
  cost times `2^depth` (`0x226d1`, `0x22860`). The savings look like byte
  counts (a dword store of 1 saves 4, a `push` 1); `+0x24` counts the uses.
* **Driver**: a popped group with weight > 0 is colored (`0x237a7`
  interference set, `0x245c3` choice, `0x24877` commit). A group with
  weight <= 0 goes to `0x24bb0`: the first time it is re-queued behind
  everything (flag `+5 & 0x40`, priority shown as -3072 when popped again);
  the second time it is split (`0x3ff0f` for flag `+6 & 1`, else `0x50e1f`)
  and the new pieces get priorities from a re-run of `0x22463` and are merged
  into the list (`0x2d5c5..0x2d62b`, `0x3f9af`). A weight can turn
  positive between the two pops (oldmain's menu-loop 1: -6, then +6 and EDI).
* **Priority** of a piece is the ordinary block sum; constants have no
  reference count, so it is minus the factors of the blocks it is carried
  through (oldmain's 90-use zero piece: -344).

So which constant gets which register is decided by the order in which the
pieces are popped and the registers left free by everything colored before
them: forcing one temporary of oldmain's menu-loop Draw (k=113) to EBX
moves the cached 1 to ESI and 0 to EDI and changes the 0x7801 caching
1500 bytes later. Loop depth enters every weight and priority:
`HOMM3_VC6_DEPTH_SET` (state-oracle.md) rewrites a block's `+0x6e`; in
oldmain the `goto runGame`/`goto gameOver` cycle puts the runGame head and
the game-over arm at depth 3 (the inlined `DoCampaignWindow` loop at 4)
and the MainLoop part at 2. Depth is the word at block `+0x6e`, set
from the loop tree by `0x434aa` (recursive, children `+4`, siblings `+0`)
through `0x434e1` (every block whose innermost loop `+0x68` is the node).

Lane OM10 (2026-12-11): the tree is rebuilt from the CFG alone at every
`rebuildFlowGraph` (`0x4256c` -> `0xb20b` -> `0xace7`); front-end loop
statements reach it only through the blocks and edges they leave. `0xa5ed`
numbers the blocks in list order (`+0x6c`), `0xa756` gives each block the
set of blocks that can reach it (`+0x64`), `0xaeb3` skips the loop pass
unless some block has a predecessor numbered at or after it, and
`findNaturalLoops` (`0xa811`) walks the blocks in list order:

* A predecessor `P` numbered after `H` that `H` reaches (`P+0x64`) but does
  not dominate (`P+0x60`) makes an **irreducible** node: header `H`, latch
  the highest-numbered such `P`, flag `+0x24 |= 1` (also set on every
  ancestor), and its body is the *list range* `H..latch` (`0xab13`),
  whatever the edges inside it.
* Otherwise a dominated back edge makes a **natural** node: latch the
  highest-numbered predecessor of `H`, body the reverse walk from that latch
  through predecessors (`0x43198`), stopped by blocks already marked and by
  `H`'s list predecessor (the preheader).
* A node nests under the loop that holds its header at the time (`H+0x68`);
  later (inner) nodes overwrite `+0x68`. `0x434e1` then gives depth only to
  blocks in the list range `header..latch` whose `+0x68` is the node.

So `while` against `do/while` (same CFG once the first test folds), or a
label against a loop statement with the same edges, cannot change a depth;
only a different CFG or block order at the last rebuild can (DoNewGame's
loop as `do/while`: same tree, same bytes). In oldmain the outer `while` is
flagged (an ancestor), the menu loop is natural (header the `mainMenu`
block, latch the credits arm), and the runGame/gameOver cycle is two
irreducible nodes: header the `if (gbGameOver)` test (range to the
`unused = 1` after MainLoop, depth 2) and inside it header the gameOver arm
(range to `goto gameOver`, depth 3), because the layout already puts the
runGame head after the gameOver arm's last `goto runGame`.

Depth-only oracle at 96.84 (`HOMM3_VC6_DEPTH_ADD`, greedy over 22 regions):
DoNewGame's preheader blocks +1 alone 99.18; with DoNewGame's loop -1 99.54;
with the restart arm +1 as well 99.72. What remains there is the menu
loop's zero (retail `xor edi, edi` inside the backdrop Draw, EDI to the
`gbInSetupDialog` store; ours immediates) and two 1s in the restart and
runGame parts (retail immediates, ours EBX). No loop tree that the rules
above can build from oldmain's CFG gives that depth pattern (a preheader
deeper than its loop), so it describes weights, not a source structure.

Lane OM5 (2026-12-11): the pieces are not fixed before coloring. One
priority change of a value colored earlier (oldmain's DoLoadGame Draw
temporary, handle a4, 192 -> 191) gives a different piece set for the
zero, the 1 and -1 later in the list (the tail's -1 becomes one 74-block
piece in EBX, the zero a 53-block piece in EDI), because a deferred piece
is re-split around the registers already taken. A run of equal-priority
temporaries ordered only by their tie keys can therefore decide constant
caching thousands of bytes away. Before chasing such a residue, check
the control structure against the /Od build's jump targets
(`homm3 odbuild disasm` both sides): oldmain's `continue` in the menu
switch reached the loop test where SoD, Dreamcast and retail jump past it
to a label at the top of the body. In the optimized body only the jump
targets differ, which the scored instruction diff masks.

Lane OM8 (2026-12-11), read with the passive traces `HOMM3_VC6_WEIGHT_TRACE`,
`HOMM3_VC6_PIECE_TRACE` and the `first=`/`last=` fields of `pop` rows
(state-oracle.md):

* **A piece is a live-range record, not an interval cut once.** Every
  distinct constant starts as one record (its pseudo's, `cpseudo keep
  key=`) that is live in every block from its first to its last use; in
  oldmain the zero's record has no excluded block when it is first split.
  The cutting happens inside the coloring loop, Chow-Hennessy style:
  `0x3efe8` (called from `0x3e9b2`, the driver's split path) splits each
  record of a batch (one bit per record, `+0x10`) into the connected
  components of the blocks whose bit is set in `+0x24` (live in) or
  `+0x28` (live out), following predecessor (`+0x08`) and successor
  (`+0x0c`) lists; a block whose bit is set in `+0x34` starts a new
  component for its live-out part. The masks come from the bit-vector
  dataflow just before it (`0x3ee40..0x3efcc`, iterated to a fixpoint, gen
  `+0x30`, kill `+0x34`), and the blocks with the bit in `+0x34` are those
  where the registers the record could use are already taken. Each component
  but the first gets a new record from `getLiveRangeRecord` (`0x3f15e`).
  oldmain runs `0x3efe8` 38 times, interleaved with the `color` rows.
* **The interval** `[+0x28, +0x30]` that `0x3ff0f` walks is written by the
  priority pass itself: at `0x22518` every record in the block's live list
  gets `+0x30 = block` and, the first time, `+0x28 = block` (`0x8e713`).
  Consecutive blocks share one live list only when the previous block (in
  list order) is a predecessor (`0x23669`) and its live-out set equals this
  block's live-in set (`0x23bd`).
* **Weight terms, exactly** (`wt` rows): a use adds its saving times the
  block multiplier `1 << depth` (`0x229b5`, `0x22c1e`; the multiplier is 1
  unless `0xac0b0` is set, as it is for the game); a load subtracts its cost
  times the multiplier (`0x226cc`, `0x2285b`). In oldmain every saving is 0
  or 1 and every load costs 1: `push 0` and a compare against zero save 0,
  a dword store of the constant to memory saves 1. So a piece whose uses are
  all arguments weighs minus its loads and is never colored: the menu loop's
  `[b49..b49]` zero (the backdrop Draw's four zeros and SetPointer's two) is
  `-1 x 4`.
* **No pressure cut before coloring.** The over/equal paths of `0x2e339`
  (`0x8e4f9`, `0x8e511`; `HOMM3_VC6_CUT_TRACE`) are never reached in
  oldmain. What separates the menu loop's zero into `[b47..b48]`, `[b49]`
  and `[b52..b76]` is the backdrop Draw's six live temporaries: with
  literal width and height (diagnostic only) the zero is one `[b47..b89]`
  piece of 26 uses and weight 4. Retail's EDI zero runs from inside that
  Draw (`+0x4d5`) to `gbInSetupDialog = 0` (`+0x812`), one load.
* **Def markers cut a constant piece** (lane OM11, `HOMM3_VC6_DEF_TRACE`,
  `HOMM3_VC6_MK1B_TRACE`). The `kill` bit (`+0x34`) of a block is set by
  the mask scan `0x3eb6e` at the first def of the record that precedes a
  use (then the uses after it are not upward exposed, `w30=0`) or at an
  opcode-0x1b tuple whose set names the record. Those tuples are def
  markers built by `0x3e86c`: the piece split `0x3ff0f` puts one at the
  head of each successor of a block that loads the piece (opcode `0x163`),
  and the commit path (`0x2414d`, `0x3fcbf..0x3fe74` through `0x3ffc4`)
  inserts runs of them when a value is colored. In oldmain the six live
  temporaries of the menu loop's backdrop Draw make that block a kill
  block, and at the split after the last of them (`k=78`) the zero is one
  component from inside that block to the runGame part (`[b49..b284]`,
  weight 120): retail's shape, the load after the temporaries. It is never
  popped as such: its interval runs through the menu switch into the
  DoLoadGame arm (`b141..b148`, which has an upward-exposed zero and no
  kill yet), so its priority is far below the pieces colored next. The
  coloring of DoLoadGame's last Draw temporary (`k=114`, EBX only) inserts
  markers that cut it, including two at the head of `b50` (the
  `colorCyclingOn` arm) and one on the other edge, so the Draw's six zeros
  fall into a `[b49]` piece of weight -4 and the rest into `[b52..]`.
  With DoLoadGame's temporaries forced ahead (all six at +72) the component
  forms as `[b49..b148]` (weight 4) and is cut the same way later, by the
  markers the 1's `[b50..b141]` piece (EBX, `k=186`) leaves in `b50`. So
  retail's EDI zero needs the component colored before both, which a
  priority that low cannot be unless it stops at the switch (retail keeps
  it to `gbInSetupDialog = 0`, `+0x812`): the DoLoadGame arm's entry must
  already be a kill block when it forms.
  Correction (lane FX1, 2026-12-12): the arm named here is the **restart**
  arm. Blocks `141..148` carry kb.cpp's `SetPointer(ADV_WAIT_POINTER, ...)`,
  the expanded `ShowProgressBar` and `IncProgressBar` lines (depth 1), and
  `k=112..117` are the six temporaries of `ShowProgressBar`'s `loadBar`
  Draw in block 143 (factor 26). DoLoadGame's first block is 116
  (`k=49..54`, handle `a4` among them) and DoNewGame's 92 (`k=57..62`).
  At the split after `k=78` the zero's component leaves the switch through
  the three successors that are not kill blocks: the high-score arm (138,
  whose Draw is fully expanded and needs only EAX/ECX/EDX), the restart
  arm's entry (141) and the common tail (201). All three must be closed,
  or the switch block itself, for the component to end at
  `gbInSetupDialog = 0`. Retail's tail zero is loaded after the first
  `Dispose` call, inside block 201, where ours loads it at the block's
  head, so retail's tail piece also starts at a kill point inside a block.
* **Regions: how an uncolorable record is cut** (lane FX2, 2026-12-12,
  `HOMM3_VC6_REGION_TRACE`). The commit `0x24877` removes the chosen
  register from every interfering group's candidate set (`+0x20`); a group
  whose set becomes empty is collected. A constant pseudo that had to
  survive calls (`+5 & 0x80`) first loses that flag in `0x40279`, which
  puts loads ahead of its uses so that it can live in a scratch register
  between calls. The collected records then go to `0x3fa53` with the
  class's registers: with fewer than three records, or a function of fewer
  than 100 blocks (`0x9e88c`), each record is handled alone (`0x4032d`);
  otherwise the blocks in which any of them is live are walked in list
  order and grouped. A block whose registers are all busy (`+0x4c`: the
  registers of colored values, EAX/ECX/EDX in a block with a call, ESI/EDI
  around an inline `strcpy`) stands alone and gets a def marker at its head
  and its end. Any other block joins the region of its first predecessor,
  else its first successor, that already has one and whose accumulated
  busy set still leaves the block a free register (`0x3fba9..0x3fc22`;
  the region's set is the union of its blocks' busy sets, `0x18ce`); else
  it starts a region. Markers (opcode 0x1b, `0x3ffc4`) then go on every
  edge between regions (`0x3fcf0..0x3fe74`): at the head of a block none
  of whose predecessors is in its region, at the end of a predecessor in
  another region, and the same for successors. A marker kills exactly the
  records it names, so one region event cuts all its records on the same
  boundaries. In oldmain the events are k=18, 23, 24, 51, 59, 114, 162,
  177, 181, 182 and 186; the b49 Draw's last temporary (k=78) is not one
  (fewer than three records were still whole there). At k=59 the menu
  loop, the restart arm's entry and the whole tail are one region; at
  k=114 the tail (`b202..`) is its own. By that rule a region closes
  behind the menu switch for all its successors only once EBX is busy
  somewhere in it (the `strcpy` blocks make ESI/EDI busy, the calls
  EAX/ECX/EDX), or when the switch blocks themselves are in no region;
  the common tail alone also falls to another region when its first
  predecessor with a region is not a switch block (its predecessor list
  is in edge-creation order: range test, jump table, the load arm, the
  restart arm, DoNewGame's return, the quit arm).
* **Where a cached constant is loaded, and byte uses** (lane FX2). A piece
  that is live into its first block from outside gets its load on the
  entering edges (at the end of a predecessor with one successor, in a new
  edge block, or merged at the block's head when every edge needs it); a
  piece that begins inside a block, behind a kill, gets it immediately
  before its first use (`0x3f6c9..0x3f74c`, operand flag `+0x11 & 0x40`).
  Byte-sized uses (`mov cl, 1`, `mov byte ptr [m], 1`) are counted in a
  block's references but are not uses of a piece: they take the register's
  low byte only when the load stands in the same block (the DoNewGame
  prologue's `al` stores after `xor eax, eax`). So retail's `mov cl, bl`
  and `mov byte ptr [ecx + 0x20bb1], bl` in the tutorial arm prove the 1
  was loaded inside that block (its piece is `[b106..b110]`, not the whole
  DoNewGame loop: forcing the loop-wide 1 piece ahead of the -1 piece with
  `HOMM3_VC6_POP_FIRST` loads EBX in the preheader and leaves both byte
  uses immediates, 97.20), `mov byte ptr [giSetupGameType], cl` that
  DoLoadGame's 1 was in ECX in its first block, and retail's `xor edi,
  edi` after the common tail's first Dispose that the tail zero begins
  inside that block (the block's head is killed for the zero).
* **Retail closes the menu switch** (lane FX2, forcing only). With the two
  switch blocks (`switch (command)`: the range test and the jump table,
  numbers 82 and 83) made kill blocks for every piece split
  (`HOMM3_VC6_KILL_FORCE=82,83`) the whole menu loop is retail's bytes from
  our IL: `xor edi, edi` inside the backdrop Draw, EDI to the
  gbInSetupDialog store, EBX 1 loaded in the colorCyclingOn arm and on the
  other edge (97.73). Closing the common tail's head as well from the
  third region event on (`82,83,193@24-999`) gives the startup, the menu
  loop and all of DoNewGame exact, the tutorial's `[b106..b110]` 1 piece
  in EBX included, and the tail's -1 in EBX (98.63, 134 differing rows of
  1882); what is left is DoLoadGame (the 1/10 order, 6/0x68/-1 in its
  loop) and where the tail's zero pieces are cut (retail: one from inside
  the common tail through the gbGameOver test and the runGame part, one
  for the game-over arm, both EDI). The block factor has no effect in that
  state. DoLoadGame's prologue is one decision: its 1 piece forced to ECX
  (`HOMM3_VC6_REG_FORCE=119:2`) gives retail's prologue, the
  `giSetupGameType` byte store from `cl` included, alone (97.06) and on
  top of the forced cut (98.85, 120 rows left). So for these parts our IL is retail's and only the cut differs:
  retail's zero, 1 and -1 records end at the switch, ours run through it
  into the high-score arm, the restart arm's entry and the tail.
  The cut holds on the second target: our SoD form (Complete's two edits
  reverted; switch blocks 81 and 82, tail head 188) against SoD 3.1's
  oldmain goes from 452 differing masked lines to 282 with the switch
  closed and 208 with the tail head too, the menu loop and DoNewGame equal
  there as well.
  With lane FX3's priority lever (DoNewGame's first-Draw temporaries ahead
  of DoLoadGame's, `HOMM3_VC6_PRIO_ADD=97:1,98:1,99:1`, 99.06: DoLoadGame's
  prologue and the whole tail exact) the cut can be much narrower. The
  switch closed only for the splits made while the menu Draw's last
  temporaries are colored (`82@76-78,83@76-78`) adds the menu loop and the
  restart arm's `push 1`s: 99.34, 111 rows, only the two inner loops left
  (DoNewGame's -1 piece `[b93..b111]` in EBX where retail has the 1's
  `[b106..b110]`; DoLoadGame's -1 ahead of 6 and 0x68). DoNewGame's own
  jump-table block closed as well (`...,90`) makes its loop and tutorial
  arm exact: 99.68, 98 rows, with DoLoadGame's prologue 1/10 tie, 0x68
  against -1 in its loop (three pieces of weight 4 and priority -72 for
  two registers) and one address operand order left. Under the lever the
  zero's record at k=65..78 is `[b47..b148]`: the tail is already its own,
  and what holds the record through the two `strcpy` blocks (costing it
  ESI and EDI) and the switch are only the zero uses behind the switch,
  in the high-score arm's Draw and the restart arm's entry; the restart
  arm's Draw then takes EBX (k=114) and the region event leaves the
  colorCyclingOn block a region of its own, which cuts the Draw's zeros
  off. The rest is ties: both prologues' 1/10 pieces forced
  (`HOMM3_VC6_REG_FORCE=118:2,125:2`) 99.86; DoLoadGame's loop exit closed
  too (block 127) and its 6 and 0x68 pieces popped ahead of the -1 piece
  (`HOMM3_VC6_POP_FIRST=179:6:109:124,180:68:109:124`) 99.99: every
  register is retail's and two instructions differ, the order of the two
  loads in DoLoadGame's preheader (`mov edi, 0x68` first in retail) and
  one `[eax + ebx]` operand order in the restart arm's copy loop, both of
  which follow record keys, hence the split history. DoNewGame's
  jump-table block has to be closed from the first region events on
  (closed only from k=60 the tutorial piece does not form). So what
  retail's bytes ask of C2 is: the jump-table blocks as boundaries for the
  constant records (the menu switch and DoNewGame's), DoNewGame's Draw
  temporaries colored before DoLoadGame's, and equal-priority ties; no
  instruction of ours is missing or extra under that forcing. One value
  fewer in DoLoadGame's first block or one more in DoNewGame's
  (`HOMM3_VC6_FACTOR_ADD=108:-1`, `84:1`) is the only single block-factor
  step among blocks 44..120 that moves the score (98.90, 98.84; `49:1`
  97.01), and it does not close the switch.
* **The two orderings left at 99.99, traced** (lane FX2, 2026-12-12).
  *The two loads in DoLoadGame's preheader* (`HOMM3_VC6_LOAD_TRACE`,
  `HOMM3_VC6_TUPLE_DUMP`): the split that makes two pieces which start in
  the same block puts their loads in front of the block's last tuple one
  after the other (`0x21190`), in ascending order of the new records'
  keys, and it hands the higher recycled key to the record it takes first
  (the lower parent key). So the order of two constants' loads turns
  round with every split both records go through. The 6 and 0x68 records
  start as keys 0x2d < 0x2e; after the splits at k=18 and k=23 they are
  0x48 > 0x47, then 0x32 < 0x35. Unforced, the third split (k=51,
  DoLoadGame's first block full) makes the loop pieces 0xd9 > 0xd7 and
  the loads stand `0x68, 6`: retail's order. Under FX3's lever DoNewGame's
  block fills first (k=48) and splits both once more, so the loop pieces
  come from the fourth split as 0x27 < 0x28 and stand `6, 0x68`; the
  99.99 recipe's early kill made them at the second, same result. Retail's
  `mov edi, 0x68` first therefore says: an even number of splits common
  to the 6 and the 0x68 record before the one that makes DoLoadGame's
  loop pieces. With DoNewGame's Draw first (which the prologue and the
  tail want) its event must not split both, or one more must. This is
  split history, not something a spelling sets directly.
  *`[eax + ebx]` in the restart arm's copy loop* (`HOMM3_VC6_RANK_TRACE`):
  the address is the sum `pointer + (src - dst)` of two expression
  temporaries; the operand sort puts the larger rank first and the
  address builder (`0x29380..`, sites `0x29d63`/`0x29ece`/`0x2a24d`)
  takes the first as base. For an expression temporary the rank is its
  key's low ten bits (`0x10000 | (key << 6 & 0xffff)`). Ours: the first
  loop's pointer has key 0xc01, the difference 0xc0a, the other four
  loops' pointers 0xc34..0xc91, so only the first loop wraps below the
  difference and gets `[ebx + eax]`. Retail (and SoD 3.1) have the pointer
  first in all five, which needs the first pointer's key in
  0xbf7..0xbff: the running key count at that point is 2..9 lower than
  ours in both versions (ours 0xc01 in Complete's form, 0xc00 in SoD's at
  the right inline state; a uniform shift of 2..10 flips this one sort and
  no other operand sort of oldmain). The count is the symbol-record
  high-water rounded up to 32 (ours 0x765 -> 0x780; a lost inline
  expansion moves it a whole 32) plus the expressions value-numbered
  before the site. Measured steps at a fixed inline state
  (`HOMM3_VC6_CB_SET=*root*=2984`): a call result stored to a global
  (`medFont = GetFont(...)`) is 1 and so is Complete's intro block; a call
  statement without a store, a string literal argument, `== NULL` or
  `== 0` for `!x`, a brace pair and a loop index declared ahead of its
  `for` are 0. So this ordering is a direct IL statement: oldmain and the
  bodies expanded ahead of the restart arm's copy loop value-number two to
  nine expressions more in our source than in the original; which ones is
  open.
* **SoD's optimized builds share the residue** (lane OM11). The SoD 3.0,
  3.1 and 3.2 executables (`versions/sod-3.*-unwrapped`; oldmain at file
  offset `0xeee90` in 3.1) are optimized VC6 builds with the same menu-loop
  `xor edi, edi` inside the backdrop Draw. Masking numbers, SoD 3.1's
  oldmain equals Complete's except Complete's intro `ShowBorderedMovie`
  (five instructions), the `openCampaignVideo` origin (`push 0x172`) and,
  from the restart arm on, 0 and 0x7801 in ESI/EDI the other way round.
  Our source with those two Complete edits reverted differs from SoD 3.1
  where ours differs from Complete (menu zero, 1s, prologues), so the cause
  is in source both versions share, or in TU state, not in how Complete's
  edits are spelled.
* **Equal-priority pieces.** Constant pieces have tie key 0, so neither
  priority nor tie key orders two pieces of equal priority. DoLoadGame's
  prologue 1 and 10 pieces are both 104 and go 1 (record key `0x40`,
  k=119) before 10 (`0x3d`, k=120), while the two zero pieces of priority
  120 go `0xdc` (k=103) before `0x105` (k=104): the record key alone does
  not decide either; the order is the list position each split record was
  inserted at (`0x2d5c5..0x2d62b`), i.e. the split history.
* **Tail merging runs after coloring** (`merge` rows follow every `color`
  and `rotate` row): retail's two unmerged `gbGameOver = 0;
  g_runStartEventsOnEntry = 1; goto runGame` tails (+0x1735, +0x1860) are a
  consequence of its register state, as OM4 stated, not an IL difference.
* **A second target checks a lever** (lane FX3, 2026-12-12). Optimized SoD
  3.1 is oldmain's source without Complete's two additions (the intro
  `ShowBorderedMovie`, `openCampaignVideo`'s origin 370 -> 0), so a knob that
  stands for the real cause must move our source in SoD's form towards SoD
  3.1 as it moves Complete's form towards Complete. Handles and block
  numbers shift between the two forms (take them from each form's own
  `color-trace`), and the forms must first agree on inline sites: real C2
  gives retail's sites for a root cost of 2977..2991 in both
  (`HOMM3_VC6_CB_SET=*root*=N`), ours being 2984 in Complete's form and
  2972 in SoD's, so SoD's form needs +5..+7 (three brace pairs, a
  diagnostic). There `HOMM3_VC6_PRIO_ADD=97:1,98:1,99:1` (DoNewGame's
  first-Draw width, height and `this` temporaries ahead of DoLoadGame's
  equal-priority ones, which the tie key otherwise puts first) leaves the
  same 44 register-masked hunks against either target (Complete 99.06; SoD
  395 -> 203 differing lines), and each form's tail takes its own
  version's ESI/EDI for 0 and 0x7801: that swap, the one register
  difference between the two retail builds, follows from the origin's
  zero (ours shows it too with the origin alone at 370). One or two of the
  three temporaries do nothing; the EAX/EDX temporaries of that Draw must
  stay behind (with them 98.84, the DoLoadGame 1/10 order lost again). The
  root-cost window is a measure of its own: the body the two versions
  share costs 5..7 more than ours in spellings `/Od` cannot show.

* **What the residue was: an explicit `default:` and a storage class**
  (lane FS, 2026-12-12; oldmain 96.84 -> 100). Two source facts that
  neither `/Od` nor the instruction diff shows give every decision above
  without forcing:
  * *A `default:` label on a jump-table switch.* `switch (command)` ended
    in `case SAVE_GAME_ID: default: break;`. The `/Od` body is the same
    with or without it (the range test and the table's hole go to the
    statement after the switch either way), and so is every optimized
    instruction; but with the explicit default block the cached constants'
    records stay live through the switch into its arms and the tail, and
    without it they end at the switch. That one label was the menu loop's
    immediates, DoNewGame's and DoLoadGame's prologue order, the Draw
    temporaries' order and the tail's registers: 96.84 -> 99.99 in
    Complete's form, 395 -> 1 differing masked lines of the SoD form
    against optimized SoD 3.1. A `case` label with `break` and no default
    is byte-flat. Before chasing a constant-caching or equal-priority
    residue through a function with a switch, drop or add its `default:`.
  * *Static against external.* The operand sort of the copy loop's
    `pointer + (src - dst)` wanted 3..10 fewer expression keys ahead of
    it. Measured: the backdrop pointer `g_gameSelectBack` costs 8 keys
    more ahead of the loop as a file static than as an external
    definition, `mainBack` made static 8 more again, the int
    `g_runStartEventsOnEntry` none either way (why a static pointer's
    uses number apart was not read out of C2). With the backdrop an
    external definition the pointer's key is 0xbfa and the address
    `[eax + ebx]`. So a storage class can decide an
    operand order far from any use of the object; the key count
    (`HOMM3_VC6_RANK_TRACE`, `HOMM3_VC6_SYM_TRACE`) measures it directly.
  Both were found working forward from the second target: the SoD form
  (Complete's two additions reverted, root cost forced into SoD 3.1's
  window) had to move towards optimized SoD 3.1 with every edit that moved
  Complete's form towards Complete, and both do, to equal instruction
  lists.

#### Static storage class can prevent propagation (2026-09-07)

The two end-pointer loads above diverge during propagation, before register
assignment. At the 96.6403 checkpoint, both `vector::end()` expansions create
kind-4 result temporaries through `0x19d6e`. The global optimization driver
`0x13615` removes the cache temporary's executable uses but retains the
registry temporary. Its operand substitution routine `0x70c7` explains why:
`0x7365` tests the replacement symbol's kind, and `0x74d8` rejects a kind-7
replacement unless the original symbol is also kind 7. A kind-4 local cannot
be replaced by that kind-7 storage operand. Kind-8 storage passes this check.
This is a specific restriction, not a general failure to propagate locals.

In the active TU, an external inline accessor gives its local static kind-7
storage; an ordinary accessor gives kind 8. A `static inline` accessor also
retains kind 8. The earlier registry accessor was external inline, while the
cache accessor was ordinary. Reversing those declarations changes which
end-pointer result survives to global assignment. Returning the mapped index
by value then restores the subsequent scratch allocation. With the record
selected before the string copy, these ordinary C++ changes raise
`setImageName` from 96.6403 to 99.2095. Its 791-byte body retains all 27 calls
and EH states `0,-1,1,-1`; only the counter's zeroing instruction remains
before the reads instead of at the loop entry. Guard-byte separation proves
the shared accessor boundary; it did not prove the old `inline` declaration.

Observe each temporary's lifetime, not just its first allocated handle.
The registry's final ID `0x105` reused the same 84-byte slot six times during
inlining. Allocation hooks at `0x1e2b` and `0x1e47`, the result hook at
`0x19d6e`, and the phase driver observations establish the final use. A freed
record's old preference/definition fields are not live allocation evidence.

All hooks are passive. The substitution trace reproduces its complete
421,023-byte object outside the COFF timestamp. The final storage-class
trace reproduces its 421,000-byte object and confirms kind 8 for the registry
field and kind 7 for the cache field. Its normal-profile function, including
padding, hashes to
`7ef1c6dff4104f771e25d4074a6d94c6ec030c232f2ac0013428e6075ddc74ba`.
Artifacts are under
`build/least-matched/object-image-20260907/{local-allocation-trace,temporary-phase-trace,substitution-trace,storage-class-trace}/`;
source controls and the banked object are alongside them. No modified
compiler decision supplies the matching score.

The corrected storage classes do not remove the counter-lifetime effect.
The corresponding loop-local control scores 92.5020 and reproduces its
421,121-byte `/Z7` object outside the timestamp. Both traces process `cell`
first (priority 206, ESI), followed by the byte index and bit mask (160 each),
then `maskFile` (84). Only the early initializer excludes ESI from the file's
candidate set. With the late initializer, its ESI/EDI costs both remain zero;
the fixed tie-break chooses ESI. That changes the subsequent assignments:
`oldCount` moves from EBX to EDI and `this` from ESI to EBX. The earlier
reference-returning lookup's late-counter trace chose different downstream
registers, so its exact assignments should not be carried across the accessor
correction. Reusing a spent source index and spelling the loader joins with
explicit jumps reproduce the current late-counter function byte for byte.
Its 800 bytes including padding hash to
`6455c63fd9654a29164f437b046f79695dbbfe16fac31218d43edc97f897499d`;
the paired traces are in `storage-class-trace/{debug,late-counter-debug}/`.

#### Which AND operand a HasBuilding chain overwrites (2026-11-28)

An else-if chain of `town::HasBuilding(id, false)` tests keeps the 64-bit
built mask in two registers and ANDs each test's `bitNumber[id]` with it.
VC6 emits one of three forms per test:

| form | code | destination |
|---|---|---|
| A | load both bit halves, `and` each with a mask register | the bit |
| B | copy each mask half, `and` the copies with the bit | a copy of the mask |
| D | `and` the mask registers with the bit in place | the mask (its last use) |

Retail's hall chains are B, B, D in `TBottomViewTown::TBottomViewTown`
(0x4521f0), B, D in `townManager::SetupCastle` (0x461190, whose third test
reads the other mask) and B, B, A in `townManager::Main` (0x5d3240); the
castle chains beside them are A (B, A, A in TBottomViewTown). Our compile gives A, A, A for those hall chains and
B for the first one or two castle tests. `game::SetupDynamicStuff`
(0x51bd50) has the same two chains and both sides emit A throughout, so the
form follows context, not the helper.

Measured in TBottomViewTown by replacing only the three hall ids (the fort
chain 7, 8, 9 and the silo test 15 follow later in the function); forms are
hall chain | fort chain:

| hall ids | forms | note |
|---|---|---|
| 11, 12, 13 (source) | AAA \| BBA | ours |
| 7, 8, 9 | BBD \| BBD | retail's hall form; ids repeat in the fort chain |
| x, 20, 21 for x = 0..6, 10..15 | AAA | |
| x, 20, 21 for x = 7, 8, 9 | BAA | only the id the fort chain repeats |
| 13, 12, 11 | ABD \| BBA | a test after a larger id takes the mask |
| 12, 11, 13 | ABA \| BBA | |
| 22, 20, 21 | ABD | |
| 11, 15, 13 | AAD \| BBA | |
| 15, 12, 13 and 16, 12, 13 | ABD \| BAA | retail's fort form |
| 14, 12, 13 | ABD \| BBA | |

So a test takes the mask as destination when its bit is tested again by a
neighbouring chain, or when an earlier test of the chain used a larger id.
A second chain over the hall ids 11, 12, 13 gives, by where it stands:

| second chain | forms (second chain shown in brackets) |
|---|---|
| live, before the hall chain | [BBA] BBA \| BAA |
| unused result (no code left), before the hall chain, after it, or after the name string | BBA \| BAA |
| live, after the fort chain | AAA \| BBA [AAA] |

The unused-result rows are the closest reproduction of retail's BBD | BAA
so far (they also move the constructor's inline budget, so their scores
are not comparable). A separate earlier `if` on bit 15 or 16 does not do it
(hall AAD, fort AAA), nor do later separate tests of the hall bits, nor a
function compiled earlier in the unit. Retail's hall form therefore looks
like its hall tests being present twice in the function's IL before the
fort chain, which no evidenced source supplies yet. Without effect: int `0` for the flag argument, unbraced arms
(Dreamcast's form), the HasBuilding body variants listed beside the helper
in `include/Game/town.h`, and the first-function phase flag (83.38% for
SetupCastle).

**Resolved (2026-12-11, lane FA): the array bound of the `bitNumber`
declaration.** The form is the operand-rank sort of section 6n applied to
the 64-bit AND: `rankAndSortOperands` (`0xcee1`) puts the larger rank first,
and the first operand is the AND's destination. After CSE both operands
cost 1, so the 16-bit hash decides: the cached mask is an expression symbol
(category 3, `(key << 6) & 0xffff`), the bit a field symbol of the external
(category 7, `key << 5`). The bit's key is where the two declarations part:

* `extern __int64 bitNumber[];` gives the external no extent.
  `foldAddressOffset` (`0xc6fd`) then makes `&bitNumber[11]` an address
  field symbol of size 0, `propagateDereference` (`0x41ed0`) cannot fold the
  load through it, and the element's value symbol is only created by the
  later substitution pass (`0x7007`), from a fresh arena (key `0x463`, hash
  `0x8c60`, above the mask's `0x2dc0`): the bit is the destination (form A).
  `findOrCreateFieldSymbol` (`0x37fc`) grows the root's extent with every
  such symbol, so a later test of a lower element (the fort ids after the
  hall ids) finds an extent, is folded at once and takes a key from the
  first kind-7 arena (`0x3c`, hash `0x780`, below the mask): form B. That
  is the whole table above ("a test after a larger id takes the mask").
* `extern __int64 bitNumber[64];` gives every element an extent. All are
  folded in the first expression pass, in source order: the hall bits take
  the first arena's keys (below the mask: B, B, D), the fort chain's first
  bit its last slot and the other two the next arena (B, A, A). That is
  retail, byte for byte, in `TBottomViewTown::TBottomViewTown` (98.76 ->
  100) and in `townManager::Main`'s hall chain; `TTradeResourceWindow::
  Update` (99.78 -> 100) moves with it.

Four exact functions fell by one operand order each under the bound
(`AI_enter_town`, `game::ConvertObject`, `consider_hiring`,
`game::SetupDynamicStuff`). Each had been fitted to the unsized state and
each is exact again once its body, and the bodies C2 expands into it, are
the /Od SoD 3.1 ones (`homm3 odbuild diff`): a value-numbered expression
more or fewer (one loop index against two in `total_artifact_value`)
changes an expression key by one and with it a rank. So before reading an
operand-order residue as compiler state, make the function and its inlined
callees /Od-equal.

The trace: `HOMM3_VC6_RANK_TRACE=1` in the inline-trace shim logs, for the
selected root, every operand sort (`rank`: opcode, each operand's kind,
rank, symbol category:key, definition), every field symbol found or made
(`field` / `fieldnew`: key, type, offset, size, caller), every expression
value symbol (`value` / `valuenew`: key, opcode, operands) and the phase
checkpoints. All hooks are passive (the replay's object equals the plain
one).

**A dereference's hash follows its base's symbol number (2026-12-12, lane
FY3).** For a kind-6 operand (a load through a base) the low 16 bits are
`7 + (hash(base) << 8)`: a category-3 base (an expression symbol, hash
`key << 6`) contributes its key's low two bits at bits 14..15, a
category-4 base (a declared local, a temporary or an inlined callee's
`this`, hash `key << 5`) its key's low three bits at bits 13..15. Category-4
keys run through the function's declared locals and temporaries in
declaration order first (whole body, 4 upwards after `this` and the
parameters) and the inliner's symbols after them, so one declared local
more or fewer moves every inlined handle's key by one. The map editor's
`TGameMap::_TImpl::_readHeroSettings` (h3maped 0x426a65) adds its loaded
array data (base: the inlined `get()`'s handle address) to a
strength-reduced offset (category 3, key 0x1a6, hash 0x6980). With a bool
per flag (four of them) the handle was symbol 0x14 (hash 0x8007, data
first, 91.44); with the one bool every flag is read into it is 0x11 (hash
0x2007, offset first, exact). Read the `rank` line's `base{... s=4:KEY}`
before counting value-numbered expressions: the base's key is usually the
nearer of the two.

#### Portrait address in the scenario window

In `TSingleSelectionWindow::TSingleSelectionWindow` (0x579960) the
single differing byte at +0x2ae0 encodes the order of the two terms in
`akHeroTraits[i].m_small_portrait_name`. To reproduce the comparison at
`d5bf458d1`, trace this root with `HOMM3_VC6_RANK_TRACE=1`, then replace
its twenty `GameText->GetText(index)` calls with `(*GameText)[index]` and
trace it again. The Chinese executable calls the subscript at all twenty
sites. Both traces start with root cost 9261 and contain 2,541 `expr`
records. The extra forwarding calls move the first expression key from
0x1420 to 0x1440, one 32-record allocation later.

| Operand | Direct key | Direct rank | Subscript key | Subscript rank |
|---|---:|---:|---:|---:|
| `gpGame` | 0x29 | 0x10520 | 0x29 | 0x10520 |
| Player stride times `i` | 0x1bdf | 0x1f7c0 | 0x1bff | 0x1ffc0 |
| `akHeroTraits` | 0x96a | 0x12d41 | 0x96a | 0x12d41 |
| Portrait stride times `i` | 0x1cad | 0x12b40 | 0x1ccd | 0x13340 |

The player stride still wins the sort at `rank n=2027`. Its subscript
key is one short of wrapping the low ten bits to zero. At `rank n=2646`
the portrait stride crosses the rank of `akHeroTraits`. The final ordering
at `n=2649` changes the address byte from `3a` (EDX first) to `17`
(EDI first). With the field keys fixed, the nearest lower portrait
expression key that restores EDX first is 0x1cb5. A candidate that
changes the keys in both loops must preserve the player ordering too.

#### Destructive operands can constrain wide getter results (2026-10-05)

The mage-guild handler (`0x005ce370`, 96.8650%) distinguishes operand
selection from register preference. Its nested `get_building_mask` result
splits into two kind-4 locals. The local binding walk at `0x323c8` already
receives them in EDI/EDX; the nearby EAX/EDX expression pair belongs to the
preceding division, not the getter's return ABI.

Global assignment and operand-rewrite hooks at `0x24754` and `0x32526`
identify these live ranges. The mask-low group permits EDX/EDI, with costs
400/0, so chooses EDI. Mask-high permits only EDX. The column's earlier
assignment also chooses EDX, with cost -1. The linked candidate nodes contain
`{base, next, bits}`; all three relevant sets occupy one base-zero node.

A passive hook at `0x248c2`, the call to set removal `0x19ff`, attributes
those exclusions. The low AND-result group removes EAX from both mask
halves; the high AND-result group removes EDI from mask-high. Rewritten
operands show the low group contains the table load, low AND and final OR;
the high group contains the other table load and high AND. The getter's
halves remain separate. Retail instead updates the loaded mask words,
preserving the column without a spill.

This rules out scratch-register rotation as the immediate cause. The named
inline-result creation at `0x19d6e` proves the wide local belongs to
`get_building_mask`. Lowering at `0x56033` preserves source-operand order;
the table operand already precedes the getter result at its caller
`0x28610` and at the earlier function walker. Reversing the commutative
operands in `HasBuilding` leaves this handler and both retained helper-owner
units byte-identical: two states, one object identity, with unchanged-source
and opposite-corner reproduction controls. Operand spelling alone does not
change the destructive result selection.

The earlier copy-substitution routine `0x70c7` actually considers the getter
result twice. Both attempts reach `0x7234`: the proposed replacement is a
kind-3 expression temporary, the original wide local's `+0x18` field is null,
and the consumer is opcode `0x172` (AND), not the accepted `0x17d`. Both
return zero at `0x713b`. A later memory-operand type gate at `0x749a` is
therefore not this copy's observed rejection. The meaning of that null
field and the missing original source input remain unresolved; do not turn
this diagnostic into an unsupported getter type or lifetime change.

The passive observations preserve the complete 401,289-byte normal-profile
object outside its timestamp and restore the clean compiler shim afterward.
Disposable captures are under `build/mageguild-evidence/`. The canonical
getter call, its proven value-return type and the native caller scopes remain
intact.

### 3c. Source creation order

**"Creation order" means the FIRST ASSIGNMENT, not the declaration**
(measured three ways, 2026-09-06, polish 30). A bare `long i;` moved to the
top of a block is byte-inert; moving `long i = 0;` can change allocation.
The source probes below establish that effect; section 3b shows why it does
not by itself prove that the allocator's processing order changed.
That single fact settles three things at once and is the cheapest lever in
this file to try:

* `AICheckRetreat`'s town census - `long i = 0;` declared beside `count`, so
  the index pseudo is born ahead of `numTowns`, hands EBX to the index and
  spills the bound with a reload at the back edge, which is retail's
  allocation: **95.3960 -> 95.7676**. The control (`long i;` hoisted, `i = 0`
  left in the `for` head) is byte-flat at 95.3960, and it is exactly what an
  older note had recorded as "initialising the index before the numTowns
  guard - byte-flat", i.e. the note had measured the declaration;
* the same order decides the SIB base/index slot for a two-local sum (6b);
* it runs the other way too - `should_attack_now` wants its index born FIRST
  and loses 1.10 when it is born after `current`/`count`.

**And naming the ELEMENT of a subscript that feeds a call re-homes the
pair.** `type_monster_data& monster = monsters[i];` at the head of a loop
body gives the strength-reduced 72-byte offset the callee-saved register and
spills the index - retail's allocation - worth **+5.62** on
`type_AI_combat_data::get_enchantment_value` (across four inlined copies) and
+1.55 on `cast_spell`. The pointer spelling is byte-identical, so what
matters is that the ADDRESS is named, not its type. It is per-site: the same
naming over a subscript that feeds only field compares (`choose_melee`'s
opening scan, `cast_spell`'s familiar scan) is byte-flat.

## 4. Measured probe base (2026-08-10, pinned SP3 CL, game profile)

Scratch TUs (extern `source`/`sink` calls keep values live across calls):

| probe | result |
|---|---|
| `a,b,c` created in order, all live across calls | a=ESI b=EDI c=EBX |
| four such values | ESI, EDI, EBX, 4th frame-homed (`_d$[ebp]`) |
| param `x` live across calls + one local | x=ESI (first), local=EDI |
| `a` then `b` created | a=ESI b=EDI |
| `b` then `a` created (same body otherwise) | **b=ESI a=EDI - the flip** |
| `unsigned char` value across a call | frame-homed at def; widened reload ESI |

IL cross-check (`homm3.vc6.il` capture of the two-order probe TU): the
`sy` stream's symbol handles follow lexical creation order - in the
swapped variant `b@0xef < a@0xf0` - and the handle order predicts the
ESI/EDI outcome in all five probes. `_regmodel.assign` reproduces every
row above (asserted in the validation run).

## 5. Where B1 actually lives - the plateau finding

On the real plateau rows the schedule is identical and so is the
DEFINITION ORDER; only the picks are permuted:

* `combatManager::get_attack_change` (ai.cpp, 96.4%): both sides define
  `enemy` at slot 5/6, `this` next, the first call result at slot 24.
  Retail picks **ESI** for the first definition (the model's first-fit
  prediction); ours picks **EDI** - our allocator processed the
  call-result pseudo first. `this` takes EBX on BOTH sides.
* `type_AI_combat_parameters::get_simple_attack_effect` (ai_tactical,
  99.1%): retail is the pure first-fit prediction 3/3 (`this`=ESI,
  `start_our`=EDI, `start_enemy`=EBX); ours transposes exactly the first
  pair.

The original model attributed these swaps to processing order and C1
symbol/handle state (see il-format.md's measured handle shift). Naming
probes can flip expression values, while aliases of parameters or `this`
were copy-propagated in these cases. Those observations remain useful,
but they did not trace the global allocator. Section 3b now demonstrates
another mechanism: equal-priority visitation can produce different
registers through changed candidate sets and costs. These B1 cases need
that evidence before a handle-order cause can be treated as established.

## 6. why-reg v2 - the model path

`python3 -m homm3.vc6.reg_model <src> --fn F (--against UNIT:FN |
--against-src FILE) [--tries N] [--il-order] [--sweep]` - or any caller
that sets `args.model` before `reg_model.run_why` (the `homm3 vc6
why-reg` subcommand keeps the v1 guided sweep as its default).

Algorithm: diagnose via `_align` as v1 does; read both sides'
callee-saved first-DEFINITION tables; attribute values from the base
`/FAs` listing (frame-operand names, `this`, fastcall entry registers);
derive each side's processing order from the bindings through the
preference ranking; name the transposed pair; then compile ONLY the
model-prescribed edit (parameter alias / declaration reorder for the
callee class, the B14 flag-naming for the scratch class), up to
`--tries` (default 1). When the pair is not source-nameable it reports
the C1-class cap with zero or one compile spent.

Validation (2026-08-10, against the delinked retail objects):

| case | distance | v2 outcome | compiles |
|---|---|---|---|
| get_attack_change (B1 open) | 50 | correct pair named (`enemy` must move first); alias edit compiled, copy-propagated; capped C1-class | 1 (v1 sweep: 20, no winner) |
| get_simple_attack_effect (B1 open) | 32 | `this` correctly identified as unmovable; ranked fallback found a real -1 (else-arm store order) | 1 |
| get_disease_value, reopened (flag un-named) | 10 | model-ranked B14 edit = the historical lever -> **0, register-visible EXACT** | 1 |
| hermetic probe pair (decl order swapped) | 17 | correctly declines (schedules differ - not the B1 slice); v1 sweep run as control finds the swap -> 0 | 0 |

### 6a. B18 (SIB operand order) - a measured tree census, 2026-09-06

The B18 encoder tie-break above is declared out of scope, and this is what
it costs. A first-divergence sweep over every sub-100 row found FIVE rows
whose entire remaining residual is one `[base+index]` pair with the two
registers exchanged - same mnemonic, same operands, same displacement, one
SIB byte:

| row | site | ours | retail |
|---|---|---|---|
| `singleselectionwindow ?SetCurrentMap` (99.9874) | `gpGame->setup.handicap[i]` | `[eax+ecx+0x1f6a8]` | `[ecx+eax+0x1f6a8]` |
| `swapmgr ?SetRolloverText` (99.9787) | `gPrimarySkillNames` row | `[edx+eax+0xc9]` | `[eax+edx+0xc9]` |
| `ai_player ?fill_prohibited_array` (99.9678) | `gpGame->playerDisabled[player_index]` | `[ecx+edi+0x1f636]` | `[edi+ecx+0x1f636]` |
| `seerhuttext ?LoadSeerHutTextColumn` (99.9621) | inlined `basic_string::_Eos` terminator | `[eax+ecx]` | `[ecx+eax]` |
| `philai ?value_of_enemy_town` (99.9561) | `return combat_value + town_value;` | `lea [ebx+ecx]` | `lea [ecx+ebx]` |

Two facts were banked here on the day the table was taken. First, it is NOT
the source operand order: swapping the addends of `value_of_enemy_town`'s
`return` is byte-flat to the digit (VC6 canonicalises `+` before the encoder
sees it), so no `a+b` -> `b+a` edit reaches it. That still holds. Second, the
row read "none of them is reachable" - **and that is now refuted**; see 6b.

### 6b. B18 is compiler STATE, not an encoder tie-break - 2026-09-06 (polish 30)

An empirical rule search was run over the exact corpus: every scale-1
two-register SIB memory operand in the 100.0000 rows of
`build/objdiff/normalized/base` (those bytes ARE retail's), **2,123 sites in
833 functions**, each labelled with what the emitted stream says about its two
registers (defining instruction and its class, last mention, live-in-ness,
displacement, `lea` vs `mov`). No local rule fits:

| candidate rule | accuracy on the 2,123-site corpus |
|---|---|
| base = lower x86 register number | 50.1% |
| base = most recently *mentioned* register | 61.4% |
| base = later-defined (block-local defs; 32% of sites have both live-in) | 43.7% overall, 65.5% of the 566 both-defined sites |
| def-class ranking, best possible (per-class-pair majority ORACLE) | 65.1% |

So the choice is not a function of the operands' local properties. Three
sub-rules ARE clean, though, and they are worth knowing:

* a `shl`/`imul`/`lea`-computed operand ALWAYS takes the base slot against a
  freshly loaded global pointer (103/103) or against an `[ebp-N]` local load
  (17/17); an `inc`/`add`-computed one always beats a global load (13/13);
* a register still live from function entry (`this`, or a parameter register
  never rewritten) is the INDEX at 58 of 68 sites (85%);
* both orders occur for the same shape in one function: the exact row
  `cmbtmgr::CombatIsOver` emits `[ecx+edi+0x132b2]` and `[edi+ecx+0x132b0]`
  in two adjacent, structurally identical statements - in retail AND in our
  compile, identically.

That last one is the key: the order is per-SITE STATE, and state is what
source moves. Two levers are now measured, each with a minimal probe pair
compiled by the pinned SP3 CL at the game profile (`build/p30/sibprobe*.cpp`):

1. **int + int: base = the local whose FIRST ASSIGNMENT is later in source
   order.** Minimal pair: `int x=f(a); int y=h(b); v(); return x+y;` emits
   `lea eax,[esi+edi]`; moving a `int y = 0;` above `int x=f(a)` emits
   `lea eax,[edi+esi]` - one SIB byte, every other byte identical, and the
   `= 0` store itself is dead-code-eliminated. A bare `int y;` declaration
   does NOT do it (the pseudo is born at the first assignment, not the
   declaration), and the LAST assignment does not either.
   **Applied: `philai value_of_enemy_town` 99.9561 -> 100.0000** by hoisting
   `long town_value = 0;` above the `combat_value` initialiser.
2. **pointer + index: the FIRST addressing mode built over a given (pointer,
   index) register pair in a function encodes base=pointer; a SECOND one over
   the same pair encodes base=index.** Probe `z1`/`z2` mirror CombatIsOver:
   swapping the two statements swaps which array gets which encoding.

3. **pointer + index: the birth position of an UNRELATED nearby local moves
   it.** Two more levers, both measured 2026-09-06 (polish 32), both closing a
   row whose SIB transposition was its ONLY divergence:
   * **A named default-constructed local passed to a defaulted STL parameter
     must be the DEFAULT ARGUMENT.** `game::LoadBoatPool` writes seven
     `boats[x].field =` stores; with `boat defaultBoat; boats.resize(n,
     defaultBoat);` ahead of the loop all seven encode base=offset against
     retail's base=pointer (99.6447), and `boats.resize(n)` - Dinkumware's
     `resize(size_type, _Ty _X = _Ty())` - makes all seven agree
     (**100.0000**), with no other byte moving. Hoisting the same declaration
     to the top of the frame instead costs 5.96 (93.6853), so it is the
     temporary's BIRTH POSITION, not its existence. A hand-rolled probe of the
     identical loop (`build/p32/sib1.cpp`) and the exact twin `SaveBoatPool`,
     neither of which has such a local, both already emit retail's order.
   * **A block-scoped loop index against a reused function-scope one.**
     `initialize_ballistics_table`'s inlined sea-row `GetRow` addressed
     `[edi+edx]` against retail's `[edx+edi]` (99.9485, the row's only byte).
     Giving that loop its own `for (int row = 2; ...)` instead of reusing the
     function-scope `int i` flips it: **100.0000**. Hoisting the loop's
     destination pointer above `int i` costs 5.50 (94.4485); moving
     `++sea_movement` out of the for-increment is byte-flat.

   Both say the same thing: the pair's encoding is C1 handle/creation state,
   and the cheapest source knobs on that state are a local's SCOPE and the
   birth position of a temporary, neither of which touches the addressing
   expression itself.

4. **The scope lever RUNS BOTH WAYS: several `for (int i = ...)` loops
   sharing ONE function-scope index** (2026-09-06, polish 37). The polish-32
   entry above gives a loop its OWN block-scoped index to turn base=pointer
   into base=index; the mirror move turns base=index back into base=pointer.
   `TSingleSelectionWindow::SetCurrentMap` read
   `gpGame->setup.handicap[i]` as `[i + gpGame]` against retail's
   `[gpGame + i]`, and it is the function's ONLY two-register SIB site, so
   the "second occurrence of the pair" lever (2) cannot reach it. Declaring
   one `int i;` at the top of the frame and writing the body's three
   `for (int i = 0; ...)` loops as `for (i = 0; ...)` makes `i` born early
   enough to become the INDEX and the freshly loaded global the BASE:
   **99.9874 -> 100.0000**, every other byte identical, no other row in the
   unit moved. Read together with (3), the rule is that the operand born
   LATER takes the BASE slot, and a loop counter's birth position is moved
   by hoisting or sinking its declaration's INITIALISER (a bare declaration
   is still inert, per section 3).

   `TRmgGenerator::placeBorderGuard` (0x540d60) supplies another
   measured reuse case. Its two prototype searches and guard-placement loop
   share one index. Giving the third loop a separate `guardIndex` changes
   only the byte-vector SIB bytes at 0x540f6a and 0x540f9e; naming the vector
   bases or using `begin()[index]` is neutral. Reusing the first index closes
   all 598 raw bytes, including five resolved relocations. Reusing the
   prototype/water index in the shipyard caller is neutral, so this remains
   a site-specific lifetime effect rather than a universal loop spelling.

   Bounds measured the same lane, all byte-flat: on
   `ai_player::fill_prohibited_array` (base `[gpGame + player_index]` vs
   retail `[player_index + gpGame]`, and the FIRST occurrence of that
   register pair 0x45 bytes earlier already AGREES on base=index in both)
   neither hoisting `int player_index;` to function scope nor swapping it
   with `players_left` moves the byte - that row's second occurrence of an
   already-used pair is the flip our C2 makes and retail does not.
   `game::Save@playerData`'s frame-slot variant of the same question - x at
   -0x8/-0xc against retail's -0xc/-0x8 - is inert under ALL 48
   permutations of its six local declarations, which re-confirms section
   3's "creation order means the first ASSIGNMENT, not the declaration" for
   frame-slot colouring as well as for register binding.

Byte-flat for this class, all measured this lane: source addend order;
`*(p+i)`, `&p[i]`, `i[p]`; naming the pointer, the index or the whole address
in a local; declaring that local before or after the counter; a local copy of
`this`; `unsigned`/`short`/`char` index; do-while vs for vs goto loop form; a
dead duplicate read of the same member.

The first occurrence of an entry-live pointer plus an unscaled index was a
measured frontier for those particular source models, not a proof that no
source reconstruction can match. `hero::get_primary_skill_total` and
`CDiffFile::Apply` are now exact after recovering source facts. In `apply`,
Dreamcast line 63 obtains the payload pointer immediately after allocation,
before the three offset initializers. Caching that pointer recovers all three
SIB operands at 100%; repeated `getData()` calls score 99.6429%. Restoring the
ordinary accessor to its original `.cpp` position is independently byte-neutral.
Older cached-pointer controls were flat in their then-current source state.

Two further controls make the same limit concrete. Restoring the canonical
`TSpreadsheetResource::GetSpreadsheet(row, column)` calls in
`InitializeHighScoreDefaults` closes four first-loop SIB transpositions
(99.3846% to 100%). Removing the extra `bankGuardTypes` pointer view from
`initialize_creature_bank_traits` restores the two-cursor copy and the string
terminator's SIB order (97.5355% to 100%). Each result was reproduced with a
negative control and checked across the owning TU. These are recovered
interfaces and lifetimes, not arbitrary handle-population changes.

`ai_player::fillProhibitedArray` and `seerhuttext::loadSeerHutTextColumn`
retain their documented residuals. Do not extend the outcomes of exhausted
spelling families to untested canonical helpers or newly recovered lifetimes.

Honest accuracy statement: the model predicts the pinned compiler's
callee-saved assignment from creation order in 5/5 standalone probes,
and predicts RETAIL's binding from the definition tables in 2/2 real B1
cases; it does NOT predict our own compiler's plateau-side processing
order from source (that order is front-end handle state), and it cannot
flip a parameter/`this` pairing by spelling - it now proves that in one
compile instead of a sweep. Encoder-level tie-breaks (B17 length
feedback, B18 SIB operand order) are not allocator decisions and are
out of scope.

### 6d. Preserve the name forwarder; inspect its nested budget

`army::GetName()` delegates to the canonical `GetArmyName` lookup. Both
inline declarations and that source call are proven by Dreamcast Army.h
810/815. The drawing caller's higher score after bypassing the wrapper was
an inlining diagnostic, not evidence that the original source bypassed it.

The restored `CombatMessage` has a measured pre-inline cost of 1062 and an
initial budget of 2124. Its first three name-wrapper sites pass nested budgets
70, 75 and 84 to a `GetArmyName` body costing 86. All three leaf expansions
are rejected; later sites with budgets 96 and above expand. Retail calls the
lookup in the walk arm and expands it in the fly arm. This is a specific
nested-budget boundary to recover through the real helper and caller source.
It does not prove a hard inline-depth limit.

A four-form canonical-header family resolves part of it: keeping the outer
`else` and returning the singular/plural conditional expression makes
`show_creature_spell_error` and `ProcessNextAction` exact, while `CombatMessage`
rises to 94.5176%. The retained 62-byte name helper stays exact. All 66 header
consumers were compared; the selected form reproduces with no score losses.
Early-return controls cause collateral inline changes, so removing the guard's
`else` is not equivalent compiler state. The new trace leaves the caller at
1062/2124 but lowers the real lookup's cost from 86 to 71: the budget 70 walk
site still calls it, while the budget 75 fly site now expands it. Every actual
name-helper call decision agrees with retail; the remaining predictor entries
are self-symbol jump-table targets, not additional recursive source calls.

A six-state caller/helper family then restores the wall-message scope shown
by DC lines 431/433/434 and the Complete Faerie Dragon null-arm ordering.
The wall correction alone reaches 96.8698%; either null-first if/else or
null-first switch break reaches 98.0662%. All six candidates and distinct
objects reproduce, and every exact drawing sibling remains exact. The
selected if/else form has all 128 retail CFG targets and all named calls.
Scope and branch placement explained the extra block without altering inlining.

The remaining two address-calculation differences expose a semantic error:
First Aid indexes by the manager's acting side, as DC line 445's +0x12984
load and retail's reused acting-side product both prove. Reading the army's
own side field prevented sharing that product and changed the initial lookup
allocation. Correcting the owner reaches 99.98826%. The ranged message's
retail text index is 297 (displacement 0x4a4), not the authored 41. Correcting
that index and reversing the wall comparison operands gives 100%, with all
2,958 non-relocation bytes and all 180 relocation positions agreeing. This
residual was source semantics and compiler CSE, not an allocator plateau.

The drawing source-fact family separately restores both functions' name calls,
grid-setup accessor calls and const locals: 64 source states, 16 emitted
objects, reproduced controls. Restoring the names gives `CombatMessage`
90.2999% and `show_creature_spell_error` 88.2444%; their former 92.7545% and
100% peaks remain in history. The other four source restorations retain exact
scores. The full checkpoint leaves all other TUs unchanged.

Keep the older flattening experiments as negative controls: converting only
two combat-message sites scored 86.42%; rewriting four name sites in
`modify_spell_damage` lost 16.2 points. Passing a constant count through the
wrapper also failed to reproduce the desired decisions. None justifies
pasting the lookup into a caller or removing the recorded wrapper call.

### 6c. REFUTED: the `_Ufill` / `_Destroy` surplus is a delink NAMING artifact
(2026-09-06, polish 32)

The lead below is wrong, and the defect is in its instrument. It counted
`?<member>@?$vector@` call-site NAMES in the delinked target - but the target
does not spell an ICF-folded vector leaf that way. `vector<widget*>::_Destroy`
and `vector<type_artifact>::_Destroy` are both `ret` for a POD element, so
/OPT:ICF folds them onto ONE body and the delinker labels that body with
whichever symbol it picked: `__h3cg$customcampaign$vector_destroy$type_artifact`
for `_Destroy`, `game_1510_sub07_8d940` for `_Ufill`, and the
`vector<army*>` / `vector<int>` instantiations for `size` / `push_back` /
`begin` / `end`. A member-name census attributes NONE of those to the member,
so retail's calls vanish from its column and every row reads as a surplus.

Resolved per row on the three largest carriers the lead named:

| row | `_Destroy` | `_Ufill` | `size` | `_Ucopy` |
|---|---|---|---|---|
| `TSingleSelectionWindow` ctor (11,619 B, 95.71) | 4 = 4 | 6 = 6 | 13 = 13 | - |
| `type_garrison_base_window` (7,456 B, 93.88) | 7 vs **8** | 14 vs **16** | 26 vs **33** | 28 vs **32** |
| `TSystemOptionsWindow` ctor (6,268 B, 96.34) | 4 vs **5** | **8** vs 7 | **13** vs 7 | **16** vs 15 |

The largest carrier is EXACTLY EQUAL on every leaf (its `push_back` 6=6,
`begin` 1=1 and `end` 2=2 too) - the lead was empty there. On the garrison
ctor the SIGN IS INVERTED: retail calls MORE of every leaf, i.e. we
over-expand and the direction is caller-shrink, not the ladder. Only
`TSystemOptionsWindow` keeps a one-sided surplus and it is on `size`, not on
`_Ufill`/`_Destroy`.

**Use a NAME-INDEPENDENT instrument instead** (`build/p32/calltotal.py`):
count `call` INSTRUCTIONS per function on both sides. Over the tree that
gives 133 at-MAX sub-100 rows whose total differs at all, 80 of them with
retail calling MORE (we over-expand -> shrink the caller) and 53 the other
way; every row not in that list has an identical call census whatever the
relocation names say, so its residual is spelling, registers or scheduling
and no inliner knob applies. The same trap sinks any per-callee census:
`GetLuck`'s `_cpp_clamp base x1 vs retail x0` is
`THeroScreenWindow_scalar_deleting_destructor` on the other side, and
`SetupAndLoadObstacles`'s `TObstacleVector::Destroy` is the same
`__h3cg$...vector_destroy$type_artifact` fold. Check the TOTAL first.

### 6c-old. Superseded lead: the tree-wide `_Ufill` / `_Destroy` surplus

An element-agnostic reloc census over every sub-100 row (base object against
the delinked body, counting `?<member>@?$vector@` call sites across ALL
instantiations, so /OPT:ICF's cross-element folding cannot skew it) finds one
shape repeated far more than any other:

* **`_Destroy`: ours > retail in 71 rows** (the reverse in 6);
* **`_Ufill`: ours > retail in 32 rows** (never the reverse on a large row).

We CALL both leaves inside the `vector::insert` expansions we keep; retail
EXPANDS them - and `_Destroy` over a POD pointer element collapses to nothing
at all, so every one of those calls is pure surplus. The largest carriers are
`TSingleSelectionWindow::TSingleSelectionWindow` (11,619 B, 95.71, 6+4),
`type_garrison_base_window` (7,456 B, 93.88, 14+7) and
`TSystemOptionsWindow` (6,268 B, 96.34, 8+4).

The depth ladder's shallower spelling is NOT the lever: rewriting all 49
`Widgets.push_back(x)` in the garrison ctor as
`Widgets.insert(Widgets.end(), x)` costs **10.3 points** (93.8825 -> 83.54,
40 target-only calls). Note that retail also calls `size` and `_Ucopy` MORE
often than we do at the same sites (33/32 against 26/28), so this is not a
single budget knob in either direction - it is a different split of which
leaves the kept expansions inline. Left open with the census recorded.

### 6e. A dead stack home can expose a missing member read or accessor

The `CNetMsgHandler` destructor family was classified as an inaccessible
register-homing residual: retail writes an old handler pointer to `[ebp-4]`
and never reads it, while the candidate removes that store and its entire
frame. The source-level cause is now measured in the real `remote` TU:

1. `CDPlayHeroes::SetNetMsgHandler` saves `pOld`, installs the new pointer,
   then tests **the installed member** and calls `m_pNetMsgHandler->Copy(pOld)`.
   Dreamcast's `remote.cpp:788-789` reloads that member after the store.
   Reusing the incoming parameter for the test and receiver produces an exact
   standalone setter, but changes its inline copies. Restoring the member
   reads closes the base destructor **41.875% -> 100%** and its scalar deleting
   wrapper **78.125% -> 100%**; the setter remains exact. The pause-handler
   destructor improves **91.1111% -> 99.7778%**.
2. `Copy` calls `IsInPopup()` before the virtual abort-message getter;
   Dreamcast retains that call at `remote.h:633`. Flattening it to the field
   leaves the standalone Copy exact but uses EDX for the later virtual call
   inside the pause destructor. Restoring the accessor changes those two
   instructions to retail's EAX and closes the destructor to **100%**.
   Restoring Copy's header definition preserves these matches.

These controls distinguish source relationships that standalone helper bytes,
identical caller CFGs, and identical surviving call lists cannot distinguish.
The restored member reads reproduce the dead home naturally; no volatile,
release-VERIFY carrier, or inline pragma is needed. The result establishes the
source lever, not which internal C2 pass preserves the store. Before treating
an allocation residual as unreachable, inspect the helper's member-versus-
parameter reads and the accessor calls that were flattened during reconstruction.

### 6f. An inline helper's return expression can remove a caller spill

The third boat sprite in four hero-part renderers spilled the `GetNumFrames`
divisor into a recycled parameter home. Their CFGs and surviving call lists
already agreed with retail, and the allocator model reported no binding
divergence. Naming the sprite, divisor, coordinates, or remainder did not
recover retail's ECX divide.

Dreamcast's `CSprite.h:293` calls `IsValidSeq` at `0x1f1fc` and joins the frame
count and zero values before returning. The reconstruction had flattened the
predicate and used an `if` with two returns. Restoring the predicate call
alone leaves the spill; expressing the result as
`return IsValidSeq(seq) ? s[seq]->numFrames : 0;` removes it in all four
callers without changing their bodies:

| Caller | Retail VA | MAX before | MAX after |
|---|---|---:|---:|
| `DrawHeroPart` | `0x40fe30` | 98.1667% | 100% |
| `DrawHeroPartShadow` | `0x4102c0` | 98.1840% | 100% |
| `VWDrawHeroPart` | `0x5f7500` | 98.2385% | 100% |
| `VWDrawHeroPartShadow` | `0x5f7900` | 98.2385% | 100% |

Measured 2026-09-06 in the real `advmgr` and `viewwrld` TUs, followed by a full
build and MAX/history audit. This establishes a source-expression lever;
the exact internal scheduling or coalescing pass remains unproven. An
unchanged call list does not establish that the inlined helper's expression
shape is correct.

### 6g. Recover a coordinate local's meaning before its stack home

`DrawCursorShadow` (`0x47fb40`) reached 100% from 72.5446% after restoring
`refY` as a destination screen coordinate: `CellY * 32 + 232`, with
`CellY * 32` retained as the separate clipping argument. Dreamcast's
cursor.cpp:207 stores the offset-inclusive local; its UI offsets are
170/168, while Complete's x86 establishes 256/232. `refX` precedes `refY`
in the recorded statement sequence. Restoring screen meaning alone reaches
97.13%; restoring their order closes the last frame/home differences.

The former raw-Y local (`refY = CellY * 32`, adding 232 separately at both
calls) put the locals in opposite homes despite an equal-sized frame and
matching control flow. Reversing those raw-Y declarations did not help;
that control tested the wrong meaning. The original early guards and
`GetCurrHero` call are independently byte-flat source corrections.

The same correction closes `DrawCursor` (`0x47f860`) from 80.3240% to
100%, eliminating the apparent CellX/refY register-homing conflict across
its five sprite draws. Its shadow and alpha siblings remain exact. These
results establish a source-expression and local-lifetime lever, without
claiming which internal C2 pass causes the changed homes.

### 6h. A resources-pointer alias can displace an unrelated hero local

`type_AI_player::buy_creatures` (`0x42ba60`) kept a `long*` alias for the
player's resources alongside a separate temporary funds array. Dreamcast
records the local `long funds[7]`. Restoring that array and spelling the
persistent supply as `player->resources` raises the caller from 76.84% to
97.95%, after restoring its two early exits and `GetTeam` call. The garrison
hero moves from a stack spill into retail's EBX; the guarded GetHero path,
TownAlreadyBuiltOn byte test, and human-ally loop also recover their retail
registers and control flow without editing those helpers.

Dreamcast records `amount` at function scope. Moving it out of the inner
conditional recovers retail's 0x94 frame and the purchaser/amount homes,
reaching 98.18% in the archived three-argument-set control. Recovering the
actual two-argument `set` interface leaves 97.77%; its first vector insertion
still expands one level too far. The old inline_depth(1) pin around
`AI_consolidate_army` is now byte-flat and has been removed: standalone
`do_swap` remains exact and its nested copy retains the retail call.

### 6i. A named endpoint pointer changes address formation

`TRmgGenerator::DrawStraightZoneBoundary` (0x53c220) reaches
all 362 raw retail bytes with a named `TRmgMapItem* lastItem` followed by
`lastItem->zoneState.zone = zoneIndex`. Flattening those statements into
`map.GetMapItem(...)->zoneState.zone = zoneIndex` leaves the loop and step
setup intact, but changes the endpoint's address calculation: the candidate
loads the map base later and folds the field displacement into the pointer;
retail forms the item pointer first and accesses its `+0x20` field.

This is a local lifetime/address-formation control, with no extra operation,
helper declaration, or inline directive. Check an evidenced intermediate
pointer before attributing a final SIB/address mismatch to global compiler
state. The negative control and step-initialization controls are recorded
beside the function.

### 6j. A temporary point's scope controls arithmetic register roles

`DrawIrregularZoneBoundary` (0x53bff0) matched 98.0198% with a named
`delta = to - from` that lived through displacement calculation. Keeping
the subtraction and perpendicular construction together in a nested block,
with `perpendicular` declared outside it, ended delta's lifetime before
`Length()` and restored retail's register roles (99.90099%). Exchanging
the commutative midpoint addends to `from.x + to.x` and `from.y + to.y`
then settled the remaining SIB encodings: all 555 raw bytes match.

The scalar negative control, assigning perpendicular's two components
independently, collapsed a retained intermediate and scored 90.3416%.
This is a measured lifetime hypothesis; without a DC counterpart it is
not a recovered original lexical scope. A byte match also does not settle
whether the midpoint calculation was itself a helper expansion.

### 6g. A bounds aggregate preserves the retail stack frame

`RepairWaterZoneBorders` (0x53fcb0) stores its four rectangular bounds in
consecutive homes at EBP-0x50 through EBP-0x44. The minimum-y home is dead,
but remains part of that four-integer area. Two `TPoint` corners and four
independent scalars produce the same clamp instructions, yet VC6 folds their
storage and allocates a 0x7c frame instead of retail's 0x84.

Using the existing `TRmgZoneBounds` aggregate restores that area. Keeping
one terrain local across searching and painting then reproduces every
observed local home, including both vectors, the two coordinates, the brush,
and the level map. Separate terrain locals score slightly higher (97.0449%
versus 96.9219%) but shift the vector and current-pointer homes by four bytes.
The candidate with the retail frame is retained; MAX/history bank the peak.

This is a type/lifetime finding from raw stack operands, not proof of an
original class name. Scalar declaration hoisting, scoping the nearby point
to one cell, and changing the found flag to native bool were neutral controls.
No padding local, lifetime-extending dummy operation, or inline directive
is involved. The remaining instruction differences are documented
beside the function.

Two `TPoint` members inside one bounds object also shrink this frame to
0x7c, as do the tested by-value corner setters. A named clamped upper point
instead grows it to 0x88. The four integer fields and direct stores preserve
the observed homes; enclosing two constructed points in a record is not
equivalent for VC6's local allocation.

### 6h. Constructor argument order preserves dimension values

The plane view in `RepairWaterZoneBorders` originally used the candidate
signature `(TRmgMap& source, int level)`. It stored width too early
and differed from retail in both dimension multiplication and the subsequent
painting loop's registers. Recovering a buffer-first signature
`(TRmgMapItem* items, int width, int height)` and calling it with
`map.GetMapItem(0, 0, position.z), map.mapWidth, map.mapHeight` preserves
the dimension values before the pointer calculation.

This raises 97.0918% to 98.3965%. After placing the candidate fragment at its
retail address and resolving five relocations, all 232 bytes from 0x540124
to 0x54020c agree, including the painting loop's raw branch displacements.
The function's 0x84 frame and existing search bytes remain unchanged.

Dimensions-first scalar arguments reload dimensions. A map/level pair,
a separate plane local, and an all-member initializer list do not reproduce
the same loads, multiplication operand, or vptr/store order. The constructor
keeps body assignments and the caller keeps its canonical map accessor.
This is a retail-driven model of an expanded constructor, with no DC RMG
counterpart; the other view caller, `CreateRiver`, remains partial.

The constructor's field-store order is independently observable too. Once the
island painter's real three-coordinate lifetime is restored, changing only
the shared body from width/height/items to items/width/height closes that
caller from 95.8947% to 100%, while water-border repair stays exact. All six
orders were measured across ten reproduced underground callers and all seven
header consumers. Four independent caller/helper controls isolate the island
gain to the constructor, not the unrelated underground rewrite. The full
build confirms the gain; a lower unchanged-source terrain-coordinator CUR is
recorded with its previous MAX/HIST intact and no changed call sequence.
The signature, inline declaration, assignment-in-body model and scalar field
ownership remain canonical; no caller-specific constructor is introduced.

### 6i. A caller improvement does not prove a helper declaration

The former member-subtraction model made
`TPoint(position.x, position.y) - TPoint(radius, radius)` restore the second
scan's map-index operand order in `RepairWaterZoneBorders` (97.04883% to
97.0918% before the buffer-first constructor recovery). Direct component
construction lost that order; changing only the member's argument to a value
changed the outer induction from retail's x+2 to x-1. An unused addition
member was neutral. Those were useful controls, but the const-reference
member declaration was still a hypothesis.

The retained Voronoi arithmetic below supersedes that declaration. Direct
lower-corner construction initially retained the retail x+2 induction at
98.3535%, below the old model's 98.3965% MAX. Naming the original row and
keeping it through the upper clamps then restored the map-index operand
order at 98.3965%, with the free operations and two-value ABI intact.
The temporary dip was not evidence for restoring the disproved interface.

Shared lower/radius values, by contrast, alter outer-loop registers. Merely
reusing a lower variable or assigning it after default construction is
neutral. Reusing one clamped point for both corners still grows the frame
to 0x88. These controls distinguish value lifetime from variable scope.

### 6j. Retained calls distinguish point translation from vector arithmetic

`TRmgVoronoi::BuildVertices` at 0x5fdb40 forms a circumcenter from three
site positions. Its retained helper sequence provides stronger interface
evidence than the already exact, fully expanded arithmetic in the clipping
and irregular-boundary callers:

| Retail body | Operation model | ABI | Raw bytes |
|---|---|---|---:|
| 0x5fdcb0 | vector + vector | member, eight-byte right value, hidden result | 30/30 |
| 0x5fdcd0 | vector * scalar | member, integer scale, hidden result | 29/29 |
| 0x5fdcf0 | vector / scalar | member, signed integer division, hidden result | 37/37 |
| 0x5fdd20 | point + vector | free, two eight-byte values, result in ECX | 32/32 |
| 0x5fdd40 | point - point | free, two eight-byte values, result in ECX | 32/32 |

The subtraction results feed displacement arithmetic; the last free addition
translates the origin by the resulting vector. Distinguishing the position
and displacement types accounts for both the member and free addition
interfaces without competing overloads on a single type. `TPoint` and
`TRmgVector` are role names, not recovered Dreamcast declarations.

All 160 bytes agree without relocations. The length helper at 0x5fceb0
belongs to the displacement type and remains exact. Ordinary definitions
remain visible in the arithmetic TU, without inline controls. The clipping
body imported from master's c447c5f3 remains 614/614 bytes exact, as do the
irregular and straight boundary bodies. Thus exact expanded callers alone
did not settle the former member/free or point/vector models.

### 6k. Named dimension values settle the clamp allocation

`RepairWaterZoneBorders` reached 100% by naming `height = map.mapHeight`
immediately before `min(row + upper, height)` and `width = map.mapWidth`
immediately before `min(position.x + upper, width)` in all three bounds
groups. The original row remains a separate value through each group.
These single-use locals preserve the retail dimension loads and change VC6's
allocation of the surrounding clamp operands. The second group's two zeros
are materialized independently, and the last maximum-X comparison uses the
retail EAX/ECX roles and store order. All 90 CFG blocks agree; the function
retains its 0x84 frame and all observed local homes.
Resolving the 18 relocations reproduces all 1,516 raw function bytes. The
registration handler and five-state unwind table also agree after placement.

Flattening the dimension locals restores both residual regions at 98.3965%.
Updating the row in place instead changes already matching upper-Y loads
(97.4473%); naming column before row loses the recovered map-index operand
order (98.3535%). Using map-item references is byte-neutral. No helper
declaration, inline control, or unused operation is needed. This is a measured
source/value-lifetime model for a retail-only function, not proof of the
original local names or lexical scope.

The same lever closed `isInnerCornerOnDiagonalEdge` (2026-09-12): its second
neighbour query stores the clamp's literal minimum after the value where the
first query stores it before, and only naming the height limit and then the
offset sum ahead of the call reproduces that order (the locals in the other
order, one of them alone, or the sum before the x assignment all differ).
The named locals take no frame slot of their own; the frame stays at retail's
0x28. See the second terrain round in [inliner.md](inliner.md).

### 6l. A retained comparison distinguishes free and member interfaces

The grid-set lookup in `PaintPoint` calls 0x5b8ca0 with the two point addresses
in ECX and EDX, without stack arguments. The 32-byte callee compares unsigned
y, then x, and returns with plain `ret`. That boundary contradicts the former
`TRmgGridPoint` member comparison, which passes its right reference on the
stack. An ordinary free `bool operator<(const TRmgGridPoint&, const
TRmgGridPoint&)` reproduces all 32 raw bytes without relocations.

The source-label scanner now joins this bounded `operator<` spelling to its
VC6 `??M` public, alongside the arithmetic operators. Equal-size join tests
keep the operators distinct and reject `<=`, `<<`, and template-owner forms;
the 130-test label suite passes. The source declaration remains the name owner.

### 6m. Copy initialization, named return, and the base tile's lifetime

The grid translation in `TRmgTerrainPainter::paintPoint` (0x5b4b20) exposed
three distinct source-form effects with the comparison-return terrain predicate.
First, construct its working point through a copied coordinate value:

```cpp
TRmgGridPoint result = TRmgGridPoint(x, y);
result += offset;
return result;
```

Direct initialization of `result` removes retail's original-x store at
0x5b4e3f. Copy initialization restores the EBP-0x14 store and lifts the caller
from 98.2893% to 98.5805%. Returning `result += offset` still uses the wrong
direction register and schedules the two additions differently. Applying the
compound operation separately and returning the named result reproduces the
entire translation sequence at 0x5b4e38..0x5b4e5a (99.5389%). Direct initialization
of the caller's nearby point instead of copy initialization is neutral.

The remaining frame excess is a different lifetime. A scope around the named
frame selection, base-tile construction, and `setTile` call ends the tile's
lifetime before the worklist updates. This reduces the frame from 0x58 to
retail's 0x50 without disturbing the original-x store (99.5570%). The earlier
tile-scope probe with flat field assignments was neutral; that observation did
not transfer to the reconstructed constructor and point-copy state.

The current 48-block CFG has matching branch destinations. Two commuted cache
multiplications and the distance-wrapper expansion remain. Coordinate-constructor
body assignments, multiplication operand reversal, and adjacent repair guards
are neutral; rewriting repair selection as nested conditional values changes
the exact destructors' byte-result tests and was reverted. The grid constructor
and free comparator remain raw-exact at 24 and 32 bytes, and the shared return
change also improves `repairTerrainPoint` from 81.8432% to 82.8347%.

The later guard-return predicate changes this return-form result. It restores
the retail distance-wrapper call but leaves the named point return at 99.0163%.
Returning `result += offset` instead restores the complete translation and
backedge, reaching 99.9204%. Its ordinary compiler output has retail's 1,483-byte
length, 0x50-byte frame, and all 61 resolved relocations. Only eight bytes in
the two commuted cache products remain. Reversing the field additions instead
retains an unwanted helper and gives 97.4864%. A source-form observation must
be rechecked after a later inline decision changes; the earlier named-return
result was not a permanent requirement of the point class.

### 6n. Observe multiplication operands before allocation

<!-- c2-role: function 0x2003e constrainNativeOperands -->
<!-- c2-role: global 0xa5a88 nativeInstructionNames -->

At the 99.9204% `paintPoint` checkpoint, the remaining eight raw bytes exchange
the memory operands of two `mov ebx, ...` / `imul ebx, ...` pairs. A passive
scratch shim now observes the pinned C2 machine-operand constraint routine at
RVA `0x2003e`. Its instruction-name table at `0xa5a88` identifies opcode `0xc1`
as `_imul2`. The trace sees three such operations for this caller. At the two
residual sites, the first source has kind byte 1 and a field-symbol record
with offset 4; the second has kind byte 6. At the already-exact entry product,
both sources have kind byte 6. These are compiler representations after
optimization, not recovered retail declarations or a proven explanation of
the commutation.

The scratch trace hooks whole instructions, preserves registers, flags and
last-error state, and passes complete object identity against unmodified VC6
outside the COFF timestamp. Its runner restores the normal shim in `finally`.
Working artifacts live in `build/rmg-multiply-trace/`; the copied, hash-gated
Ghidra project lives in `build/re/vc6/`. Neither instrumented compiler output
nor edited compiler state is used for matching.

Source controls distinguish this observation from a fix: a pointer cache
parameter, a named cache-cell reference, and signed multiplication intermediates
leave the same eight bytes. A const-reference binding for the translated point
changes the distance-wrapper expansion and gives 98.5986%. Restoring the
434-byte retail rectangle caller before `paintPoint` also preserves its eight
remaining differences. The operand-class observation therefore does not justify
changing the canonical point interface or adding an inlining control.

The next passive trace locates the actual ordering decision. The optimizer
driver starts at `0x6819b`. A hook at its phase checkpoint, C2 RVA `0x9ab4`,
snapshots the generic multiplication
nodes between optimization passes. Immediately before the second
`FUN_1070f349(body, 2)` call, both residual products have width first and the
local row second. Hardware write watchpoints on their source-list heads catch
the reversal at `0xd008` (reported EIP `0xd00b`). This is the source-list sort in
`FUN_1070cee1`, using `FUN_1070e725` and comparator `FUN_1070e12f`.

<!-- c2-role: function 0x9ab4 phaseCheckpoint -->
<!-- c2-role: function 0x6819b optimizeFunction -->
<!-- c2-role: function 0xf349 optimizeExpressions -->
<!-- c2-role: function 0xcee1 rankAndSortOperands -->
<!-- c2-role: site 0xd008 storeSortedOperands -->
<!-- c2-role: function 0xe725 sortOperandList -->
<!-- c2-role: function 0xe12f compareOperandRanks -->

The comparator orders the packed unsigned value at operand offset `+0xc`.
`FUN_1070d19e` combines an expression-demand value in the top byte, a recursive
cost component in the next byte, and the low 16 bits from `FUN_1070d25d`.
The earlier phase snapshot had width at `0x01020060` and row at `0x00016660`,
but those are **not** the two ranks compared by the sort. A later passive
watch on the width rank catches instruction `0xcf2a` (reported EIP `0xcf2d`)
recomputing it to `0x00010007` before the source-list reversal. At the actual
`0xd008` write, both residual products have row `0x00016660` first and width
`0x00010007` second. `0xe12f` returns positive when the left rank is smaller;
the list sort puts the larger rank first. The cost components therefore tie,
and the low hash bits decide this ordering. The earlier conclusion that
changing those low bits could not matter was based on a stale phase rank.

The rank/definition trace and the rank-plus-list watch both preserve complete
object identity outside the COFF timestamp; their runner restores the normal
shim. Working artifacts are `build/rmg-multiply-rank-origin/`. The row's field
symbol has generated handle `0x333` at this checkpoint, while its original
eight-byte local has a different handle. Runtime pointers remain only guarded
selectors for these observations, not stable compiler identities.

The hash cases are directly readable in the pinned table at `0xdf00` /
`0xdee0` and the labeled `hashOperand` listing. Kinds 1–3 enter `0xd305`;
the row's category-4 field symbol uses the handle at symbol `+0x1c`, folds
its two 16-bit halves, and rotates that result left by five bits. Handle
`0x333` therefore gives `0x6660`. Kinds 5–6 enter `0xd2c9`: they combine the
folded displacement at operand `+0x24`, opcode minus `0x145`, and the base
operand hash shifted left by eight, retaining the low 16 bits.

Here the width base is a kind-2 operand with a category-3 symbol, handle
`0x41c`, and no definition link at the observation point. The category-3
case at `0xd365` hashes that handle shifted left by six. With width opcode
`0x14c` and zero displacement in this IR representation, its final hash is
`(7 + (0x41c << 14)) & 0xffff`, namely `7`. The corresponding values for
base handles ending in 1, 2 or 3 modulo four would be `0x4007`, `0x8007` or
`0xc007`. These formulas describe C2 symbol identities, not source names or
machine register numbers. They do not authorize manufacturing declarations
or changing compiler state to force a match. The remaining source question
is how the natural expression/temporary creation order produces those handles.

<!-- c2-role: function 0xd19e computeOperandRank -->
<!-- c2-role: function 0xd25d hashOperand -->
<!-- c2-role: site 0xcf2a storeRecomputedOperandRank -->

The width base's origin is now observed as well. A passive hook at `0x6ac8`,
after the call to `0x673f` and before `0x235b` constructs a kind-2 operand,
records the returned symbol and the original expression operands. At this
checkpoint, handle `0x41c` represents generic addition (`0x16d`) of the
original `this` symbol (handle 1) and constant `0xc`. It is the shared address
of `m_width`, first encountered in the opening `setTile` expansion, rather
than the symbol for `this` itself. Five observed requests reuse that symbol,
including the addresses feeding both residual products.

The immediate creation sequence includes address `point + 4` (`0x419`),
its loaded value (`0x41b`), address `this + 0xc` (`0x41c`), its loaded value
(`0x41e`), and their product (`0x41f`). These are observed generated handles,
not original source locals. The call at `0x11593` supplies the expression
opcode, type and operand list to `0x6ab4`; the latter obtains a symbol via
`0x673f` and creates its value operand via `0x235b`. The physical Ghidra entry
at `0x1158b` is only a fragment, so it is not assigned a whole-function role.

<!-- c2-role: function 0x6ab4 makeExpressionValueOperand -->
<!-- c2-role: function 0x673f getExpressionValueSymbol -->
<!-- c2-role: function 0x235b makeSymbolValueOperand -->
<!-- c2-role: site 0x6ac8 expressionValueSymbolReady -->

This trace checks the active function name, the returned symbol's readable
record and the observed handle range before recording it. It preserves the
entire object outside its timestamp and restores the normal shim in `finally`.
Artifacts are in `build/rmg-width-address-origin/`. Ordinary source controls
using a pointer cache alias, reversing the multiplication, or putting x first
in `setTile` leave all eight caller differences. Naming width changes the
entry product and distance-wrapper expansion, but leaves both residual
products row-first. Thus merely rewriting the setter expression has not
recovered the required natural symbol order.

The handle allocation explains another limit on that search. `0x64bb`
requests allocation kind `0xf` from `0x1da6`, then sets the returned record's
category byte to 3. The pinned dispatch tables at `0x226c` / `0x2254` send
kind `0xf` to `0x1eb4`, which consumes successive 84-byte records from the
arena at `0x9bc74`. This is a distinct path from the kind-3 free list at
`0x9bc60`; that free list must not be used to explain expression allocation.

`0x53f4` allocates a 12-byte header followed by 32 records. It preassigns their
handles at record offset `+0x1c`, incrementing `0x9bc4c` by 32 per arena. The
initialization at `0x1bcc6` zeroes that counter and creates four other arenas
before clearing the expression-arena pointer. Therefore allocations into a
different arena can change an expression handle's upper bits without changing
its low five bits. The slot within its own arena is the relevant local order;
total declarations or allocations across all pools are not an equivalent count.

A passive hook at `0x64c5` checks the active caller, readable arena bounds and
84-byte slot alignment before recording allocation. It confirms that the
current width address is slot 28 of the arena beginning at handle `0x400`:
handle `0x41c`. The named-width setter control instead creates that address at
slot 25, handle `0x419`. Its low-bit hash contribution changes from `7` to
`0x4007`, but the ordinary output still has both residual products row-first.
Both traces reproduce their respective complete ordinary-compiler objects
outside COFF timestamps, and the normal shim is restored. The artifacts are
`build/rmg-expression-arena-trace/` and `build/rmg-expression-arena-run.log`.

<!-- c2-role: function 0x64bb makeExpressionSymbol -->
<!-- c2-role: function 0x1da6 allocateSymbolRecord -->
<!-- c2-role: function 0x53f4 allocateSymbolArena -->
<!-- c2-role: function 0x1bcc6 initializeSymbolArenas -->
<!-- c2-role: global 0x9bc74 expressionSymbolArena -->
<!-- c2-role: global 0x9bc4c nextSymbolArenaHandle -->
<!-- c2-role: site 0x64c5 expressionSymbolAllocated -->

The distinction develops before that sort. After inlining, the two row reads
are indirect operands (kind 6). A later passive snapshot at `FUN_1070f1f0`
entry separates the first `FUN_1070f349` call from that follow-up: the row
operands are already kind 2 when the follow-up begins. The later pass
`FUN_107261bf` changes those to kind 1. Their
width operands remain indirect. These observations describe candidate C2
state, not the retail compiler's input or recovered point declarations.

<!-- c2-role: function 0x261bf promoteLocalOperands -->

A separate opcode write watchpoint finds the generic multiplication-to-native
rewrite at `0x2873b` (reported EIP `0x2873e`) in `FUN_10728610`. Its variable
32-bit multiplication arm selects `_imul2` without reversing the source list.
The later operand-constraint routine therefore receives the already ordered
operands. These phase and write-watchpoint traces each pass whole-object
identity against an unmodified compile outside the COFF timestamp. The Wine
watchpoints use a vectored single-step handler and two four-byte write slots;
the handler preserves last-error state and clears handled debug status. The
source-list watch disables each slot after native lowering replaces its list.
Scratch runners restore the normal compiler shim in `finally`.

<!-- c2-role: function 0x28610 lowerNativeOpcode -->
<!-- c2-role: site 0x2873b selectNativeMultiply -->

A **modified-compiler counterfactual**, kept outside matching, swaps only those
two source lists after expression optimization and before native lowering.
That produces all 1483 retail bytes, with all 61 named relocations independently
resolved. Compared with its unmodified control, the only section-data changes
are the eight `paintPoint` bytes; the corresponding COFF section-definition
checksum also changes. This proves that the two operand decisions suffice to
explain the residual. It does **not** establish a source reconstruction, and
the ordinary compiler's result remains 99.9204%, with eight raw differences.

Working artifacts are `build/rmg-multiply-phases/`,
`build/rmg-multiply-commute-watch/`, `build/rmg-multiply-watch/`, and the explicitly
separate `build/rmg-multiply-counterfactual/`. The first opcode-watch run selected
the entry variable product and a constant scale product; the later source-list
watch selects both residual products. Runtime addresses and ordinal positions
are observations of this checkpoint, not stable compiler interfaces.

The first residual's field fold is now traced directly. Its row operand comes
from a clone of an address of an eight-byte local aggregate. The clone routine
at `0x156f` allocates through `0x12f7`, using the kind-indexed size table at
`0xa0184`. A guarded watch
on that live clone catches `FUN_1070c6fd` replacing the aggregate symbol with
an offset-4 field symbol at instruction `0xc832` (reported EIP `0xc835`).
`FUN_10741ed0` then changes the operand's type at `0x41fb5` and calls
`FUN_1070fd9d`, which changes its kind from 3 to 2 at `0xfdaa` (reported EIP
`0xfdad`). Thus the observed chain is address-plus-field-offset folding,
dereference folding, then the second expression pass's operand sort. The
clone and field-watch runs both preserve whole-object identity. The artifacts
are `build/rmg-multiply-row-promotion/` and `build/rmg-multiply-row-watch/`.

<!-- c2-role: function 0x156f cloneOperand -->
<!-- c2-role: function 0x12f7 allocateOperand -->
<!-- c2-role: global 0xa0184 operandSizes -->
<!-- c2-role: function 0xc6fd foldAddressOffset -->
<!-- c2-role: site 0xc832 storeFieldSymbol -->
<!-- c2-role: function 0x41ed0 propagateDereference -->
<!-- c2-role: site 0x41fb5 setDereferencedType -->
<!-- c2-role: function 0xfd9d dereferenceOperand -->
<!-- c2-role: site 0xfdaa makeLocalValue -->

The address fold calls `0x37fc` to find or create the offset field symbol.
It is gated by the dword at `0xac128`. A cold block at `0x837d5`, reached
from C2's input-header decoder near `0x69616`, writes that flag after testing
bit 3 of a header byte. Its source option meaning is still unknown; the
label describes only the observed folding guard.

<!-- c2-role: function 0x37fc findOrCreateFieldSymbol -->
<!-- c2-role: global 0xac128 addressFoldDisabled -->
<!-- c2-role: site 0x837d5 disableAddressFold -->

Runtime pointers alone are insufficient to join these observations. The
instrumented DLL's layout can shift C2 allocations while the emitted object
remains identical, and allocations are also reused later in compilation.
An initial watch selected by a prior run's pointer failed its guard. The
successful watch locates the clone using the observed local symbol handle
and clone ordinal, then checks its live opcode, type and owner before arming.
Those selectors are still checkpoint-specific. Traces must establish the
allocation's identity and lifetime before attributing a later write to it.

An ordinary-compiler source control at this same checkpoint also rules out
splitting the cache calculation into assignments: initializing `index` from
width or row, applying `*=`, then adding x produces the same 1483-byte caller
and the same eight differences. The unmodified scratch control and both
variants resolve all 61 relocations in the raw verifier. These candidates
remain outside the matching objects; see `build/rmg-width-assignment-control/`.

The residual is now closed with ordinary VC6. `paintPoint` passes
`TRmgTerrainTile(m_paintTerrain, frame)` directly to `setTile`, and names the
direction-table element as `const TPoint& offset` before `point + offset`.
It retains the ordinary guard-return terrain predicate and the compound
grid-addition return. All 1483 retail bytes match, including 61 independently
resolved named relocations. No compiler-state mutation or inlining pragma is
part of this source.

The source fix has two measured effects. A passive hook at `0x64c5` now also
records the pending expression operands from `0x99620`. In the earlier
named-tile source, handles `0x40c` through `0x411` comprise three pairs of
opcode `0x165` / `0x14c` expressions. Their aggregate field records describe
regions `[4,12)`, `[8,12)` and `[9,12)` of the tile. These are observed compiler
regions, not a recovered name or complete meaning for opcode `0x165`. The
direct temporary removes those six entries from the prefix. The same width
address therefore receives handle `0x416` instead of `0x41c`. After the second
expression pass, both products have width rank `0x00018007` first and row
rank `0x00016660` second. The row still has handle `0x333`.

The temporary also lowers the caller's observed `cb` from 920 to 914. With
the guard predicate, that changes a nested tree-find expansion and gives the
inner three-argument `_Distance` wrapper a budget of 58 against its cost of
41. A comparison-return predicate restores the tree-find expansion but still
gives that wrapper budget 45, so it expands into the four-argument overload.
The named direction reference raises the caller to `cb=919`; with the guard
predicate the wrapper budget is 38 and it remains a call, as in retail. The
original `cb=920` and recovered `cb=919` sources share that decision. Exact
source recovery does not require reproducing the earlier candidate's total
cost or any aggregate compiler-node count.

The old source, direct temporary with either predicate, and final exact source
each pass whole-object identity between passive and ordinary compiles outside
the COFF timestamp. All runners restore the normal shim in `finally`.
Artifacts are `build/rmg-expression-prefix-trace/`,
`build/rmg-direct-tile-budget-trace/` and `build/rmg-direct-tile-exact-trace/`.
The prefix also supplies negative controls: reversing the constructor's first
two field stores leaves the same allocation prefix while changing emitted
entry bytes; an owned two-byte flip value changes the middle expressions but
still consumes six slots and leaves width at `0x41c`. Thus neither source
store order nor field grouping alone predicts the required operand rank.

<!-- c2-role: global 0x99620 expressionArguments -->

### 6o. Callee handles can reverse two calls in a comparison

The inlined `vector<hero>::operator=` in `placeCrossoverHeroes` compares
the source size with the destination size and then with its capacity.
Complete calls the source first in both comparisons (0x4873f2 and
0x487442). A different first use of the class template reverses both
pairs, including the registers in the comparisons, with all four calls
still present.

At C2.DLL 0x1070d376 the symbol case of `hashOperand` takes the dword
at symbol +0x28 and XORs the two halves. At 0x1070d393 the expression
case adds the low 16 bits of each child rank shifted left by the child
index modulo eight, then adds the opcode minus 0x145. The result wraps
at 16 bits. Here the callee is the unshifted child. The other terms
sum to 0x5169 for the source call and 0x77 for each destination call.
Those two sums are specific to these expressions.

The following four passive replays each reproduced the ordinary object
apart from its timestamp. In every comparison demand and cost tie at
8 and 6. The first two columns are the callee handles in `ilgl`. The
last three are the resulting low halves of the observed ranks.

| `size` | `capacity` | Source size | Destination size | Destination capacity |
| --- | --- | --- | --- | --- |
| 0x14ced | 0x14cdd | 0x9e55 | 0x4d63 | 0x4d53 |
| 0xf894 | 0xf884 | 0x49fd | 0xf90b | 0xf8fb |
| 0xe82b | 0xe81b | 0x3994 | 0xe8a2 | 0xe892 |
| 0x1055b | 0x1054b | 0x56c3 | 0x05d1 | 0x05c1 |

The higher rank goes first. Only the middle two rows wrap the source
sum, losing 16 bytes across the two comparisons. When the same receiver
changes position against two different getters, inspect the callee
handles as well as the receiver before changing the C++ expression.

## 7. Files

| path | role |
|---|---|
| `scripts/homm3/vc6/_regmodel.py` | the pure model (ranking, exclusions, first-fit, order solver) |
| `scripts/homm3/vc6/reg_model.py` | v1 guided sweep (`run_why`, unchanged default) + v2 model path (`run_model`, `--model`) |
| `scripts/homm3/vc6/ghidra_scripts/regasg_probe.py` | read-only dump/refs/bytes queries over the persisted C2 project |
| `build/re/vc6/raw/regasg/` | RE working data (gitignored) |

Follow-ups: land the assignment-order probes as
`b*` oracle cases + catalog rows (B1 gains its first standalone probe);
wire a `--model` flag into `homm3 vc6 why-reg`'s argparse; chase the
processing-order source in p2symtab.c (the C1 mechanism's last mile).


### Value-returning point addition and its argument lifetime

`ClipRmgBoundaryPoint` (0x53cac0, 614 bytes) reproduces retail's integer
clipping arithmetic with a preserved original point and a separate working
point. `clipped += delta * distance / divisor` gives 64.11% and a 0x24-byte
frame. Recovering `TPoint::operator+` and assigning the returned value gives
98.04%, the retail 0x1c-byte frame, and all 40 control-flow blocks. Keeping
`+=` with that same new header is byte-flat at 64.11%; an unused declaration
is not responsible for the improvement.

Putting each distance expression directly inside the product reaches
99.11%. The final maximum-Y multiply then identifies the addition argument:
`operator+(TPoint)` reaches 100%, while `operator+(const TPoint&)` leaves the
remaining register/scheduling difference. The subtraction operator's
argument convention is independently flat, so it retains its existing
const-reference declaration. Scalar operand reversal, named numerator or
bound values, and a member-wise scaling result are also flat at 99.11%.

The earlier argument-slot reading was insufficient: mutating the first
input and saving a copy reached 80.07%, while reusing the second input was
63.97%. Retail reuses dead parameter storage without requiring the source
to mutate that parameter. Recover the arithmetic operators and their
argument lifetimes before replacing a separate working value with an input.


### Separate object lifetimes can eliminate a by-value parameter copy

In `CreateRiver` (0x548df0), reusing the initial reset position for the
worklist position retains an extra predecessor snapshot and a 0xc8-byte
frame (71.86%). Giving the reset pass its own block and declaring a separate
worklist position later removes that snapshot and recovers retail's
0xbc-byte frame (71.47%). The queue insertion's distinct next-position copy
remains. Merely renaming the reset position without ending its scope leaves
the larger frame (71.31%).

The reset position's constructor is out of line and receives its address;
the later worklist position is populated by an inline copy. These controls
establish a useful lifetime hypothesis, not a recovered Dreamcast scope or
a proven internal optimizer mechanism. Changing the predecessor helper to
const-reference also removes the snapshot, but the neighboring road caller
independently preserves a by-value copy. Keep that shared interface and
investigate caller lifetimes before inferring argument conventions from
one optimized expansion. The higher score remains banked in MAX/history.

### Name the integer lookup result before its consumers

`HighScoreWindowHandler` (0x4ea1d0) reached 100% after restoring its source
helper boundaries, animation locals, and final dialog-exit flag. Dreamcast
hiscore.cpp:1165-1166 binds the frame value and creature-pointer slot before
the increment at 1168; explicit references preserve that evidence and prevent
the animation update/draw tail merging with the category tail. Restoring the
switch breaks feeding the final exit flag left 97.90124%, with all 47 CFG
blocks structurally exact.

`homm3 vc6 why-reg --model` isolated caller-saved register differences in the
reset arm's expanded `GetMonType` lookup. Binding its integer result to
`monsterType` before the object lookup produces retail's EAX result and reaches
100%. Binding the resulting `CObjectType*` instead is byte-identical to
97.90124%; the diagnostic's adjacent exit-store swap is also byte-neutral.
This is a concrete value/lifetime reconstruction, with no artificial calls,
declarations, or inline controls. The exact 1120-byte padded caller has SHA-256
`8406701804be9029cf749a7e0781812f2ad8063406a6c5594624730d54c1781c`.


### Check retained references before blaming register-order state

`SCampaign::save` (0x48ae90) had matching control flow and call order at
78.8074%, but retail kept each score record and each inner pool vector in EDI
across writes. Naming those references raised the score to 99.6062%. The
score reference alone reached 88.0368%; the pool references alone reached
85.4136%. The register-model diagnosis of permuted callee-saved roles did
not establish that source changes could not recover them.

Per-write scalar lifetimes let VC6 reuse the dead stream-parameter home for
byte, int, and short values. Combined with retail-proven short serialization
buffers and a shared outer counter, these reached 99.9858%. A short cast
assigned to an int buffer emitted `movsx`; an actual short local emitted
retail's `mov ax` and widened stack store. Five non-relocation bytes remain:
the frame size and four offsets of the artifact buffer. Additional loop/phase
scopes, word declaration hoists, and unsigned-short spelling were byte-flat.
The function's own comment records the controls; frame storage reuse is
still unresolved, so this is not a byte-exact result.

### Materialize call-argument values before diagnosing register rotation

`combatManager::markMoat` (0x421590) reached 100% by naming the moat damage
before each `get_loss_combat_value` call. Retail loads the defending town before
`killsOnly`; the local lets VC6 reproduce that scheduling and assign
estimate/attacks/hex to ESI/EDI/EBX. The inline table expression scored 79.9375%
with the same CFG. Caching only the town pointer reached 91.625%; changing the
index types or sharing the hex local was byte-flat. All thirteen retail CFG
blocks match after the damage local, and the exact padded 240-byte function
has SHA-256 `0db9e77505e353b05f2a08f719afd06ca5da16de4600205c4e0218c5323b6f55`.

`type_AI_spellcaster::get_protection_value` (0x4396e0) provides a second
control. Splitting mana-cost calculation from the comparison with current
mana reaches 94.5232%; materializing the complete base damage before
`modify_spell_damage` reaches 89.5106%. Together they reach 100%, restoring
retail's ESI spell-offset lifetime and its reloads of the army parameter.
Dreamcast ai_tactical.cpp:2035-2037 separates the mana-cost call and mana
read; the retail damage calculation precedes its argument loads. Restoring
`army::Is`, `SpellIsAvailable`, the const signature, and the ordinary
`get_duration` helper is byte-flat before these two statement changes.
The exact padded 704-byte function has SHA-256
`9c8c35382ab8b583231581f37408868f3409ae471d6f8b03eadcdc18ddff6fcf`.

### Inspect canonical return construction when the caller's late schedule differs

`connectJunctionEntrance` (0x5443a0) had all 40 CFG blocks aligned at
99.5699%. Its neighbour lookup loaded map height and multiplied by the level
register; retail copied the level register and multiplied by memory. The
lookup itself was not the source change needed. Constructing the ordinary
`TRmgVector::operator*` result with a default local and x/y member assignments
recovers the caller's schedule, while the retained 29-byte operator at
0x5fdcd0 remains exact. Its parameter and return ABI, definition visibility,
and every source call are unchanged.

A Voronoi source-family search found the return form; four reproduced controls
then isolated its effect from the unrelated `buildVertices` local lifetimes:

| Caller locals | Scale operator result | Vertices | Junction entrance |
| --- | --- | ---: | ---: |
| Original | Constructed temporary | 31.6268% | 99.5699% |
| Named radius / bound side references | Constructed temporary | 37.8873% | 99.5699% |
| Original | Named, assigned x/y | 31.6268% | 100% |
| Named radius / bound side references | Named, assigned x/y | 37.8873% | 100% |

Only the scale operator change is retained. The full build raises exactly one
score and leaves every other tracked function unchanged. The junction's three
vector-insertion relocation spellings remain the existing eight-byte-element
ICF aliases; their positions and overload arities do not change. This is not
evidence that arbitrary helper edits improve scheduling: it is a controlled
example where identical standalone code did not imply identical expansions.

### Float conversion parameter storage

`Bitmap16Bit::Colorize` (0x44e940) reaches 100% from 98.8301% when its
ordinary file-static `ftol` updates its by-value `double d` and reads that
parameter's low word, matching DC 0x50a9c lines 62–63 and the existing bitmap24
source. The invented result union caused eighteen separate inlined scratch
slots (0xcc frame); parameter ownership restores retail's 0x48 frame and
load/store order. Sixteen source states produce eight reproduced objects;
removing `__forceinline`, restoring plain pixel pointers, and moving the
zero-area check to an early return independently leave scores unchanged.

The corresponding bitmap24 helper (DC 0x525b4, lines 39–43) also needs no
`__forceinline` attribute. Its two-state declaration control produces one
reproduced code object: `adjustHSV` stays at 95.7470% and all seven exact
siblings hold. The remaining rectangle row-address calculation differs from
retail independently of the conversion helper's natural expansion.

### Field-bound references, scoped copies, and loop-variable reuse (addSite)

`TRmgVoronoi::addSite` (0x5fd790) closed from 97.6518% to 100% with every
call decision already matching; the last three residuals were frame and
register facts, each isolated by a single-axis control from a complete
64-state source family (2 x 4 x 4 x 2, all scored):

- **A reference bound to a member field loads it once; a by-value copy
  through an accessor is re-read from the object.** The segment predicate's
  line origin as `const TPoint& origin = edge->m_sitePosition;` loads
  `org.x` into ecx once and spills the derived `dx`/`dy` to
  [ebp-8]/[ebp-0xc] for the four products, as retail. `TPoint origin =
  edge->getSitePosition();` re-reads `[ebx]` for each use and keeps `dx` in
  a register; with the other three spellings exact it scores 90.3482%.
- **Two by-value copies in one scope allocate in a different order than
  two copies that die in turn.** The coincidence test as two scoped blocks,
  each copying one endpoint and comparing, reads eax/ecx then ecx/edx as
  retail; declaring both copies before one `||` condition keeps the same
  0x30 frame and swaps those registers over 14 rows (98.5536%). A single
  `||` over the accessor calls, or two bare `if`s, scores 93.7411%.
- **Assigning a call result back to the loop variable before deriving
  from it homes it differently from a named temporary.** `base =
  connectEdges(edge, base->getTwin()); edge = base->getPrevious();` homes
  `base` in [ebp-8] and the connected edge in the dead `zone` argument
  slot; a named `next` local in any assignment order shares `base`'s slot
  (90.6-90.9%).
- **Reading a site through `getTwin()->getSitePosition()` rather than
  `getOppositeSitePosition()`** in both suspect tests keeps `point.m_y` in
  EDI and `edge` in EBX; the composite accessor swaps them (93.7411%).

All four are byte-neutral in the helpers they touch and change no call
decision, so `predict-inline --trace` cannot see them; a family that holds
the inline state fixed and varies only lifetimes and access spellings is
the tool. None of these is a recovered Dreamcast scope: RMG has no
symbols, and the spellings are period-style guesses that VC6 confirms.

### Sprite crop accessors and widget extent lifetimes

`iconWidget::Draw` (0x4eab40) remains exact with its original `GetWidth`,
`GetHeight`, `GetCroppedWidth`, `GetCroppedX`, resource-type accessor and
bitmap drawing facades. Restoring those calls initially exposed a 99.3129%
sequence/frame-chain register difference in the creature crop arm. Ten
crop-expression/case-order states did not remove it. A follow-up of 56
unique source states produced twelve objects and ten reproduced elites;
reading the widget extents directly recovers 100%. Extra `boxWidth` and
`boxHeight` locals changed that schedule. The retained form also removes
an unnecessary sprite alias and preserves DC's plain/centered/creature
case order. No frame-pointer or bitmap-field copies are needed in the caller.

This is a caller value-lifetime result, not a reason to flatten the proven
accessors. Named crop-width/bounds values alone and sequential offset
accumulation are negative controls. The full checkpoint preserves all
other scores; the separate `DrawHero`/`GetHflip` Boolean and bitmap-facade
restoration has explicit caller inlining residuals in the hero-part renderers.

### Shared message tails determine status-register allocation

`textWidget::Main` (0x5bc440) reaches 100% from 98.4931% when the right/left
button-down branches share the message-id, widget-id and return tail.
Dreamcast textwdgt.cpp:180..188 places the qualifier/command and status/command
updates in separate arms, followed by those common statements at 191..194.
Duplicating the tail makes VC6 keep status in DX and the disabled flag in BL;
the shared source tail produces retail's BX/DL allocation and the subsequent
mouse-coordinate register choices. All 149 instructions then agree.

Eight source states isolate this change from the inactive-message branch order
and the button-up selected scope. All four with the common tail reproduce at
100%; all four with duplicated tails remain 98.4931%. The retained form also
restores those two positive source shapes. Earlier status-local and case-order
controls held the duplicated tail fixed, so their flat result did not establish
an allocator limit.

### Per-case state writes prevent false shared tails

`CombatOptionsWindowHandler` (0x46f7b0) closes at 100% after restoring its
command switch and the ownership of its preference writes. The inner switch
alone reaches 96.4205% from 85.9186%; a twelve-state dispatch/flag family
reproduces that result with either case order or byte/bool flags. The retained
case order follows Dreamcast's select-before-deselect source grouping.

The remaining case tails were merged because an earlier reconstruction moved
the window's `m_prefsChanged` store into `UpdateCombatOptions`. DC lines
605/606, 613/614 and 621/622 explicitly distinguish the local redraw flag
from the per-case window-member store. Retail corroborates those stores with
three different scratch-register reloads. Restoring them recovers all 63 CFG
blocks and the complete call sequence. The helper itself takes `int` and only
conditionally redraws, as DC 651..654 records; its ordinary definition after
the caller still auto-inlines correctly. The five mapping/highlight helpers
also remain exact after removing their unsupported `inline` keywords.

This was missing statement ownership, not an unreachable allocator state.
Changing only the final three call sites or flattening their highlight helpers
did not repair the shared-store model. Inspect the statements on both sides
of a helper boundary before attributing merged tails to compiler differences.

### Coordinate and helper result lifetimes can move constructor registers

`THighScoreWindow::THighScoreWindow` (0x4e9880) rises from 90.7049% to
99.9766% through two source changes: compute each icon's Y coordinate as
`26 + 50 * i`, and bind `GetMonType`'s signed-short table result to an `int`
before returning. The coordinate expression restores the complete setup and
control prefix, retained stack index, and EBX/ESI/EDI allocation. The helper
result then restores the lookup, argument and insertion registers while its
retained body and all 18 hiscore siblings remain exact. The one remaining
real instruction operand is the second score load's EAX/ECX SIB base/index
order. Two displayed `+2` table-result offsets resolve to retail's separately
named second column.

The 24-state button/row/helper family emits six objects and reproduces all six.
The coordinate change alone reaches 95.6792%. A 36-state icon/index/result
family emits 16 objects and reproduces ten elites, reaching 99.9766%. A further
24-state bank-access/result-declaration/prefix-postfix-increment family emits
one object and is flat. An absent named DC local does not rule out the int
result: the debug local roster is only a lower bound, and DC847 records the
result load.

Changing only the old loop bound to `i < 11` scores 86.4942%; moving its
increments into the body and changing the tested button-result lifetimes are
flat. A short helper result loses the exact retained body, and separate
row-index scopes stop at 99.9578%. No slot reference, allocation-result alias,
forced inlining or compiler-state padding is retained. Retail still carries a
Y induction register: optimized induction does not identify the source loop.

### Check overload selection before explaining register residuals

The combat cheat handler (0x472010) had the correct named spellbook constant
but constructed `{1,0}` instead of retail's `{0,-1}`. `ARTIFACT_SPELLBOOK`
was in the reconstruction's separate `EArtifactId` enum. Consequently VC6
selected `type_artifact(SpellID)` through the current `int` alias, rather
than `type_artifact(TArtifact)`. DC combatwindow.cpp:82 names the latter
constructor explicitly, and its enum corpus places eArtifactSpellbook in
TArtifact. The instruction diff exposed both wrong immediate stores even
though the control-flow skeleton agreed.

Consolidating the admitted artifact constants in `artifact_type.h` restores
that domain without importing artifact traits or STL into army-only consumers.
A full 95-TU rebuild improves the cheat handler from 89.4690% to 90.2966%,
restores exact `hero::equip_artifact` and `townManager::handle_mage_guild_click`,
and improves the adventure cheat, crossover-hero and combat-command callers.
No function score decreases. The spellbook caller bodies need no casts,
new constructor overloads, or field-by-field workaround.

The combat handler then still expanded string::_Tidy where retail calls it. An
18-state family tests direct/copy/converting TCheatCode construction, real
c_str input bindings and the code object's dispatch/function lifetime.
Three objects reproduce; direct and converting forms stay at 90.2966%,
while explicit temporary-copy construction falls to 83.6690/83.7034%.
All 24 combatwindow siblings remain exact. No family alternative is adopted.

The later shared cheat-marker recovery closes this residual. Mac preserves
the same complete game/campaign marking operation in both chat handlers and
the combat kill-side worker. Restoring `markGameAsCheated` after string
assignment reproduces the combat handler's 448-byte retail instruction stream
and the adventure handler's 1,491-byte stream. The former pointer alias is
unnecessary; the combat caller uses its original string reference and canonical
`getText` directly. See the inliner record for the measured budget and the
inferred shared boundary. The explicit artifact temporary and const-reference
grant interface remain intact.

### Exact functions do not establish the complete derived vtable

CCombatChatEdit previously derived directly from CChatEdit and duplicated
CGameChatEdit's activated field. Its tracked functions were exact, but its
vtable omitted two inherited slots. DC combatwindow.cpp:139 calls the
CGameChatEdit constructor, and retail vtable 0x63d4bc has 27 entries, with
CGameChatEdit::SendChatCleanup and activate at slots 25 and 26.

Restoring that base and keeping the single private class in combatwindow.cpp
preserves the 0x74 layout and all 24 exact functions. The ordinary forwarding
constructor still auto-inlines in TCombatWindow; its former explicit inline
keyword is unnecessary. The emitted vtable has the correct 108-byte extent
and the two inherited method relocations. Its deleting destructor uses a COFF
weak alias to the scalar wrapper, whose 33 bytes agree with retail outside the
two call operands. The existing external widget::on_sleep remains separately
documented in widget.h; function exactness does not close that missing body.

### Shared exit state and explicit dialog branches in the hall handler

THallWindow::WindowHandler at 0x461ab0 reached an apparent register-allocation
plateau at 93.6672%. DC castle.cpp supplies two missing source structures:
line 581 initializes the exit flag, line 829 assigns BuyBuild's result, and
877/880 test the flag and finish the message; lines 843..846 and 858..861
contain explicit quick-view if/else calls to NormalDialog in both resource
widget bands. Complete omits the older hall-page controls, but its retained
click paths support these same structures.

Restoring both structures reproduces all 0x767 admitted bytes, including the
three jump-table pools, outside identical relocation sites. All 74 data
references resolve correctly and all 14 control-flow references agree.
A 16-state family separates their effects: the shared exit flag with ternary
dialog arguments reaches 94.6181%; explicit dialog branches with early returns
reach 92.4342%; the joint source form reaches 100%. Native bool quickView
instead of int gives 95.8162% in the joint form. The two exact sibling helpers
and SetupCastle's 98.0447% remain unchanged.

This case makes a register-allocation diagnosis conditional on recovered
source control flow. Locally equivalent rewrites can erase distinct call
statements or a shared exit lifetime, and restoring one structure alone can
lower similarity even when the combined source is exact.

The shared message& declaration is now restored through CHeroWindowEx,
CAdvPopup and their overrides, including ExitDialog. DC window.cpp:1036 and
advmgr.cpp:11528/11539 prove the base declarations; the same message address
passes through retail slots 9/14 and the HandleMessage forwarder. All 41
implemented handlers preserve that reference parameter, with explicit address
arguments at the fifteen calls to remaining pointer-based helpers.

The 90-consumer full rebuild preserves every current score: 4058/4763 exact,
95.87% overall. All 152 normalized code objects are identical after the explicit
signature rename, and all 42 emitted vtables retain their bytes, extents and
method relocations. The raw herodefs object differs only in local BSS symbol
offsets; its instruction bytes and named references agree. Forty ledger names
migrate automatically. Three townmgr rows whose CUR already trailed MAX reset
MAX on the proven source edit; their 100% HIST remains preserved.

This closes the message-parameter audit finding. Other helper/platform review
leads and existing Clang coverage gaps remain explicit. The omitted DC page
controls and the renamed building-legality predicate are documented beside
the hall handler.

### String cleanup state distinguishes identical named call sequences

font::fillLinesVector at 0x4b5b90 calls `_Tidy` and `assign` both when a
string is constructed from an empty literal and when it is default-constructed
then assigned that literal. Those matching calls do not establish the source
lifetime. Retail marks the string live for EH cleanup at +0x3c, before scanning
the literal at +0x3f. Only default construction followed by assignment reproduces
that ordering; literal construction records the live state after assign.

The supported form raises 87.9484% to 88.6275%, preserving all fifteen exact
font siblings and drawBoundedString at 96.8123%. A 60-state family covers six
word-scan forms, five string constructions and two declaration orders; 42
objects are distinct and ten retained elites reproduce. The minimal winning
edit changes only string construction. A 64-state follow-up crosses five scalar
declaration lifetimes with the two string forms and yields only the original
two objects. Those scope alternatives provide no further improvement.

The function remains open: 52 candidate CFG blocks versus 49 retail blocks,
with scan-entry/backedge differences before the later space-count zero-store
and branch-threading difference. The old diagnosis attributing all residual
blocks to the zero store was too narrow. Equal named calls and a prominent
branch mismatch do not establish either source lifetime or the sole cause.

The accompanying field review restores myABC::abcB to unsigned int, as DC
fieldlist 0x2372/type 0x75 records. DrawCharacter's signed loop belongs to its
separately proven int width local, not to the table field. This type correction
preserves every font instruction and named relocation. The 65-consumer full
checkpoint also preserves all 151 other normalized code objects and every
other current score. Restored currX, iOrigPixelWidth and limit names close
the font local-name audit gaps; the documented highlighted bool discrepancy
and destructor audit coverage gap remain explicit.

### Distinct object identities can retain identical code and data

LossConditionStruct::CheckForDefeatedHeroLoss at 0x5f2a40 retained a mutable
hero alias and const_cast after hero::HasArtifact had recovered its const
member declaration. DC victorylossconditions.cpp:463 proves the const hero*
loser parameter. Using that parameter directly removes the obsolete cast
without importing the older port's entry guard or loss-state writes.

The legacy alias, const alias and direct parameter produce three reproducible
source-family object identities, all at 82.0170% with nineteen exact siblings.
Raw COFF review establishes a stronger result: all 76 code/data sections,
11,399 bytes and 385 relocation targets agree. Forty-seven references use
renumbered local labels or compiler temporaries; their section and offset
remain identical. Normalization derives different anonymous-data names from
those inputs, so the strict object identity distinguishes them despite no
machine-code change. Keep that distinction explicit when reporting search
diversity; do not treat identity counts alone as instruction-level variation
or alter matching normalization to erase the evidence.

The direct const parameter is retained for source fidelity. It does not
resolve the remaining switch-tail placement or seventeen-versus-nineteen
return discrepancy.

## Parameter writes can change empty-allocator scratch homes

`armyGroup::get_luck_description` at `0x44c1c0` previously used `[ebp+0xb]`
for its empty `allocator<char>` byte, while retail used `[ebp+0x13]`.
That difference did not prove a narrow `luck` parameter: Dreamcast records
`int luck`, and retail subtracts two from its full dword home at `[ebp+0x10]`.
The source instead subtracted two from `currentLuck`, whose retail home is
`[ebp+0x14]`. Correcting that semantic error also recovers both allocator
scratch loads without a signature change. The Clover Field arm then agrees
instruction for instruction; later string expansion differences remain.

The six-state negative-control family crosses both accumulator choices with
local, compound and explicit-assignment tail differences. It produces four
reproduced objects; all corrected forms score 82.5808%, compared with
82.5689% for the old behavior, preserving all 37 exact siblings. The native
`test_luck_description` checks 19,008 combinations and rejects subtracting
the terrain bonus from the computed luck. Inspect the operand's actual
updates before interpreting scratch homes as parameter-type evidence.

## Separate an index from the value it selects

`advManager::animate_move` at `0x480380` reaches 100% by preserving the
preference index separately from `walkSpeed`, then assigning the pixel step
before the delay. Dreamcast lines 520/521 attribute those two table loads;
522 divides 32 by the step. The pinned table contents confirm which load
selects pixels and which selects milliseconds. VC6 schedules the delay load
first, yet the source order selects EDI for the pixel step and restores the
following division, spill and scroll-origin load sequence.

Fifteen index/timer-lifetime states produce three reproduced objects. A
separate index with delay-first stays at 97.7237%; a late snapshot of the
reused `walkSpeed` index with pixels-first falls to 95.6513%. All three timer
lifetimes are neutral. The extra index is an evidence-supported source
hypothesis; it is not a recovered named Dreamcast local. All other cursor
scores hold. The two `startVals+4` operands resolve to retail's separately
labelled `const_23d6f4`; they do not represent different table elements.

### Output temporaries bound through VC6's reference extension

A short output lifetime can come from a temporary argument to a mutable
reference parameter. VC6 accepts `map->getSize(TRmgGridPoint())`; the returned
reference can then be copied before the full expression ends. This is a
Microsoft extension, not standard C++ reference binding. Keep the actual
output-reference ABI instead of replacing it with a hidden value result.

The terrain painter constructor at `0x5b45f0` proves the distinction together
with both map adapters. An ordinary value-query helper preserves the ABI but
scores 93.0418%: it consumes 45 inline-budget units, leaving only 1 for the
shrinking path's `vector::size()` (cost 42). Passing the temporary directly
restores all 621 bytes, 16 direct calls and the virtual call. A default output
argument reproduces the same constructor; all seven header consumers retain
their scores. The four differently named folded STL callees also match their
retail bodies. This explains the temporary lifetime without a caller block
or a separate convenience helper. It does not prove whether the original
source supplied the temporary explicitly or through a default argument.

### Stack-slot sharing has a separate interference graph

<!-- c2-role: function 0x31ef3 ColorStackLocals -->
<!-- c2-role: function 0x322b9 IndexStackLocals -->
<!-- c2-role: function 0x49846 AssignStackBins -->
<!-- c2-role: function 0x49d15 FindOrCreateStackBin -->

These are inferred roles in the pinned SP3 binary, not recovered compiler
symbol names. `ColorStackLocals` collects stack-resident values, builds their
interference sets, and calls `AssignStackBins`. The general bin search checks
size and interference before combining values into shared storage. This is a
separate operation from choosing EAX/ECX/EDX/ESI/EDI for register live ranges;
register-assignment traces alone cannot explain a frame-size difference.

A passive trace of `recalcLineShape` (0x4f9f00) observes 13 stack values
placed in 12 bins. Caller `oldType` and the inlined selector's `pattern` are
both four-byte values; the compiler puts them in one bin and assigns each
owner offset -0xc. Every other bin has one member. Retail keeps the terrain
at -0xc and the selector output at -0x10, accounting for the 0x58 versus
0x5c frame. The scalar-return reconstruction therefore has an actual sharing
difference, rather than an unexplained padding requirement. Caller const/ref
bindings and an ordinary output-reference terrain getter do not resolve it.

Three passive sites expose the stages: 0x31f24 after indexing, 0x49a44 before
assigning homes, and 0x32014 before freeing the temporary sets. Their pinned
bytes are `8bd8a16cc07a10`, `8b44241c85c0`, and `a10cf27910`. Variable records
are indexed through 0x9f218, with count at 0x9f20c; bin records are five dwords
under 0x9f228, with count at 0x9f224. The final assignment walk consumes bin
membership, so empty sets observed afterward do not mean no sharing occurred.
The private capture/replay preserved all 77,868 object bytes outside the COFF
timestamp, replayed overwritten instructions and flags, and restored its clean
shim. This validates this observation, not a complete stack-allocator model.

### The last-created memory local does not join an earlier bin

`MainMenuHandler` (0x4fb710) builds one `format_string` temporary in each arm
of an if/else. Retail keeps both at `[ebp-0x20]` (frame 0x14) and drops the
inlined destructor's three `_Tidy` zeroing stores in both arms. The same
source compiled here gave two slots (frame 0x24), kept the zeroing stores of
the arm that is laid out first, and cached zero in ESI for them. Thirty
source shapes measured on that function give one rule:

* With N class temporaries of one size, the first N-1 in source order share
  one bin and the last one gets its own. Two arms: no sharing. An
  if / else-if / else chain or three sequential `if`s: the first two share.
  Four arms: the first three share. Which arm calls which overload, braces,
  named `std::string` locals, a `switch`, a ternary and else-if nesting do
  not change this.
* Any later local that reaches C2 as a stack-memory symbol lets all N share:
  another class temporary, a `RECT` filled through its address (the frame
  grows by its own 16 bytes only), an `auto_ptr` (promoted to registers, so
  the frame stays 0x14), or a later scalar local whose address is taken once
  (a pointer or reference bound to it; the scalar is promoted again and no
  code changes). With such a local the function is 100%.
* These do not count: an unused local of any type, a function-local static,
  a later byte flag that is only spilled, and the address of a local
  declared before the temporaries.

The last stack symbol stayed separate in all these examples. An output
argument, an inline helper with a reference parameter or a small aggregate
after the two arms can change the allocation. The stack layout alone
does not establish which construct the authors used.

Chinese SoD 3.1 stores the return value of `findWidget` at 0x5a14fb
and compares it directly at 0x5a1501. English SoD 3.0, 3.1 and 3.2 have
Complete's smaller frame. The Complete reconstruction still uses the
flagged `hoverRef` binding to reproduce it. A direct comparison gives
the same two-slot object with a const hover ID, a widget declared in the
condition, const CD string pointers or a postfix increment. The three
other game prefix profiles (`/YX`, forced library headers, or both)
also produced the same handler. The Mac generic warning has no second
formatted string, so the Mac frame cannot settle the Windows allocation.

The same probe leaves `match_puzzle` (0x52cf10, frame 0x80 against 0x84)
unchanged. Its unshared pair consists of an inlined `max` argument copy
and a later bitfield scratch.

### x87 rounding temporaries: retail's rare shared bin

#### Parentheses on floating operands (2026-12-18)

VC6 SP3 preserves grouping around a floating conversion. Try these
expressions as the right side of `*out = ...` in
`void f(long a, long b, double *out)`, once at `/O2 /Ob2 /Oy- /Op /Gr`
and once at `/Od /ZI` without `/Op`. With `A` standing for
`static_cast<double>(a)` and `B` for `static_cast<double>(b)`, the
parentheses below surround the **entire cast expression**. Ignore the
final store to `*out`.

| Expression | Complete flags | SoD 3.1 debug flags |
| --- | --- | --- |
| `A / b` or `A / B` | `fild fstp fild fstp fld fdiv` | `fild fidiv` |
| `(A) / b` or `(A) / B` | `fild fstp fld fild fstp fdiv` | `fild fidiv` |
| `A / (B)` | `fild fstp fild fstp fld fdivr` | `fild fild fdivp` |
| `(A) / (B)` | `fild fstp fld fild fstp fdiv` | `fild fild fdivp` |

Grouping the dividend makes VC6 reload it before converting the divisor.
Grouping a converted divisor prevents `fidiv` folding at `/Od`.
Parentheses around the integer `b` alone have no effect. The same
distinction holds with C casts, with `float` throughout and with
`a + b` as the integer dividend.

Complete's qword conversion slots establish double precision in
`get_frenzy_value` and `GetTurnAIVars`. Dreamcast records `double increase`
in the former. The latter stores the result into a float. Both use
`(A) / b`, matching SoD 3.1 at 0x470d94 and 0x5e87a1 and restoring
Complete from 98.98% and 97.87% respectively. The instructions distinguish
neither C casts from `static_cast` nor signed `long` from signed `int`.
`CombatMonsterEvent` also uses `(A) / b`, matching the double ratio
recorded in Dreamcast and the direct division at Mac 0xb95e8.
`CheckSetMouseDirection`, `ResetBoltAngle`, `SetupPuzzlePieces`,
`AICheckRetreat` and both steps in `army::Fly` use `(A) / (B)` with
floats. No check or helper is required. In `AICheckRetreat` this keeps
Complete's earlier `imul eax, [edi+0x64]` at the normal compiler phase.
The SoD 3.1 /Od body matches across all 1,745 bytes after relocation masking.

#### Earlier probes

Under `/Op`, `float(a) / float(b)` rounds each integer conversion through a
stack slot. A census of the retail image finds the
`fild/fstp X; fld X; fild/fstp X; fdiv X` order at only three sites (0x474ae4
`checkSetMouseDirection`, 0x4baf71 `SetupPuzzlePieces`, 0x5a52d7
`ResetBoltAngle`); `CombatMonsterEvent` (0x4ac580) has the double-precision
form. Thirty other conversion pairs use VC6's ordinary order, where both
conversions precede the load. In each interleaved site the divisor's
rounding temporary shares the dividend's bin, so the dividend must be loaded
before that slot is overwritten. Our compiles round the divisor in place
instead. Standalone probes (`build/p_fdiv`) also keep the ordinary order for
casts and implicit conversions, named, hoisted and scoped components,
compound division, inline float/int helpers, a float parameter or member
dividend, reordered `abs` and guards, and `/G3`-`/G6`, `/Ox`, `/Oa`, `/Ow`
and `/Oi-`. Only a `volatile` dividend or a float/double operand mix
interleaves, and neither matches retail's dword divisor. Treat this as one
open stack-bin difference across those four functions rather than four
spelling problems.

`get_frenzy_value` (0x4375d0) is a fifth site, in double precision like
`CombatMonsterEvent`. An assignment expression as the dividend,
`quotient = (numerator = double(a)) / b`, also interleaves and reproduces
all five bodies exactly, because the assignment's value is loaded before the
divisor is converted. Like the `volatile` dividend it pins the load from the
source and is no developer spelling, so neither is kept: the three functions
that used the assignment expression carry the ordinary division again
(`CombatMonsterEvent` 99.2966%, `ResetBoltAngle` 98.7602%, `get_frenzy_value`
98.9849%). In `CombatMonsterEvent` eighteen ordinary spellings all score
that same 99.2966%: explicit and implicit casts, split and compound division,
named numerator and denominator locals, an int first statement, and ten
calls of eight inline conversion, division and setter helpers (by value, by
reference, and returning the assigned reference).

`philAI::GetTurnAIVars` (0x527960) is a sixth site and narrows the cause.
Its dividend and divisor temporaries do not share a bin (`fstp qword
[ebp-8]; fld qword [ebp-8]; fild [ebp-0xc]; fstp qword [ebp-0x10]; fdiv
qword [ebp-0x10]`), so slot reuse follows from the order and does not force
it. The interleaved order appears whenever the dividend is not a bare
rounded conversion at the moment the division is ordered, even when the
wrapper later folds away: `total + 0.0`, `total - 0.0`, `total / 1.0`,
`(0, double(total))` and a zero-initialized double local added to the total
all give retail's bytes there, as the embedded assignment does. `1.0 *
total`, unary plus, double negation, `double(double(total))`, a `long
double` operand, a bound const reference and a named double numerator keep
the ordinary order. The developer spelling that leaves such a node is still
unknown; none of the folding forms is kept in source.
`combatManager::AICheckRetreat` (0x41e570) ends on a seventh site, in single
precision: `float(fightValues[side]) / float(fightValues[0] +
fightValues[1])` (Dreamcast ai.cpp:324, one statement).

A helper with an identity parameter reproduces every site, and native
evidence rules it out (2026-12-06). `ratio(num, den, offset)` returning
`(num + offset) / den`, called with offset 0, is exact inline or ordinary,
with explicit or default arguments and double, float, int or templated
parameters: `GetTurnAIVars`, `SetupPuzzlePieces` and
`CheckSetMouseDirection` (with the conversions as direct arguments, not
the named float components) reach 100%, and `AICheckRetreat` reaches 99.98%
(its multiply residual remains; with that recovered, 100% on 2026-12-11). It also keeps the three assignment-form
sites exact. `num - base` with 0 and `num / scale` with 1 behave
identically. A weight (`num * 1.0`), a trailing `/ 1.0` and an offset added
in integer arithmetic before the conversion keep the ordinary order. The
pinned CodeWarrior keeps those identity operations as a real fadd, fsub or
fdiv, but all seven retail Mac bodies contain only the two conversions and
one fdiv. Dreamcast has no inline residue at its six sites either.
The former `quotient` template relied on this zero-offset effect.

The Chinese SoD 3.1 debug build narrows the spelling (2026-12-13). It
expands nothing, and `SetupPuzzlePieces` (0x53d5fc) has no call at the
division: it loads both conversions and divides (`fild; fild; fdivp`).
VC6 `/Od` folds a bare `float(a) / float(b)` into `fild; fidiv`, emits
every identity operation (`+ 0.0`, `- 0.0`, `/ 1.0`) as an instruction and
calls an inline helper. One form gives both builds' bytes: each operand as
the right side of a comma expression whose left side compiles to nothing,
`(X, float(a)) / (X, float(b))`. The dividend's comma gives retail's
interleaved order under `/O2 /Op`; the divisor's comma stops the `fidiv`
fold under `/Od`. A comma around the whole division, or inside the casts,
changes neither build. The former `checked_quotient` macro placed a
compiled-out assertion before each operand. That form cost
`AICheckRetreat` its register choice on the fight-value multiply (99.56%).
Grouping the floating operands directly gives the same division instructions
without either assertion and retains the multiply from memory.

### Stack-bin priorities have unstable ties

For frames exceeding 128 bytes, the pinned backend sorts the movable stack
bins at `0x5ac90`. Each key is `floor(1000 * countedReferences / size)`;
`0x5acdd..0x5ad09` computes and compares those keys. Its middle-pivot
partition moves only strictly higher keys before the pivot, so equal-priority
bins are not stable. Declaration order alone does not control final homes.

A passive `connectZones` (`0x543240`) capture preserves all 304,652 object
bytes outside the COFF timestamp and reproduces the matching function body.
Its 31 stack values form 19 bins. The map-item pointer has twelve counted
references and size four; three default-allocator temporaries share a one-byte
bin with three references. Both keys are 3000. The allocator bin sorts first,
placing its byte at `-0x19` and the pointer at `-0x20`; retail reverses those
homes (`-0x1d` and `-0x1c`). All other stack homes and the 96-block instruction
and branch structure agree; the measured match is 99.9779%. Strict relocation
comparison still flags the pointer-vector insert versus retail's int-vector
label, alongside data-label differences ignored by the score.

This explained the residual, not the missing original source. Earlier pointer
declarations, existing origin accessors, equivalent clearing loops, index
signedness and returned-coordinate ownership do not remove it. Do not add
padding, artificial scopes or otherwise unnecessary references to change a
bin's priority. Recover actual lifetimes and data flow; the sort is a diagnostic
model, not a substitute for source evidence.

Sharing `connectionIndex` across both zone passes resolves the tie and reaches
100%. The second pass resets that same index, scans past connected records and
resumes from the first unconnected record. The 24-state cursor/record-lifetime
family reproduces the exact candidate independently; borrowed cell-record
references do not help. A separate 30-state pass-cursor family confirms that
splitting the map cursor or the object position does not fix this residual.
No extra operation, artificial scope or compiler pin is needed.

### One counter for two loops changes the bins (2026-12-06)

`type_AI_player::calculate_demand` (0x428740, frame 0x4c, so no priority
sort) differed from retail in four spill homes (the town counter, the town,
the building and `this` rotated) and, as a consequence, in which operand of
a 64-bit mask test was loaded first; no spelling of the test moved it. The
building pass and the dwelling pass each declared their own town counter.
With one counter for both passes the homes, the mask test and the whole
body are retail's (99.67 -> 100%): one symbol's range then covers both
loops and everything between them, so the vector-fill counter and the
later loop locals can no longer join its bin and take the bins retail
gives them. Fifty sharing patterns were compiled (three town counters,
three town pointers, five resource counters); every exact one shares the
building and dwelling counters. Read a rotation of spill homes among loop
locals as "these loops share a variable, or do not", before reading it as
declaration order.

### Direct- and copy-initialization of point locals (2026-12-06)

Copy-initializing a local from an expression of its own type is byte-flat
against direct initialization: seventeen position, point, vector and bounds
locals across thirteen map-editor RMG functions (`T x = expr;` against
`T x(expr);`) gave the same objects. A converting initialization does not:
`TTilePoint nearby = TPoint<int>(...) + offset;` and `TTilePoint
nearby(TPoint<int>(...) + offset);` in the game's `_placeTile` differ by
four cb in the caller and two inline sites, enough to move a nested
inline decision (rmg_terrain.cpp has the budget arithmetic). Read a register
change that follows such a spelling as an inline-budget effect first.

### A static pointer keeps an inline `this` copy apart (2026-12-06)

`THeroScreenWindow::WindowHandler` (0x4dd2d0) calls small `hero` inlines
(`rotate_backpack_left/right`, the disassembly loop) on the hero-screen
pointer. Retail loads the pointer, copies it to a second register and a
frame home (`mov ebx,edx; mov [ebp+8],ebx`) and uses the copy for the
final stores; with the pointer an external global our compile coalesced
the copy with the load. Declared `static` in hero.cpp the copy stays, as
the storage-class rule in
[3b](#static-storage-class-can-prevent-propagation-2026-09-07) predicts,
and the function goes from 98.32 to 99.99%. The supporting facts are
independent of the score: every retail reference to the datum lies in
hero.obj, and Dreamcast's bodies name their other globals but not this
one. A sweep of every other single-unit global in twenty game units found
no second case; where a linkage change does move an unrelated body
(`g_tradeRatio` in tradpost, `overWin` in overview) it also moves others
or contradicts a Dreamcast external name, and is symbol-table state.

### Attribute register priorities to actual live ranges

A passive trace of `TRmgTerrainPainter::repairTerrainPoint` (0x5b5440)
identifies the painter receiver as the priority-265 group assigned ESI.
The priority-248 group assigned EDI is the final gap-painting direction
(candidate +0x593..+0x5e3), not an early coordinate temporary. Earlier
coordinate captures are separate priority-56 groups. Several distinct values
therefore occupy the register opposite the painter; this is not one
whole-function point variable whose declaration merely needs moving.

At global assignment the painter is processed first, with zero costs for
eligible callee-save registers, and takes ESI. The final direction then has
ESI excluded and takes EDI. Accumulation tracing accounts for the painter's
priority as 464 positive contributions minus 199 live-through penalties;
the direction has 248 positive contributions and no such penalties. Loop
weighting contributes to these costs. This supports investigating actual
use/interference and helper boundaries, not renaming or padding locals.
It does not establish the original retail compiler's intermediate state.

The decision/rewrite sites are C2 RVAs 0x24754 and 0x32526; priority sites
are 0x22d4c, 0x22d6b and 0x22d99. Capture/replay preserves all 77,868 object
bytes outside the COFF timestamp and restores the private clean shim.
The trace records 57 decisions, 302 rewrites and 1,237 priority events.
It accounts for these two priorities and 48 of 57 groups overall; nine
have intervening changes outside these sites, so this is not a complete
allocator replay.

A separate final painting iterator is neutral at MAX 99.1821%. Minimum-gap
and paint-neighbour helpers, and borrowing the coordinate offset, all produce
the same alternative function bytes at 98.2293%; they rotate final-block
scratch registers without correcting the global ESI/EDI roles. Treat these
as one backend outcome, not independent evidence for each source model.

## Recover shared state before treating register swaps as allocator noise

`BinkManager::PlayBink` (`0x44dd20`) reaches 100% after restoring the
48-byte `BinkManagerStruct`, its namespace-global `playingBINK` object, and its
`unsigned short* screen` member. Dreamcast's member/global records prove
this layout; retail's field accesses and campaign-preview copies corroborate
it. The reconstruction had represented the twelve members as separate
extern globals and the screen as a byte pointer.

With sound enabled before dimension snapshots and global coordinates stored
before redraw locals, the fragmented model reaches 98.3721%. Both setup
branches keep X/Y in the opposite EAX/ECX roles from retail, and the final
bitmap-address additions differ. Scalar/POINT positions, named byte offsets,
canonical bitmap accessor variants and message lifetimes do not close that
gap. The combined canonical aggregate and typed `getMap` assignment do:
all 30 playback blocks and 15 calls agree after fresh delinking. This is a
measured combined source model, not an isolated claim about which type or
alias-analysis rule decides register allocation. Preserve the same aggregate
in consumers and saved state instead of introducing aliases to its fields.

## Linkage and inline accessors change argument load order

`TPannerCtrl::relayEvent` (h3maped `0x493a8d`) loads the timer ID and
interval into EAX/ECX before its try block's `SetTimer` pushes, with the null
callback in EDX. While both settings were file-static globals, VC6 pushed them
straight from memory and kept the zero in EAX (94.89%). Giving the same two
definitions external linkage reproduces the register loads and the late EH
state store (100%). Check a TU-local global's linkage before treating such a
load schedule as register noise.

`TMapEditWnd::_drawMap` (h3maped `0x46b686`) shows the same effect for an
inline accessor. Retail loads `rect.top` before the pixel base for each tile
layer's destination row. The pasted expression
`(uword*)((ubyte*)getPixels() + top * getPitch()) + left` loads the base
first, and regrouping it is byte-identical. The row accessor
`TBitmapBase::getLine(y)` binds the argument before its body and raises the
function from 89.87% to 97.58% (100% with its remaining source facts).

## Separate nested argument evaluation before diagnosing a register wall

`TMultiPlayerWindow::OnSearch` (`0x511660`) reaches 100% from 89.8072%
by staging the first session in a named local:

```cpp
CDPlaySession* session = m_sessions->get(0);
if (!JoinSession(session, 0)) {
```

The nested spelling prepares JoinSession's null password before calling
`get(0)`. Retail completes `get(0)` first, then pushes the password and
returned session. The sibling modem/direct join flows also use a session
local. A controlled two-source comparison reproduced both objects; the
ordinary targeted build confirmed all 51 multiplayer-window functions exact.
The negative failure guard and saved-error lifetime remain unchanged.

This small source-order correction also restores EDI=`this`, ESI=`-1`,
the smaller frame and four return paths. The previous model called the
ESI/EDI swap a source-local impossibility caused by C1 handle state. A passive
allocator trace, verified byte-identical apart from the COFF timestamp,
instead observed the saved error receiving ESI at priority 40, the cached
`-1` receiving EDI at priority -65, and `this` receiving ESI at priority -89
in the mismatching source. These are interacting live ranges, not proof that
the declaration order of `this` makes a source correction impossible.

An independently identity-checked inline trace also disproved the old
all-destructors-retained diagnosis: both versions expand the first two
`CMPInputDlg` destructors and retain the last three. Missing late call sites
in the mismatching object were merged cleanup paths. Check argument staging
and actual pass decisions before treating aggregate call counts or a
register-role heuristic as a causal explanation.

## Network interface recovery: reference freshness and one header-order effect

The first split of PR #218 reported six fewer exact CUR rows. Inspection
separated two causes; treating all six as VC6 scheduling noise was incorrect.
The committed MAX/HIST columns remained 100% for all six throughout.

Five rows (`basic_string::_Copy` in adventuremapwindow,
`advManager::ReceiveHeroTownData`, and the window manager's `DoDialog`,
`DoDialogDraw` and `DoQuickView`) had matching instructions and one unresolved
exception-handler reference each. Their consumers had been recompiled after
retail target generation. Refreshing those targets from the current objects
restored all five to 100% without a source edit. A header-recovery validation
must refresh the affected consumers' targets after recompiling them, as well
as the TUs that own renamed public symbols.

`CEnterNameEdit::OnKillFocus` (`0x57cee0`) had a real difference: the inlined
`OnEnter` expansion exchanged the stack slots for `this` and the player index,
then reloaded EDI/ESI in the opposite order after `WritePrefs`. Calls and
references agreed. Dreamcast lines 1831 and 1833 prove the existing two calls;
Mac also supports the `OnEnter` expansion followed by the base focus handler.
No function-body or helper change was warranted. The Dreamcast audit checked
these anchors but reported a pre-existing Clang `std::min` coverage error.

Moving the TU's own `singleselectionwindow.h` include before its
implementation-only library headers restored 100%. Moving the SDK imports
before `array.h`, omitting the redundant direct `dplay.h` import (already
included by `dplobby.h`), and moving `prefs.h` into the game-header group were
flat controls and were discarded. The retained include order is an ordinary
header arrangement with a measured retail match, not proof of unique original
include order. The full Windows comparison against the initial interface
commit reports six CUR improvements, no regressions and 4,824 unchanged rows.

The final CodeWarrior check scores 49 available pairs in the affected TU
(20 exact); all 41 previously banked available pairs retain availability
and scores. This is supporting source evidence, not a new Mac matching goal.
