# The compiler state oracle

`homm3 vc6 states` answers one question for one function: is there a
compiler state, reachable only indirectly from the source, in which VC6
emits retail's bytes, and what would the source have to do to reach it?
It replaces searching by editing shared headers and includes: the compiler
is patched to sit in each state, the function is scored in each, and only
then is a natural source change looked for.

```sh
homm3 vc6 states 0x004eb730                          # game: initialize_game_data
homm3 --image h3ccmped vc6 states GameMapHeader --fn 0x00422b70
homm3 --image h3ccmped vc6 states GameMapHeader --fn 0x00422b70 \
    --knob rotate,color,priority --with cb=1418     # knobs compose
homm3 --image h3ccmped vc6 states 0x00408dd0 --knob color,priority --prio-sweep 17:-4:8
homm3 --image h3ccmped vc6 states MemoryDC --knob heap --watch CGdiObject
```

The report lists, per knob, the score (the build's objdiff percentage,
`unstable_state.score_object`) of every state probed, the windows that give
100%, and a `[reach]` line. Every report is kept as
`build/vc6/states/<unit>/<hash>/states.json` (`--json` prints it).

**Patched output is diagnostic only.** No object a knob produced is scored
into the ledger, banked or committed. A state names what the compiler
needs; the source change that reaches it has to be natural and carry
structural evidence (native declarations, owner headers, retail objects and
paths). Padding, a header split, a moved declaration or a reshuffled file
made only to reach the state is not recovered source; say so when it is
the only route.

## How it runs

The unit's front end runs once (`/d1il`, as `compile-m` and `force` do);
every C2 knob replays that frozen IL through the inline-trace shim
(`shim/inline_trace.c`, [shim](shim.md)) with one input set, in parallel
slots (`--jobs`). The plain replay is scored first, and the shim with no
knob set must give the same function bytes (inertness gate); every replay
must log the function's `main` line, so a probe that ran on the hook-free
shim fails instead of reporting a flat sweep. Scores are cached per
distinct assembly. `--with NAME=VALUE` fixes a state under every probe:
`cb=N`, `handles=[H0HEX:]K`, `phase=P`, `rotate=N:D,...`, `reg=K:R,...`,
`prio=HANDLEHEX:DELTA,...`.

## Knobs

| knob | what is set | shim input | what it asks of the source |
|---|---|---|---|
| `handles` | IL handle shift k = 0..63, uniform (`1:k`, a top-of-unit insert) and positional (`h0:k`: k more handles before the first handle of each later cluster of the function's relevant data handles) | `HOMM3_VC6_HANDLE_SHIFT`, gl high-water +k | "+a..+b handles (mod 64) before X" ([handle period](handle-period.md)) |
| `phase` | the leftover phase flag 0/1 | `HOMM3_VC6_PHASE` | the previous function compiled ([phase flag](phase-flag.md)) |
| `inline` | the traced budget replay's root-cost windows and the solver's one/two-edit fits (free sites at a position), then real C2 at the window edges and middle | `HOMM3_VC6_CB_SET="*root*=N"` | "root cost lo..hi" or "k free sites after X" ([inline solver](inline-solver.md)) |
| `rotate` | before scratch request n, the EAX/ECX/EDX cursor advanced 1 or 2 steps | `HOMM3_VC6_ROTATE="n:d"` (new hook at C2 `0x332d5`) | "one more / one fewer rotating request before request n" ([regalloc](regalloc.md) 3a) |
| `color` | each global coloring decision forced to its next eligible register, then the improving ones together | `HOMM3_VC6_REG_FORCE` ([color-trace](regalloc.md#tracing-it-homm3-vc6-color-trace-2026-12-07)) | which group must be colored before which |
| `priority` | the priority of a coloring group raised or lowered by what an improving alternative needs; C2 then orders and colors itself | `HOMM3_VC6_PRIO_ADD="handle:delta"` (new hook after the priority pass, C2 `0x2d4cc`) | "group hN needs priority >= P" ([regalloc](regalloc.md) 3b, `color-trace --priority` for the block terms) |
| `bins` | stack-slot bins: one back-end symbol moved to the head of the list AssignStackBins walks, so it picks its bin first; two movable bins exchanged before homes are given; then the improving ones in pairs | `HOMM3_VC6_BIN_FIRST="handlehex,..."`, `HOMM3_VC6_BIN_SWAP="i:j,..."` (hooks at C2 `0x49846` and `0x49a68`); `HOMM3_VC6_BIN_TRACE` logs the list and the bins | "value X must choose its stack bin before Y" (membership) or "bin i before bin j" (home order; the sort's key or tie) ([regalloc](regalloc.md), "Stack-bin priorities have unstable ties") |
| `addr` | the base and index operands of one scale-1 `[base + index]` address exchanged as the tuple is formed, each address alone, then improving pairs | `HOMM3_VC6_ADDR_SWAP="n,..."` (hooks at the four 0x14d tuple stores `0x31929`, `0x5332a`, `0x7a7a4`, `0x7a98d`); `HOMM3_VC6_ADDR_TRACE` logs each address with its operands' handles | "address n is formed with its operands the other way round" ([regalloc](regalloc.md) 6a/6b) |
| `linkage` | each data symbol the function addresses compiled with the other storage class (a file static as an external definition, an external as a file static), every function of the unit scored for collateral, then the improving flips in pairs | the gl record's storage varint (1 external definition, 2 external reference, 4 file static), edited in the frozen capture; `--with linkage=SYMBOL:extern\|ref\|static`, `--with rename=OLD:NEW` | "X is a file static / an external" (native evidence decides; the [linkage](#linkage-2026-12-10-lane-mk) section) |
| `heap` | N bytes at the start of C1XX heap 0 (`0x104e77f0`), N over the 16 KB hash cycle | `HOMM3_C1XX_HEAP_PAD` (diagnostic C1XX shim `shim/c1xx_heap.c`) | "N bytes of front-end allocation before class Y" ([emission order](emission-order.md)) |

An operand-order residue (which AND or multiply operand is the destination,
`[a + b]` against `[b + a]`) is usually no knob's: it is the operand-rank
sort over C2's symbol keys. `HOMM3_VC6_RANK_TRACE=1` (inline-trace shim)
logs the ranks, the field symbols and the expression value symbols of the
selected root; see regalloc.md, "Which AND operand a HasBuilding chain
overwrites", for how it found the `bitNumber[64]` declaration.

Shim hooks added for the oracle:

* **Scratch rotation** (`0x332d5`, the rotating path of the selector
  `0x33273`): logs every rotating request of the selected function as
  `rotate n= cursor= key= busy=` and, with `HOMM3_VC6_ROTATE`, moves the
  cursor `0x9d710` d table entries on before request n reads it. This is
  the local choice color-trace does not log (an inlined getter's result
  not advancing the cursor, regalloc.md 3a-1, is d = 2 from that request).
* **Priority override** (`0x2d4cc`, right after the per-class priority pass
  `0x22463` and before the coloring list is built at `0x2d504`): adds a
  delta to the back-end symbol with the given handle (`+0x1c`, found in the
  `0x9d88c` hash) after each pass that recomputed it.
* **Operand pairs and symbol records** (passive, for operand-order
  residues; behavior-catalog.md D29): `HOMM3_VC6_TREE_TRACE` hooks the
  combiner's question at `0xe2ff` (`tree` / `tree-answer`: the n-ary node,
  the two unwrapped operands, whether `0xe407` called them equal);
  `HOMM3_VC6_SYM_TRACE` hooks the kind-4/5 record release `0x3b53` and the
  allocator's reuse `0x1e47` and fresh `0x1e2b` paths (`symlife free |
  reuse | fresh key= kind= type= size= ret=`). A field symbol's key, and
  with it its rank hash, is the key of the record on top of the released
  list when the symbol is made.
* **Constant pseudos** (passive, `HOMM3_VC6_CONST_TRACE`): before
  allocation, buildLiveRanges gives every distinct constant operand one
  pseudo (handle-period.md). The hook at `findOrAddConstantPseudo`
  (`0x2c6ce`, ECX the using tuple, EDX the operand) logs each use as
  `cpseudo use tuple= op=<tuple opcode> const=<kind>:<value>`, and the one at
  `releaseUnusedPseudos`' test (`0x2ce61`) logs each pseudo with its use
  count, live-range key and live-range record (`cpseudo keep|drop pseudo=
  handle= count= key= range= const=`; `range` is the `group=` of a `color`
  row when the pseudo's own record reaches global coloring).
  oldmain (2026-12-11, lane OM): the 1 pseudo (key 0xc, 70 uses: 50 stores
  or moves, opcode 1, and 20 arguments, opcode 0xd) is kept but never
  appears among the global coloring decisions (no `color` row has its
  record; nor does -1's). The zero's record (241 uses) is colored only as a
  small EAX/EDX group (k=105, priority 96). The callee-saved registers that
  hold 0 and 1 in the menu loop therefore come from a pass after global
  coloring, not yet located; the use count alone does not decide them.
  `vc6 cover` on a scratch pair (one constant stored four times across
  calls against four different constants) shows that when a toy constant is
  cached the whole global path runs (0x22463, 0x2450d, 0x245c3 and the
  0x23031/0x2311c..0x237a7 family), and none of it without; that pair does
  not yet separate the post-coloring pass.
  Corrected (lane OM4): there is no such pass. The pseudo's record is cut
  into pieces, each a group with the pseudo at `group+0`, and the pieces are
  colored by the global driver itself; `k=105`'s record had been reused by
  then. See regalloc.md, "Cached constants are split pieces".
* **Group records** (passive, `HOMM3_VC6_COLOR_DUMP`): each `color` row
  gains `raw=` (the group's first 0x48 bytes: `+0` symbol, `+4` flags,
  `+0x0c` priority, `+0x24` use count, `+0x3c` weight, `+0x40` tie key) and
  `g0=` (the symbol's first 0x30 bytes), and every group the driver pops
  off its list (`0x2d681`) is logged as `pop group= sym= flags= priority=
  weight= tie= r24= handle=`, including the deferred and split ones that never get a
  `color` row. Join `sym` with `cpseudo keep pseudo=` (CONST_TRACE) to name
  constant pieces; group pointers are recycled, so match rows by time, not
  by pointer. `pop` rows also carry `first= last=`, the record's block
  interval `+0x28..+0x30` (match with `block ptr=`).
* **Weight terms** (passive, `HOMM3_VC6_WEIGHT_TRACE`): every term the
  priority pass adds to a group's weight, `wt site= group= sym= amount=
  mult= block=`: site 1 and 2 are loads (subtracted), 3 and 4 uses (added),
  `amount` before the multiplier (regalloc.md, lane OM8). A group pointer is
  reused, so a pop's own terms are the last run of rows for its pointer
  whose blocks lie in its interval.
* **Piece components** (passive, `HOMM3_VC6_PIECE_TRACE`): each call of
  the component split `0x3efe8` logs its records (`pcomp call= rec= sym=
  mask= handle= first= last=`) and, per block of each record's interval,
  that record's bit in the block's masks (`pblk rec= block= in= out= w2c=
  w30= kill=`). Large: about 45,000 rows for oldmain.
* **Kill sources** (passive, `HOMM3_VC6_DEF_TRACE`, lane OM11): what sets
  a `pblk` row's `kill=` bit, read in the mask scan `0x3eb6e`: a def of the
  record ahead of any use (`pdef block= tuple= op= rec= sym= mask=
  oflags=`, `0x3ed13`) or an opcode-0x1b def marker naming it (`pdef1b
  block= tuple= op= set=`, `0x3ec98`). Rows repeat at every scan; dedupe by
  tuple. `HOMM3_VC6_MK1B_TRACE` logs each marker's creation in `0x3e86c`
  (`mk1b ret= ret2= set=`, return addresses as C2 offsets), so a run of
  rows after a `color` row names the coloring or split that inserted them
  (regalloc.md, "Def markers cut a constant piece").
* **Regions** (passive, `HOMM3_VC6_REGION_TRACE`, with
  `HOMM3_VC6_BLOCK_DUMP`; lane FX2): when a coloring leaves three or more
  records without a register in a function of at least 100 blocks
  (`0x9e88c`, counted at `0x2e2c2`), `0x3fa53` groups the blocks those
  records are live in into regions that still share a free register and
  marks the region boundaries (regalloc.md, "Regions"). Logged once the
  regions are numbered (`0x3fca2`) as `region k= blocks=num:id:mask,... n=`:
  `num` the block number (`+0x6c`), `id` the region (`+0x38`), `mask` the
  registers busy in the block (`+0x4c`; bit r for register r, 1 = EAX ..
  8 = EDI; a call makes EAX/ECX/EDX busy, an inline `strcpy` ESI/EDI).
* **Tuples, loads, address sites** (passive, lane FX2):
  `HOMM3_VC6_TUPLE_DUMP="num,..."` lists the tuples of the blocks with
  those numbers when the allocation driver is done (`0x2d553`): `tuple
  block= t= op= kind= flags= line= dst=[...] src=[...]`, a symbol operand
  with its kind and key (a register is kind 1, key 1 = EAX .. 8 = EDI), an
  address operand with its base and index. `HOMM3_VC6_LOAD_TRACE` logs
  every load tuple of a constant or value as it is made (`0x212f9`): `load
  k= sym= kind= value= rec= arg= ret=`, `arg` the tuple it is put in front
  of. `HOMM3_VC6_A14D_TRACE` logs the nine places besides `ADDR_TRACE`'s
  four that load the address opcode 0x14d (`a14d site= k= ...`); in oldmain
  only `0x29d63`, `0x29ece`, `0x2a24d` (the address builder, before
  coloring) and `0x35ef2` (lowering) fire, and none of `ADDR_TRACE`'s.
* **Pop order** (forcing, `HOMM3_VC6_POP_FIRST="k:valuehex:first:last,..."`,
  lane FX2): once `k` coloring decisions were made, the first constant
  piece on the coloring list with that constant value whose block interval
  `[+0x28, +0x30]` has the block numbers `first` and `last` is moved to the
  head of the list, so the driver pops it next (hook at the pop site
  `0x2d681`; each entry fires once, `popfirst k= value= first= last=
  group=`). It reorders pieces C2 built; it cannot create one.
* **Block factor** (forcing, `HOMM3_VC6_FACTOR_ADD="num:delta,..."`, lane
  FX2): adds a signed delta to the number of values the priority pass
  counts for the block numbered `num` before it is multiplied by
  `1 << depth` (`0x225ab`, ESI the count, EBP the block), on every pass:
  the priority a block would give with one value more or fewer. Weights
  are not touched (they use the depth multiplier alone).
* **Kill blocks** (forcing, `HOMM3_VC6_KILL_FORCE="num[@lo-hi],..."`, lane
  FX2): after the mask scan of a piece split stored a block's masks
  (`0x3ebdf`, EAX the block), the block numbered `num` gets every record of
  the batch killed at its head (`+0x34` and `+0x50` all ones, `+0x2c`
  cleared), as an opcode-0x1b def marker naming them all would; `@lo-hi`
  limits it to splits made while `lo <= decisions <= hi`. No constant piece
  is then carried through that block. Diagnostic only: it tells whether a
  closed block gives retail's pieces, not which source closes it. Blunt:
  it closes the block for every record, so other pieces can move too.
* **Pressure cuts** (passive, `HOMM3_VC6_CUT_TRACE`): the over/equal paths
  of `0x2e339` (`0x8e4f9` -> `0x8e9de`, `0x8e511` -> `0x3ffc4`), logged as
  `cut kind= block= tuple= op= line= ebp= esi= result=`. oldmain reaches
  neither.
* **Blocks and loop depth** (`HOMM3_VC6_BLOCK_DUMP`; forcing
  `HOMM3_VC6_DEPTH_SET="lo:hi:d,..."`): a hook at `0x2d4ba`, between
  `0x2e339` and each class's priority pass, lists the root's blocks
  (`block n= ptr= depth= lines=first..last tuples=`) and can set the depth
  word `+0x6e` of every block whose first line is in `[lo,hi]`. A line is
  `function+0x24` plus the tuple's `+0x10`; an inlined body carries its call
  site's line, and in kb.cpp the reported lines run 66 above the file's (no
  `#line` mapping was attempted). Depth forcing is a diagnostic like
  `REG_FORCE`: it tells whether a loop-nesting difference could explain a
  wall, not which source gives it. With `HOMM3_VC6_BLOCK_CFG` set as well,
  each row adds `num=` (`+0x6c`), `loop=` (`+0x68`) with the node's
  `lhdr=`/`llatch=` block numbers, `lflag=` (`+0x24`, bit 0 irreducible or
  ancestor of one) and `lpar=`, and the `preds=`/`succs=` block numbers
  (`-1` for a block inserted after the last numbering). The lines there run
  104 above kb.cpp's at lane OM10's state. `HOMM3_VC6_DEPTH_ADD=
  "lo:hi:delta,..."` adds `delta` (may be negative) to the depth of the
  blocks whose list index `n` is in `[lo,hi]`, once per function; inlined
  bodies share their call line, so this is the finer selector. How the
  loop tree is built: regalloc.md, lane OM10.
* **C1XX heap pad**: the heap reset `0x1044efc6` sets current = limit =
  base; the shim's copy adds N to heap 0's current. Every heap-0 object
  then stands N bytes higher. A `/Yu` unit is compiled behind its `/Yc`
  creator under the same pad. The overlay is `build/vc6/toolchain-c1xx`
  (built by `shim/build.py:build_c1xx_overlay`); compiles go through the
  build's wrapper with retail's spellings. Retail's order is the unit's
  largest run in `config/retail/<image>/placements.tsv`. A pad moves every
  record by the same amount, so it says whether an object's RTTI or batch
  order is reachable at all, not which source change between two classes
  reaches it.
* **C1XX heap dump** (`HOMM3_C1XX_DUMP=PATH`, same shim): `VirtualFree`
  becomes a no-op and heap 0 is written to PATH after the pass.
  `homm3 vc6 rtti-keys UNIT` compiles the unit (and its `/Yc` creator)
  that way and prints each flush of RTTI groups with every class's symbol
  record, its key `(record >> 2) & 0xFFF`, retail's address of the group
  and whether neighbouring records are near or far
  ([emission order](emission-order.md#rtti-groups-the-key-is-the-class-symbol-2026-12-08-lane-ot)).

### The guard counter (`$S<n>`), C1XX-side

The C1XX shim (`shim/c1xx_heap.c`) also hooks the `$S<n>` name maker
(C1XX 0x10424d6a: the counter at 0x104d2ba0, post-incremented, formatted
`"$S%u"` and interned; a second maker at 0x1045317e draws the same counter
for the other numbers of a dynamic initializer). `HOMM3_C1XX_SLOG=<file>`
logs every draw as `draw number caller`; `HOMM3_C1XX_SSHIFT=<draw>:<delta>,...`
moves the counter by delta just before that draw. `build.read_counter_log`
reads the log and names the callers (`build.COUNTER_CALLERS`):

| caller (RVA) | draw |
| --- | --- |
| 0x24b41 | a static data member declared in a class (or a static-bearing template instantiated) |
| 0x535b2 | the guard of a function-local static |
| 0x53854 | the third number of a namespace-scope object with a dynamic initializer (0x1045317e takes the other two) |

Without either variable the shim's objects are byte-identical to the pinned
front end's (CampaignEditorText, 2026-12-07). Nothing but this counter goes
into a guard's name: the walk keys of the guards follow from the number and
the function's decorated name, as `homm3 verify bss-order` models them.

Measured (h3ccmped, 2026-12-07): CampaignEditorText draws 22 numbers at
0x24b41 (13 `<string>`, 1 `exceptions.h`, 8 the static members `csprite.h`
brings through `resourcemanager.h`), then 148 dynamic initializers (its
strings), then its guards 467 and 476; `HOMM3_C1XX_SSHIFT=22:-8` gives
retail's $S459 and $S468 at the walk positions retail has them. GameResource
draws 220 at 0x24b41 before its guard (221; retail's order wants 222);
TownTypeTraits 41 before its first guard (42), then 81 dynamic initializers
up to its second (287; retail wants one more between the two).

### Stack bins (2026-12-10, lane MG)

`AssignStackBins` (`0x49846`) walks the back-end symbol list at `0x9f220`
(`+0x2c` next; `+0x38` indexes the variable table `0x9f218`, whose record
names the symbol). Every parameter (kind 5) opens a fixed bin; every other
stack value, in list order, joins the first bin in array order that is large
enough and whose interference set does not name it, or opens a new one.
Frames over 0x80 bytes then sort the movable bins (`0x5ac90`, key
`1000 * refs / size`), and the walk from `0x49a68` gives homes in array
order. Bin records are five dwords under `0x9f228` (count `0x9f224`, first
movable `0x9f21c`): member set, interference set, size, counted references.
The `bins` knob traces both (`binvar` and `bin` log rows, parsed by
`states.parse_bins`), probes every non-parameter symbol first and every
adjacent or equal-size pair of movable bins swapped, then combines the
improving edits in pairs. `--with binfirst=8 --with binswap=9:10` fixes
such a state under the other knobs.

First use, `TCombatResultsWindow::TCombatResultsWindow` (game 0x4702d0,
99.86%): retail's home swap is membership. With `my_hero` (handle 8) moved
ahead of `videoId` and `amount` it takes the attacker parameter's bin, as
retail's `[ebp+8]` home shows (99.99%); with bins 9 and 10 (`lossSide` and
the `rowY`/`type` bin) exchanged as well, 99.99081%. Moving `my_hero` just
ahead of `amount` is enough (`--with binfirst=244,8`, 99.99%; `amount`
first, 99.86%): both carry weight 6 (`videoId` 11 leads), and the list keeps
whichever reached a weight first ahead, which here is `amount`. So retail's
source gives `my_hero` one more weighted reference than `amount`, or
`amount` one fewer; declaration order does not enter (declaring `my_hero`
before `amount` is byte-flat). The Chinese SoD /Od body supplied the fact:
each strongest-stack walk has its own `amount` and `type` (separate frame
slots), so each weighs 3 and `my_hero` goes first: 100%.

The list AssignStackBins walks is kept sorted when symbols enter it
(`0x1fc89`): by size (`+0x20`), and within a size by the accumulated
reference weight (`+0x34`, each reference adding its weight and moving the
symbol up past lighter ones); `binvar` rows log both. So "X chooses its
bin first" means X carries more weighted references than the same-size
symbols ahead of it.

The list is sorted by size first, smallest first, so a one-byte symbol
walks ahead of every dword whatever its references, and the parameters'
fixed bins are opened in list order: a `char`-sized parameter's home is the
first one offered to every spilled temporary. `TBitmapBase<G>::copy`
(h3maped 0x40d544, 99.82%) was that: its temporaries rotated through the
homes of width, src and height until the flags parameter became one byte
(`BIN_FIRST=2`, the flags' key alone, had shown 100; the knob's own probes
move only non-parameters, so probe a parameter by hand). Read a rotation of
temporaries through dead parameter homes as "which parameter is smaller, or
referenced more", before reading it as the temporaries' order.

`HOMM3_VC6_BIN_TRACE` also logs every reference the walk counts (`binref
root= sym= kind= weight= ret= tuple= op= line=`, hook at `0x1fc89`):
`weight` is the symbol's count before the reference, `ret` the caller
(`0x321da` a source operand, `0x3227c` a destination), `line` the tuple's
line. The order is the tuple order of that stage, close to the final code
but ahead of the last scheduling (a load the listing shows early is still
counted where its expression stands). Two symbols of one size and one
final weight stand in the order in which they reached it.

A named aggregate local and a compiler temporary of the same size do not
share alike: in `t_random_object_placer`'s constructor (h3maped 0x4af463) a
`std::pair` temporary joined the dead tile cursor's bin and left the
returned point a slot of its own; the named entry structure the /Od SoD
body declares ahead of the loop does not join it, and the returned point
takes the cursor's home as retail has it.

### Two-register addresses (2026-12-10, lane MG)

An address tuple of opcode 0x14d is `[base + index*scale + disp]`: `+0x28`
base operand, `+0x2c` index operand (operand `+0x18` -> symbol, handle at
`+0x1c`), the low nibble of `+0x10` log2(scale), `+0x24` displacement (as
the `/FA` listing printer `0x752ce` reads it). Four places give a tuple that
form after setting both operands (`mov dword [esi+4], 0x14d` at `0x31929`
address substitution, `0x5332a`, `0x7a7a4`, `0x7a98d`); the `addr` knob
hooks the four stores. The address folder's own `0x14d` result at `0x29d63`
(returned through `0x293bb`) is not hooked: at `0x29d63` the tuple in EDI
does not yet hold the operands in `+0x28`/`+0x2c` (a hook there logged
handles 0 on `TTradeResourceWindow::Update`), so its caller, which stores
the opcode, is the place to hook next.

### Linkage (2026-12-10, lane MK)

A data symbol's gl record (il-format.md 4.2) is its handle, its name
(`$x` for a file static, whose object symbol is `_x`; the decorated
`?x@@3...` for an external) and a tail of varints: type, 0, qualifiers,
**storage**, size (bit 15: initialized), flags (0x20: its address is taken
somewhere in the unit). Storage is 1 for an external definition, 2 for an
external reference and 4 for a file static. `static` changes nothing else
in the IL: `vc6 il-diff` of tradpost with `g_priceRatio` static and
external has identical ex, in and sy streams, and only this record differs
in gl. Editing the storage varint in the frozen capture therefore stands for the
source change in C2 (the name keeps its static spelling, so only the
relocation's symbol differs; tradpost's trade Update is exact either way),
and the `linkage` knob does that for every
data symbol the function addresses (string literals excepted). The
address-taken flag and the initializer bit are separate states; on tradpost
neither alone moves anything, and an initialized or merely referenced
external is a third state (worse than both). `--with rename=OLD:NEW`
respells a record (`$old` -> `$new`, `?old@@3..` -> `?new@@3..`) for the
name-keyed effects of behavior-catalog C12; it has not yet been needed.

Where C2 reads it: storage becomes the back-end symbol's kind (`+4`): 7 for
an external, 8 for a file static. The operand substitution routine `0x70c7`
(regalloc.md, "Static storage class can prevent propagation") tests the
replacement's kind at `0x7365` and refuses a kind-7 replacement for a local
unless the local is kind 7 too (`0x74d8`). So a local or compiler temporary
that only copies a global is substituted by a static's storage and kept as
a copy of an external. `HOMM3_VC6_KIND_TRACE=1` logs every such test of the
selected root (`kind root= replacement=KIND:HANDLE original=KIND:HANDLE`);
the `bins` trace (`binvar`) names the handles. Each refused or accepted
substitution changes the back-end temporaries that follow, so a linkage
change also renumbers later pseudos, which is how it reaches tie-breaks
(reassociation order, `[base + index]` order) far from the global's uses.

Findings:

* **tradpost.** With the three resource Updates in their /Od SoD 3.1 shape
  (equal but for the shared `""` literal), `g_priceRatio` alone moves them:
  the substituted local is the offer arm's `rightQty` (trade, `h6`) and
  `iRightQty` (sell creature, `h6`). Trade is exact only with it external
  (substitution refused; static gives two more temporaries and the
  `resources[i]` address sum reassociated, 99.78), the sell-creature body
  only with it static (external keeps the load in `iRightQty`'s register
  where retail loads a temporary and copies it, 99.81); give is exact both
  ways. No other storage (reference, initialized, address flag), no other
  global, and no handle, phase, rotation, coloring, priority, bin or address
  state gives both; the HD Android port (dynamic symbols name every
  external global) names none of tradpost's market state, consistent with
  file statics. The static stays; trade's state is "rightQty not
  substituted by the ratio". **Closed by source (2026-12-11, lane FD):**
  the accepted substitution leaves the later back-end temporaries one
  handle higher (`KIND_TRACE`: `0x3c4` static against `0x3c3` external), and
  what retail has is one symbol more from the expanded
  `TTradeResourceWindow::ComputeTradeRatios`, whose /Od SoD 3.1 body
  (`0x711d70`) stores the right resource's market value in a local of its
  own (`fild`, `fst`, `fdiv`). With that local (`0x3c5`: the same bytes as
  `0x3c3`) the trade Update is exact and the ratio stays static. A linkage state can therefore stand for a
  temporary count: compare the /Od bodies of the function's expanded
  callees (`homm3 odbuild diff`), not only its own.
* **overview.** The earlier `game::Overview` needed either `overWin` or
  `overviewBank` to be file-static for VC6 to substitute the corresponding
  `new` temporary (`h149`, `h14b`). Dreamcast and Android export both
  globals. After recovery of the unoptimized SoD frame, both external
  definitions give the original mine access at 0x51ebc8 and the same
  storage offsets. The source now uses those external definitions.
* **No linkage state** (every addressed global flipped, alone and in
  pairs): `TCampaignBrief::TCampaignBrief` (99.82; its zBuffer product
  multiplies two members), `game::LoadMap` (99.99), `game::TransmitSaveGame`
  (99.98), `THeroScreenWindow::WindowHandler` (99.99; `g_currentHero` is
  already the file static its native evidence supports) and
  `AI_value_of_event` (99.69). Their residues are another state.

## Validation

| case | oracle | check |
|---|---|---|
| game `initialize_game_data` (96.06 at this tree) | exact at +33..+45 handles before the top of the unit (and before `town::included_buildings`); +33..+36 / +47..+49 before `gTownEligibleBuildMask` | real recompiles with an enum of k-1 enumerators on top: 32 -> 97.04, 33/40/45 -> 100, 46 -> 96.06 |
| h3ccmped `TCampaign::_TImpl::importText` (99.99; MAX 100) | 2 assemblies over the handle shifts; the retail-code class at k in -8..+26, +30..+37, +44..+46 (top of unit), so the current state is inside it, as lane CC3's earlier +11..+24 / +41..+44 window was for its tree; no other knob moves it | the only difference left is the EH frame's handler push (`push 0x0` against retail's `push 0xb`, a relocation of the handler thunk), not compiler state |
| h3ccmped `TGameMapHeader(TRawIStream&, int)` (91.03) | traced replay: retail's call counts at root cost 1415..1422 (now; CC1 measured 1395..1414 on its tree); real C2 at those costs gives 94.76, and the real sweep finds the best cost 1396..1398 at 96.86, CC1's figure for five empty inline calls | the replay's call-count windows and the best real cost differ; the real sweep is part of the knob |
| h3ccmped `TScenario::_TImpl::setMap` (96.90) | priority of `h17` (the zero / `pBonusOptions` group) +1, +2: 96.90; +3..+12 (priority 84..93): 99.14; forcing groups 6, 7 to EDI instead: 97.62 | CC2's decoded target (priority >= 84 over `h1c` 83 and `h1d` 81/tie b9) reproduced exactly by C2 itself reordering |
| the same with the hero test's bound heroes map and the crossover choice reference (96.73, lane FS) | priority of `h17` +1 or more: 100.00, every byte | the two source shapes the 99.14 residue named; the state left is one tie (87 against the hero loop index's 87) |
| the same with the building cast named (round 7): the hero map unbound 99.39, bound 96.73 (lane OM) | unbound: no single or paired color, priority or rotation state (best 99.48); bound: `h16` (pBonusOptions) +1 or `h1c` (the building index) -1: 100.00 | unbound, the residue is the heroes map's address (`lea` from the reloaded player against retail's `add ecx, 0xc`), an IL value, not a spill: both reload the player from the frame; bound, the state is a 91/91 tie the building index wins on its key |
| h3maped `Hero` (positive heap control) | 11 function orders over 16 heap pads, 450 movable pairs | emission-order.md measured 36 orders over 40 path offsets |
| h3ccmped `DIBSection` | one order at every heap pad | closed by source (da8fbb34e: the copy constructor defined first), as the oracle says it must be |

## Findings

**setMap** (h3ccmped `0x408dd0`, 96.90). Handles (8 relevant, 1 assembly),
phase and inline (already retail's calls) are inert. Coloring order is the
state: the priority of `h17` (zero / `pBonusOptions`) raised by 3..12 gives
99.14 with C2 choosing everything else; +1/+2 change nothing. On top of
that no rotation, coloring or priority probe passes 99.19. What is left is
not compiler state: one sub-object address (retail `add ecx, 0xc` and then
`[ecx + 4]` / `[ecx + 8*esi]`, ours `[eax + 0x10]` and `lea [eax + 8*esi +
4]`, instructions 172..220) and the EH handler push. The natural change
CC2 derived (one more value referenced by the group in b13 or b18, +4 each,
or a reference in b19 that leaves no instruction) is the one to look for;
the residue suggests the original held a pointer to the sub-object at
+0xc where we index from its owner.

**TGameMapHeader(TRawIStream&, int)** (h3ccmped `0x422b70`, 91.03). No
data symbol is addressed (handles inert), phase inert. Inline: retail's
call counts at root cost 1415..1422 by the replay, but real C2 does best at
1396..1398 (96.86; 1380..1394 95.38, 1400..1414 93.28, 1415..1422 94.76),
78 tuples below the current 1475 or the solver's free-site equivalents
(three after the custom-hero name's destructor at 1477..1484). From cost
1397: one fewer rotating scratch request before request 69, the code after
the `version >= 13` test (`+0x4eb`), gives 98.01 (CC1's "version-13 reads
one scratch step ahead"); then forcing coloring decision 9 to EDI 99.34.
Raising that group's priority over decision 8 (equal 192) changes nothing,
so that last step is a register cost, not order. Natural source: the
77-tuple root cost is the known open problem (CC1's notes beside the
function); the rotation step means one value fewer taking a rotating
scratch request before the version-13 block (an inline return value, which
takes EAX without advancing the cursor, regalloc.md 3a-1, is the usual
cause).

**Emission rows.** With retail's spellings and frozen clock, `MemoryDC`,
`Campaign` and `DIBSection` each have one function order at every heap pad
(0..16 KB): none of their open placements is an address-ordered batch.
* `MemoryDC`: retail emits `CGdiObject::CGdiObject()` in the closing batch
  next to `~TGDIObjectSelector<CBitmap>` (0x293e0); ours emits it right
  behind `drawTransparentBitmap(CDC*, CBitmap*, int, int, DWORD)`, its
  first out-of-line user. In retail no source function needed it out of
  line before the end, only the template instance's members, which wait
  for the closing batch (emission-order.md).
* `Campaign`: retail emits `TGameMapHeader::TPlayerSlot::~TPlayerSlot()`
  behind `TScenario::_TImpl::removeMap` and `~map<int, string>`; ours
  behind `TCampaignScenarioMap`'s stream constructor. The first source
  function needing the out-of-line destructor differs.
* `DIBSection`: one order, retail's, since the copy constructor was defined
  first (da8fbb34e).
The `Hero` control (h3maped) shows the knob does move batches: 11 orders
over 16 pads.

None of these states is a source edit. Each "natural change" above still
needs structural evidence; where only a split header, padding or a moved
declaration would reach a state, it is not recovered source.

## IL mutation (`homm3 vc6 il-mutate`)

The knobs above patch C2's *state*. When a function is left with one
coloring tie and no state knob reaches it from the source, the next
question is which *IL* would: `il-mutate` edits the function's frozen
front-end output and replays C2 over it, before any C++ is written.

```sh
homm3 --image h3ccmped vc6 il-mutate 0x00408dd0 --list --lines 1240:1247
homm3 --image h3ccmped vc6 il-mutate 0x00408dd0 --edit dup:322:333 --edit del:415:419
homm3 --image h3ccmped vc6 il-mutate 0x00408dd0 --family dup --lines 1240:1270
```

The unit is captured once (`/d1il`, as `states` does). The function's tuple
list (`il_cost`'s reader: postfix tuples, `4f` info tuples carrying the
source line) is edited by index, appended after the unit's last body, and
the function's gl record is repointed at the copy; C2 (`/d2il`) reads the
body from that EX offset, so an unedited relocation is byte-identical to the
plain replay (checked on every run). Edits: `dup:I:J[@K]`, `del:I:J`,
`move:I:J@K` (end-exclusive tuple indices, `@K` = before tuple K). Families
run one edit per expression statement (a tuple run ending in a discard) or
scope pair on the given source lines: `dup`, `del`, `swap`, `unscope`.
New symbols: `--local NAME:int|unsigned|pointer@LOCAL` (a local in an
existing local's scope) and `--label NAME[:SCOPE]` take handles above the
unit's high-water; `ins:K:HEX` inserts raw tuples before tuple K, `{NAME}`
standing for a new symbol's handle (tuple bytes as `--list` shows them:
`26` addr, `30`/`32` load/store with a type byte, `4b` discard, `29` label,
`38`/`3a` jfalse/jump). The function's sy block is relocated with its body
(label records `03 <scope> <handle> 1e 00 <refs> 01` first, the reference
counts recomputed from the edited body); both relocations are inert.
`--priority N` traces each variant's first N coloring decisions.
Each variant is scored with objdiff once per distinct assembly. Like every
oracle output, a patched IL is diagnostic: translate an improving edit into
a source construct and verify that.

What it showed on setMap (lane OM, 2026-12-07): duplicating any idempotent
statement of the bonus branch, removing any lexical scope pair, or swapping
neighbouring statements never gives retail; C2 folds the duplicates and
ignores the scopes (an IL change that reaches register allocation is one
that survives its copy propagation, CSE and dead-code passes). The pinned
VC6 RTM back end is a second oracle there: the Buka SoD 2000 editor
(`0x408d50`) was built with it and differs from Complete only by `jb` ->
`jl` at the starting-hero player test; our source compiled with the RTM
toolchain (`MSVC_DIR=build/homm3-toolchain-vc6-rtm/msvc` through the cc
wrapper) reproduces that `jl` and ties pBonusOptions with the hero-bonus
index exactly as SP3 does. Both back ends agree, so the missing construct is
in the front end's IL, not in a C2 version's tie handling.

**The budget sweep (lane OW, 2026-12-07).** `--knob inline` over 67 of
the game's and map editor's non-exact functions: about 55 already make
retail's inline decisions at their own root cost, so their residue is
registers, frame or logic. Real C2 finds a 100% window only for
`TCastleWindow` (15920..16003 against its 16017); `RandomizeEvents` peaks
at 99.98 and the rest well short (the windows are recorded beside each
function).

**A capture without the unit's .pch is not the real object.** When the
report prints "the frozen capture's function differs from the build
object's (checkout spellings / no .pch)", its call comparison can be wrong
both ways: it reported a destructor difference for `createGroundConnection`
whose real object has retail's 20 calls, and no difference for
`joinExtraZones`, whose real object differs at two calls. Check such a
function with `homm3 sema diff SEL --calls` before reading its windows.

**Loop-exit reload order is no knob's.** In `townManager::BuyBuild`,
`commitTreasureGroup`, `tryPlaceAdditionalTown` and `canPlaceTreasureGroup`
the whole residue is the order of the `mov reg, [ebp-N]` reloads on an inner
loop's exit edge (retail reloads one value earlier or later; registers and
homes agree). Rotation, every coloring decision and the priority order
leave them as they are (BuyBuild: 72 rotating requests and 70 coloring
decisions; commitTreasureGroup: 31 and 43), so the order comes from where
C2 inserts spill reloads, not from allocation.
In commitTreasureGroup the five loads sit on the inner loop's exit edge,
merged into the outer latch (`+0x26e`): two are the latch's own (the row,
reloaded for `inc`, and the bound for `cmp`) and three are boundary fixups
that give the outer header (`+0x103`, `+0x121`) its live-in registers
(EDI, ESI and ECX = the inner start). Ours orders them own, fixups
EDI/ESI/ECX, own; retail puts the ECX fixup first, then the row, EDI, ESI and
the bound. So either the fixups are emitted in another order (by symbol,
priority or handle) or the block scheduler breaks a tie differently; a knob
needs that emitter found first (regasg.c `0x8941f..0x8cf95` holds the
coalesce/rewrite walk; color.c's splitter `0x8e9de` calls `findOrCreate
FieldSymbol` and the block-list helpers but no emitter was identified yet).
The handles and phase knobs leave all four as they are too (one assembly
over 64 data-handle shifts; BuyBuild and tryPlaceAdditionalTown address
data, commitTreasureGroup none), so the state lives in local pseudo
numbering or the emitter itself, which no knob reaches yet.

With new symbols (round 3): the building cast's result bound to a new
pointer local reproduces the source experiment exactly (91/91 with the
building index); a duplicate removeBonus arm behind a second test of the
same result is folded before allocation (no change); a copy of the hero
count's statement on the building path changes code and drops pBonusOptions
to 81. Only duplicates whose conditions retail already tests survive to the
post-allocation merge without new code, and in the bonus branch that is the
setPlayer arm (two flag tests) alone: the source form of it (98.91) still
needs two more coloring decisions under `states --knob color` (99.48).

## Cost

A C2 replay of a mid-size unit takes seconds; `GameMapHeader` with all C2
knobs (about 460 replays) ran in under six minutes at `--jobs 8`. One
states run per worktree at a time: the shim overlay's C2.DLL is one file,
and another shim user (color-trace, predict-inline --trace) swaps it; the
command takes a lock on the overlay and every replay checks the trace shim
saw the function. The heap
knob compiles the unit (and its `.pch` creator) once per pad: 64 pads of
`MemoryDC` in under a minute.
