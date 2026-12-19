# Emission order: what the front end orders by address

Two compiles of one source can give objects with the same sections in another
order: RTTI groups, and the per-class batches of functions the compiler emits
at the end of a unit. The bytes of every section are the same. The cause is
in C1XX: it orders those batches by the heap address of each class, and the
address moves with every byte the front end allocated before it met the
class. This is the record of how that was established, what it does and
does not reach, and what the build does about it.

Subject: the pinned `C1XX.DLL` 12.00.8168 (image base 0x10400000), read with
`objdump -d`, and compiles under Wine through a C1XX-slot shim that dumps the
front end's memory (see [Tools](#tools)).

## Mechanism

**One heap, filled in order.** C1XX keeps identifier strings, symbols, types
and file names in sequential heaps. The descriptors are 0x20-byte records at
0x104e77f0 (`current`, `limit`, committed size, reserve size); an allocation
is `current += size rounded to 4`, with a refill call (0x1040c05f) when it
passes `limit`. Heap 0 is reserved with `VirtualAlloc` (50 MB, top-down) and
committed 64 KB at a time. Pools (`{current, remaining, heap}` records, for
example 0x104dde00 and 0x104dde10) carve their chunks out of heap 0.

**Paths are stored in it first.** The source path is the first string of heap
0, twice: lower-cased and as given (`c:\dddd\armydlg.cpp`,
`C:\dddd\ArmyDlg.cpp`), each rounded to 4 bytes. Four more characters of
path are 8 more bytes there. Every header's resolved path follows when the
header is opened. Because pools refill from the same heap, what comes later
does not move by the same amount: between source paths of 19 and 20
characters the first objects move by +8 and +12 bytes, later ones by
thousands in either direction.

**Containers hash the address.** The generic hash table is created by
0x1040ddd1 (`buckets`, heap, hash kind, compare kind, two flags; header
`{heap, compare, hash, u16 buckets, flags, bucket array, count}`), searched
by 0x1040bf5c/0x1040bf81 and filled by 0x1040de5a, which links a 12-byte node
`{key, value, next}` at the HEAD of its chain. The hash kinds are the
function table at 0x104bdfb0; ten of its sixteen entries (0x1040bfc6,
0x1041fc8e, 0x10413fdf seven times, 0x1047a711) are the same function:

```
hash(key)   = (key >> 2) & 0xFFF          ; key is a pointer
bucket(key) = hash(key) % buckets         ; 4, 16, 31 or 32 buckets
```

In a dump of one `ArmyDlg.cpp` compile every one of the 500 or so tables
found (319 with 4 buckets, 83 with 16, 14 with 31, the rest empty) has each
key in the bucket this formula gives. Anything the front end reads back out
of such a container comes in an order that depends on bits 2..13 of the
keys' addresses.

**What comes out in that order.** Measured on the objects, with the class
symbols' addresses read from the dumps:

- The RTTI groups (`??_R1`, `??_R2`, `??_R3`, `??_R0`, `??_R4` of one class)
  flushed after a function are in DESCENDING `(class symbol address >> 2) &
  0xFFF`. `ArmyDlg.cpp` at source-path lengths 19, 20, 32 and 68 gives three
  different orders of the groups of `CEdit`, `CComboBox` and
  `CSpinButtonCtrl`, and two of `TArmyDlg` and `TArmyDlgClient`; all eight
  comparisons agree with the rule (for example at length 19 the hashes are
  0xa28, 0xa09, 0x837 and the order is `CEdit`, `CComboBox`,
  `CSpinButtonCtrl`; at length 20 they are 0xb8a, 0xb6b, 0xd3b and
  `CSpinButtonCtrl` comes first).
- The batches of functions a class brings with it at the end of the unit
  (`??_E`, `??_G`, the destructor, `clone`, adjustor thunks, inline virtual
  members) are per class, and the classes come in an address-dependent
  order. In `GUIGameObject.cpp` the 416 functions defined in the source
  never move; behind them, of the 18 batches whose class could be found by
  name in the dump, 13 follow one another in ASCENDING hash.

The code of these two walks was not found. They do not go through the
generic table (no insert of an RTTI symbol or of a batch's class is seen by
a trace of 0x1040de5a), so the two statements above are measured laws, not
disassembly. The vtables themselves (`??_7`) and the functions of the source
come in a fixed order.

## What moves the order, and what does not

`ArmyDlg.cpp` (147 sections; 15 or 35 change place), at a source-path length
where four more characters change the order:

| Varied | Result |
| --- | --- |
| source path, 16 to 84 characters | 3 orders; the order changes at 4-character steps (20, 24, 32, 36, 40, 48, 52, 64, 68, 72, 80) and once at 70 |
| include directory of headers that are opened (the tree's `include/` under a longer name) | changes it (`ArmyDlg` 20 sections, `MapFrameWnd` 25, `GUIGameObject` 724) |
| `#define Z 1` at the top of the source | changes it |
| `extern int <28 letters>;` at the top | changes it (24 letters or fewer: not at this offset) |
| the clock | only through the digits of an anonymous-namespace number, which are part of names stored in the heap |
| `/Fo` path, 12 lengths | nothing |
| current directory, 7 lengths | nothing |
| an extra environment variable, 7 lengths | nothing |
| an unused directory on `INCLUDE`, 7 lengths | nothing |

So it is not paths as such: any allocation before the class counts, a path
being the one that differs between two checkouts of the same source. There
is no rule from a length to an order short of the addresses themselves.

Which objects are exposed:

- RTTI needs `/GR`. `ArmyDlg` and `MapFrameWnd` have three orders over ten
  path lengths as configured and one with `/GR` removed.
- The end-of-unit batches do not need it: `GUIGameObject` without `/GR`
  still has 587 of 1,899 sections at another place between two spellings.
- A unit needs at least two classes waiting at one flush. Of the game's 153
  C++ units, compiled at three path lengths each, 147 give one object order and one
  static layout; the other six (`creaturetype`, `forcefeedback`, `herodefs`,
  `objecttype`, `rmg`, `spelldefs`) have an anonymous namespace, whose name
  changes with the path, and differ in their statics (and in at most one
  section's place). No game unit reorders a batch.
- Statics are not ordered this way. A `.bss` layout follows the content of
  the decorated names ([data layout](data-layout.md)): `GUIGameObject` from
  the same spelling one second later (another namespace number) has another
  `.bss` layout and no section at another place; from a longer include
  directory it has the same `.bss` layout and 715 sections at another place.
  Units without an anonymous namespace have one static layout at every path
  length. An anonymous namespace therefore moves statics whenever its
  number changes, that is with the compile second and the path.

The identifier table is separate and content-keyed: 0x10401213 computes
`h = (h >> 4) + 4 * h + c` over a name's bytes, uses `h & 0x7FF` as the
bucket (2,048 buckets at `[0x104d2430]`) and stores `(h >> 16) ^ (h &
0xFFFF)` in the node, which three nodes of a dump confirm (`CEdit` 0x61d7,
`CComboBox` 0x7349, `??_R4CSpinButtonCtrl@@6B@` 0xb3a0). It does not order
`.bss`: the retail order of the ten terrain masks is not monotone in it.

## What the build does

Every unit is compiled under spellings that do not depend on the checkout
(`homm3.core.retail_source`, `homm3.core.cc_wrap`, `homm3.build.configure`):

- the source under retail's path where the image proves it
  (`config/retail/[<image>/]source-paths.tsv`), under retail's directory
  where sibling units prove the directory
  (`config/retail/[<image>/]compile-paths.tsv`, each row with its basis),
  and otherwise as the checkout under retail's project root,
  `C:\Dev\Heroes 3 Exp 2\<tree path>`;
- the include directories under `config/retail/include-paths.tsv`'s
  spellings (the compilers' default installation directories, none proven by
  an image) or the same tree rule;
- the clock frozen: at retail's second for the 32 proven units, at
  2000-09-01T00:00:00Z for every other, which is not retail's and exists so
  that an anonymous namespace gets one number.

Each spelling is a symbolic link in the Wine prefix's `C:` drive, made by
the compile that needs it and checked afterwards. The compile receipt holds
the spellings and the second.

Proof: thirteen units (six of the map editor, two of the campaign editor,
five of the game, among them `GUIGameObject`, `ArmyDlg`, `Campaign`,
`creaturetype`, a zlib and a Victor source) were compiled in two checkouts,
one worktree and another whose path is 40 characters longer,
through the same wrapper. Under the fixed spellings all thirteen pairs are
the same file, byte for byte. Under checkout spellings none is: 15 to 701
sections stand at another place in six of the eight editor units, and `GUIGameObject`, `creaturetype` and `forcefeedback` have
another static layout.

Effect, measured in one tree by rebuilding every object of each image
before and after (sections paired by the symbols they define; bytes and
relocation targets compared):

| Image | Objects | Code sections | Differing | Objects reordered (sections) | Objects with another `.bss` layout |
| --- | --- | --- | --- | --- | --- |
| `h3maped` | 199 | 21,521 | 0 | 69 (2,596, of them 599 code) | 17 |
| `h3ccmped` | 71 | 4,017 | 0 | 17 (425, no code) | 7 |
| `HEROES3` | 167 | 12,640 | 0 | 0 | 6 |

Every object with another `.bss` layout has statics of an anonymous
namespace. `link-diff` before and after: the map editor's `code-order` 540
to 521 and its `bss-layout` rows 120 to 119, `data` and `data-unplaced`
unchanged; the campaign editor and the game unchanged in every count
(`bss-layout` rows of the game 66 to 67).

## What it cannot do

Retail's order of an address-ordered batch needs retail's addresses: the
path lengths retail's compiler saw and, before each class, every macro,
identifier and declaration of every header in the order retail's headers
had them. The system headers are retail's; the project's are reconstructed,
and one identifier of another length before a class is enough. A spelling
fitted per unit until the order agrees would be a fitted parameter, not a
recovered fact, and is not applied.

### Is retail's order one the compiler can produce?

Measured, not applied. A unit was compiled at 40 allocation offsets (source
spellings 1 to 157 characters longer, everything else equal) and each
object's order compared with retail's addresses: functions by
`config/retail/h3maped/placements.tsv` rows of that unit, RTTI groups by the
position of each type descriptor's string in the image (which is the
defining object's order only where this unit defined it first). A pair is
movable when two offsets order it differently; the table counts the movable
pairs that stand in retail's order.

| Unit (map editor) | What moves | Orders in 40 offsets | Movable pairs | Best offset | Median | Retail's order |
| --- | --- | --- | --- | --- | --- | --- |
| `ArmyDlg` | RTTI groups, 9 classes | 4 | 7 | 7 | 5 | reached |
| `MapFrameWnd` | RTTI groups, 8 of 15 classes | 2 | 12 | 10 | 10 | not reached |
| `HeroPropsSheet` | RTTI groups, 8 of 22 classes | 4 | 6 | 5 | 4 | not reached |
| `Generator` | functions, 26 of 28 placed | 33 | 279 | 265 (95%) | 144 | not reached |
| `Hero` | functions, 24 of 67 placed | 36 | 241 | 197 (82%) | 143 | not reached |
| `ObjectSpecializations` | functions, 60 of 67 placed | 40 | 1,654 | 1,135 (69%) | 917 | not reached |
| `GUIGameObject` | functions, 218 of 334 placed | 40 | 22,880 | 14,917 (65%) | 12,359 | not reached |

A handful of classes from one system header can come out in retail's order
at some offset (`ArmyDlg`: `CEdit`, `CComboBox` and `CSpinButtonCtrl` are
all from `afxwin.h` and `afxcmn.h`, whose distances are retail's). A unit
whose batches belong to the project's own classes does not: with tens of
classes there are more orders than the 4,096 offsets an address can take
modulo 16 KB, and retail's is among the reachable ones only if the
distances between our class symbols are retail's, which is the headers'
content, not a path. The median stays at half the pairs, as for a random
order. So the obstacle is the headers, and a per-unit fitted offset would
reproduce retail's order only in the small system-header cases.

### RTTI groups: the key is the class symbol (2026-12-08, lane OT)

The key the RTTI groups are ordered by is now read from the front end
itself. A variant of the heap shim (`c1xx_heap.c`) that stubs the
`VirtualFree` import (RVA 0xbd238) and writes heap 0 and the DLL's image
after the pass gives the records: an interned identifier is a node `{next,
string, hash word, 0, binding}`; a class symbol is a record whose first word
is its kind (0x1f3004 a class, 0x1c3004 a class template instance) and whose
+8 word is that node. Groups that one function flushes come out in
descending `(class symbol >> 2) & 0xFFF`; every flush of `Campaign`,
`DIBSection`, `ScenarioPropsSheet` and `EditStartingBonusDlg` checked
agrees (for example `TCampaignScenarioMap` 0xdcf, `TMapIsUnplayable` 0x640,
`TMapFileIsIncorrectVersion` 0x538, `TMapFileIsInvalid` 0x44c, in that
order in the object). The record is made where the class is first named:

- a forward declaration makes it (`class TCampaignScenarioMap;` in
  `Campaign.h` puts the map's record some 330 KB ahead of its nested
  classes, which are made where they are defined);
- a template instance's record is made at its first naming, whether or not
  that instantiates it. Instantiating `T16bppBitmapBase<unsigned long>`
  makes it, then `TBitmap<unsigned short, unsigned long>`, then
  `TBitmapBase<unsigned short>` (each base clause in turn); a typedef, a
  reference parameter, or a typedef inside another template's body that
  names `TBitmapBase<unsigned short>` earlier makes that record first
  without moving any instance's place in the closing batch.

So two classes whose records are made close together (a few hundred bytes
of front-end allocation apart) come out latest-made first, unless a 16 KB
boundary of the hash falls between them, whose chance is their distance
over 16 KB. Retail's order of such a NEAR pair is evidence of the order the
classes were named. Two classes made far apart (other headers between them)
stand in either order with about even chance, depending on every byte the
front end allocated between them: for a FAR pair retail's order says
nothing about the source, and any change between the two (a header read,
an identifier's length) can turn it. The heap knob of the state oracle
(`states --knob heap`) moves every record by the same pad, so it does not
model a change between two records; a pad sweep says whether an object's
order is reachable at all, not which source reaches it.

What the campaign editor showed with this, after its profiles took
AppWizard's `_MBCS` ([editor link](../reference/editor-link.md#the-projects-_mbcs-2026-12-08-lane-ot)):

- `Campaign`: the map's nested failures are a near cluster (`TCreateFailure`,
  `TMapFileIsInvalid`, then the others within 0x500 bytes). Retail has
  `TMapFileIsIncorrectVersion` ahead of `TMapIsUnplayable`, which their
  definition order gives (`TMapIsUnplayable` defined first) and the tree's
  order (0x3b0 bytes apart) gives with a 6% wrap only; `CampaignDoc`'s
  dynamic casts test them in the same order (invalid, unplayable,
  incorrect version). Applied. Retail also has the map's own group between
  `TMapFileIsInvalid`'s and `TCreateFailure`'s: the map's record is far, so
  that is a 0xe4-of-0x1000 window of the hash; none of 64 pads reached
  retail's order before the swap, 4 do after it.
- `DIBSection`: both editors (the map editor's object reads the
  precompiled header, the campaign editor's does not) have `TBitmap`'s group
  ahead of `TBitmapBase`'s. The tree makes `TBitmap<G, K>` 0x138 bytes
  before `TBitmapBase<G>` (a 2% wrap), so retail named `TBitmapBase<unsigned
  short>` earlier, in a way that did not instantiate it (an earlier instance
  would put `??_GTBitmap` ahead of `??_GTBitmapBase`, which neither editor
  has). Each of the three namings above reproduces both orders; which one
  the original had is unknown, so none is applied.
- `ScenarioPropsSheet` (`TParentSheet` 30 KB ahead of `TScenarioPropsSheet`),
  `EditStartingBonusDlg` (`TScenarioStartingBonus::TVisitor` 640 KB ahead of
  `TStartingBonusTypeDlg::TClient` and `TEditStartingBonusDlg`): far pairs.
  Reading only the general page's header in `ScenarioPropsSheet.h` (the
  other pages forward-declared, the `.cpp` reading them) brings the two
  within 5.6 KB and gives retail's order with no other byte changed, but a
  66% near-pair chance against 50% is no evidence, and the swap above moved
  `EditStartingBonusDlg`'s pair the other way: not applied.

### How much of `code-order` this is

`homm3 verify link-diff` counts a `code-order` break wherever the
candidate's code steps backwards in retail's address order. RTTI groups are
data and are in none of them. Each break was classified by compiling its
unit at six allocation offsets (three for the game) and asking whether the
two functions ever change their relative order:

| Image | Breaks | Batch: the pair's order depends on the offset | Same object, order fixed at every offset | Different objects | Unnamed EH funclets | Library objects |
| --- | --- | --- | --- | --- | --- | --- |
| `h3maped` | 521 | 27 (all in `GUIGameObject`) | 303 | 103 | 73 | 15 |
| `h3ccmped` | 157 | 1 (`CampaignDoc`) | 85 | 33 | 14 | 24 |
| `HEROES3` | 272 | 0 | 158 | 91 | 13 | 10 |

A funclet (`.text$x`) has no name and follows its function; 34 of the map
editor's 73 are in units whose functions reorder (`GUIGameObject` 33,
`Hero` 1) and may belong with the first column, the others are in units with
one order. Library objects are MFC and runtime members, not units of ours.
So at most 61 of 521, 1 of 157 and 0 of 272 breaks are address-ordered
batches; everything else is an order the source or the link decides.
`build/order/classify.py LINKDIFF.json --list` prints each break under its
class.

## Function order: ascending offset in the IL stream (2026-12-07)

**Rule.** The back end compiles functions, and the object lists them, in
ascending order of the place each function's IL has in the front end's
expression stream (the `ex` temporary file), each time taking the
lowest-offset function that is needed and not yet compiled. A function that
is not inline is needed from the start; an inline function becomes needed
when a compiled function refers to it out of line (a call that was not
expanded, an address, a vtable). A precompiled header's bodies keep the
offsets of the `/Yc` compile and a `/Yu` compile starts its own stream at 0;
both stand on the one axis.

A file-static function is needed the way an inline one is (lane OL1,
2026-12-12): `philai`'s `valueOfTownVisitBonuses`, defined between
`value_of_reinforcing` and `ValueOfTreasure`, came out ahead of
`AI_value_of_event` as an external definition and behind
`value_of_reinforcing` once `static`, as retail has it (0x52b1e0); the
file's other static helpers follow `AI_value_of_event` in their definition
order, as the /Od SoD 3.1 game defines them. So a run of static or inline
bodies behind a function, in retail, gives their definition order, and an
ordinary function standing among them was static.

Inline virtual members of a class whose inline constructor a window's
constructor expands come out behind that constructor, at their definition
offsets, ahead of what the compiler writes while reading the window's
constructor (its deleting destructor) when they are defined ahead of it.
`combatwindow`, `swapmgr` and `multiplayerwindow` show it: the chat edit's
`OnKeyPress`, `SendChat`, ... stand between the window's constructor and its
deleting destructor (0x472600, 0x5ae370, 0x50ed60) only as inline bodies at
their Dreamcast lines; as ordinary definitions behind the constructor they
followed the deleting destructor. A deleting destructor is written where the
class's first constructor or destructor body is read: an ordinary or inline
constructor defined earlier (`ai_tactical`'s enemy-caster constructor) moves
it ahead of the constructor that retail has first.

Where it is, in the front end (image base 0x10400000):

- 0x10417b66..0x10417bbe, at the start of a function body: `ftell` of the
  `ex` stream (object 0x104e1b58) goes to `[0x104e1668]`, of the `sy` stream
  (0x104e1db8) to `[0x104e1664]`.
- 0x1041a1b2..0x1041a348, at its end: both are stored in the function's
  0x24-byte record (pointer at the symbol's +0x30; records come twenty to a
  chunk on the list 0x104d241c/0x104d2420, index 0x104d2b7c): +4 `ex`
  offset, +8 `sy` offset, +0x1c line, +0x20 flags, 0x10 for a body read
  while a `.pch` is created (`[0x104d30ae]`).
- 0x1043f28c, at the end of the unit: 0x1043f322 walks every record, the
  header's first, and 0x1043f125 a work list (0x104dddbc); 0x1043f365 puts a
  record's offsets back (0x1043f422) and 0x10402ccc writes them into the
  function's symbol record. For a header body (`[0x104d30b2]`) the `sy`
  offset gets a bias (`[0x104d2ba8]`); the `ex` offset is written as it is.

In C2 12.00.8447 (image base 0x10700000) a function symbol has the `ex`
offset at +0x4f, the `sy` offset at +0x53, a link at +0x6f and flags at
+0x73 (1 header body, 0x20 needed, 2 compiled):

- 0x1071ccec..0x1071cd24 links every function symbol it reads into one list
  (head 0x107ac6b0, cursor 0x1079ba00), ascending by +0x4f.
- 0x107687a0..0x107687d1, the main loop, after every function: the first
  entry of that list with 0x20 set is taken (0x10768216 unlinks it and sets
  2) and compiled; 0x10768264 calls 0x1071b973, which seeks to +0x53 and
  +0x4f in the unit's `sy`/`ex` files (0x107ac36c, 0x107ac364) or, for a
  header body, in the header's own pair (0x107ac6d0, 0x107ac6cc, opened at
  0x1071d584).
- 0x20 is set at 0x1071ebe6 for a function compiled code refers to (also
  0x1071e6dd, 0x1074ff63, 0x107848e7) and at 0x10768191 in a pass over the
  symbols.

Measured through a shim in both slots (breakpoints at 0x10768264 and at the
five places that set 0x20; the offset read from the symbol):

- Replaying the rule over the logged references gives the real function
  order of all 17 `/Yu` units of the campaign editor (15 to 241 functions
  each).
- Predictions on scratch sources, `<vector>` behind the campaign editor's
  header, `/Ob0`. `f1` uses `CTimeSpan`'s inline members and `f2` follows at
  0x9e8b: the header's bodies below that are emitted behind `f1`
  (`operator>`, 0x9e79, is the last), `operator<=` (0x9ef9) and `>=`
  (0x9f79) behind `f2`. Two inline functions of 0x5d bytes ahead of `f1`
  were predicted to put `f2` at 0x9f45 and `operator<=` into the run, a
  third `operator>=` as well: both came out so. A unit's own inline `g1`
  (0x995c) is emitted between the header's `GetMinutes` (0x98f8) and
  `GetTotalSeconds` (0x9982). At the end of a unit header bodies at
  0x9f79..0xa3d1 precede the template instances (0xb078 and up) and
  `CWnd::GetSafeHwnd` (0x1cd57) follows them.

What the offsets are made of (campaign editor flags; `/Ob0` gives slightly
smaller figures):

- Every body the front end parses adds its IL: the source's functions,
  inline functions of headers where they are read, in-class bodies of an
  ordinary class at the class, members of a template instance where they
  are instantiated (the end of the unit), the compiler's own members where
  it first needs them. A template that is not instantiated adds nothing; an
  `#include` adds 18 bytes.
- Behind the campaign editor's `stdafx.h`: `<memory>` 8,352, `<stdexcept>`
  18,103, `<vector>` 39,845, `<string>` 51,014 (`<bitset>` the same),
  `<string>` and `<vector>` 72,738 (the `vector<bool,
  allocator<unsigned>>` class of `<vector>` and its iterators are 21.7 KB),
  `CampaignEditor/common.h` 74,013; the resource manager's headers 17,147.
- In that header's stream: `CString::GetLength` 0x86e9, `IsEmpty` 0x87d5,
  `CSize(int, int)` 0xc80c, `CPoint(int, int)` 0xd22d, `CRect::Width`
  0xe296, `CGdiObject()` 0x109eb, `CBitmap()` 0x12283, `CDC::PtVisible`
  0x16006, `CWnd::GetSafeHwnd` 0x1cd57, `CWnd::BeginModalState` 0x2328b,
  `CButton()` 0x242c2, `CDocument::IsModified` 0x2b9cc,
  `CSpinButtonCtrl`'s deleting destructor 0x3c416; the last body 0x48d0b.

The sections below are this rule seen from the object: bodies of one run in
definition order, template instances behind the last source function, the
compiler's own members where it first wrote them, and a precompiled
header's bodies against the unit's.

**Line numbers count (2026-12-19).** Each statement's line record takes one
byte of the `ex` stream below line 128 and three from there
([line records](line-records.md)). Within one stream that changes no
order. Where a precompiled header's bodies and a source's own functions
meet on the one axis, a file with more statements below line 128 moves
the precompiled bodies against the source's functions. `homm3 clean`'s
`rmg` and `objecttype` differed from the decomp tree's in only this.

## The rule as a checker: `homm3 order` (2026-12-14, lane P14)

`homm3 order check|model|doc` (`scripts/homm3/analysis/emission_order.py`)
replays the rule above per object and compares each source file's
definition order with Dreamcast's lines, Mac's offsets and both Windows
builds' addresses; `doc` writes
[placement evidence](../reference/placement-evidence.md). It reads from
each object the bodies in section order, their linkage (an external
COMDAT with selection NODUPLICATES is ordinary, ANY is inline, storage
class 3 is file-static), the line VC6 records for each body (the `.bf`
record of the `/ZI` objects: the line of the opening brace, under the
`.file` record of its source) and the functions each body needs: its
relocations, followed through COMDAT data (a constructor needs its
vtable's functions) and its own EH tables and funclets. Two object
details matter: a vtable names `??_E`, a weak external whose default is
the `??_G` the object defines, and VC6 often writes a body's name first as
an undefined record ahead of its COMDAT definition; both resolve by name.

What the replay needs beyond the rule, measured on our objects:

- **Reading positions.** A header body's place is where its file is first
  included. Within a unit's own file the line order is the IL order.
- **Templates.** Class template members (`<` in the demangled scope) and
  function template instances come in the closing batch. VC6 mangles a
  function template's instance like a plain function
  (`?_cpp_max@std@@YAABHABH0@Z`), so only `template` in the declarator
  tells it apart.
- **Deleting destructors.** `??_G` is written where the class's first
  constructor or destructor body is read. An in-class body is read when
  the class is complete, after the class's other in-class bodies: an
  in-class constructor puts `??_G` at the class's closing brace
  (multiplayerwindow: `CMPEdit`'s constructor at line 177, its virtual
  members to `SetFocus` at 255, then `??_GCMPEdit`, then `??_GCMPInputEdit`
  at its own class's end). An out-of-class constructor puts it right
  behind itself. Other implicit members follow the first body that refers
  to them.
- **The first user is per build.** SoD's `/Od` expands nothing; Complete's
  `/O2` expands many calls, and a body is needed only by a call left out
  of line. `CampaignHeaderPointerLess::operator()` follows
  `loadCampaignList` in Complete (the sort's insertion loop is expanded
  there and calls the predicate) and `std::_Unguarded_insert` in SoD: one
  inline member, not two placements.
- **Expanded everywhere.** A file-static or inline body Complete expands at
  every call is missing from the `/O2` object and must be defined ahead of
  its first caller (town's `InitializeBuildingCosts`). An ordinary
  function whose calls are all expanded is missing from retail too
  (`/OPT:REF`), so a missing retail body alone does not make a function
  inline.

With these the replay reproduces 4,665 of the 4,704 successor pairs of the
units' own definitions in our `/Od` objects and 4,252 of 4,288 in the `/O2`
objects (`homm3 order model`). The rest are compiler-written members and
the order of `vector ctor iterator` and `_$E` initializer pairs; a move
the checker proposes is still compiled before it is kept
(`CCombatChatEdit`'s constructor at its Dreamcast line costs SoD three
successors the model did not see).

The build's VA order gate (`verify_va_claims`) checks only ordinary
functions now; the source ownership gate no longer orders the bodies of
one retail emission run, which only the reference graph can do.

## Nested classes against template instances

The inline members of an ordinary class are emitted right after the first
source function that needs an out-of-line copy; the members of a template
instance wait for the batch behind the last source function. The map
editor's `TGameMap::TLayer::TCell` holds two copy-on-write vector handles.
Retail has their `get`, `construct`, `_split`, `clear` and `~_TWrapper`
among the layer's own functions (0x42af80..0x42b2f3), which only ordinary
nested classes give (Loki names them `_TPObjectCellInfoList` and
`_TPAObjectID`). Written as one template, the same members came after the
`vector<unsigned int>` destructor in the closing batch; `~_TWrapper` then
called a destructor already compiled, was itself no-throw, and the cell's
implicit destructor lost the EH state retail keeps around its first member
(`??1TCell` 43.24% -> 100% with the two classes, 2026-12-06). An EH frame
missing from a compiler-generated destructor is a reason to check where
its members' classes are emitted.

## Inline bodies of one function come out in definition order

The out-of-line copies one source function needs are emitted right behind
it, each time the **earliest-defined pending body**. A body needed only by
one already emitted in that run joins the pending set at that point.
Measured 2026-12-06 on scratch sources compiled with `kb`'s flags (lane
HC), with the copies forced by taking addresses:

| Source (definition order) | `caller` takes | Emitted behind `caller` |
| --- | --- | --- |
| `A`, `S::g` (in class), `B`, `S::f` (behind the class), `C` | `C`, `B`, `S::f`, `A`, `S::g` | `A`, `S::g`, `B`, `S::f`, `C` |
| `D`, `E`, `A` (takes `&D`), `F` | `A`, `F` | `A`, `D`, `F` (`E`, taken by a later function, behind that one) |
| `A` (takes `&D`), `F`, `D` | `A`, `F` | `A`, `F`, `D` |

So the bodies of one run stand in the order the compiler read their
definitions: an in-class body at its class, a body defined behind the class
at that later place. Moving a body out of its class changes a run only
against bodies defined between the class and the new place. A body defined
first can still come later in a run when only that later body, or one
emitted after it, needs it. Retail's campaignbrief run is an example:
`NewSMapHeader::NewSMapHeader` (0x45a7a0), then
`CMapHeaderData::TPlayerSlotAttributes::TPlayerSlotAttributes` (0x45a950),
which `CMapHeaderData`'s implicit constructor needs.

The source-ownership gate uses this for header and inline bodies. Two
retained bodies of one source whose retail copies stand in one run, with no
other retail function between them, must be defined in their retail order.
Dreamcast's lines decide only the pairs retail does not
([source ownership](../matching/source-ownership.md)).

### The compiler's own members in a run (2026-12-07)

An implicit destructor has no definition in the text; in a run it stands
where the compiler first wrote it. Measured on scratch sources (lane FO,
`kb`-like flags without a precompiled header) and on `Campaign.cpp`:

| Source | Emitted behind the first user `f` |
| --- | --- |
| class with out-of-class `visit`, `clone`; `f` constructs one and calls `clone` | `f`, implicit destructor; `visit` and `clone` where they are defined |
| the same members defined in the class | `f`, the bodies in class order, implicit destructor last |

- Retail's run behind `TScenarioStartingBonus::clone` (h3ccmped 0x405280) is
  the cloner's eight visits, `clone`, and then the destructor (0x4053b0):
  in-class bodies. Defined behind the class the destructor led.
- A class whose inline constructor holds an array of another class makes the
  compiler write that class's destructor when it reads the constructor, at
  the class. `TGameMapHeader() {}` does so for `TPlayerSlot`. Retail's run
  behind `TCampaignScenarioMap`'s stream constructor (0x40a1f0) has
  `~TPlayerSlot` (0x40a850) behind `TPlayerInfo`'s constructor,
  `TCreateFailure`'s and `~map<int, string>` (all of `Campaign.h`) and ahead
  of `~TPlayerInfo` and `~TGameMapHeader`, which the compiler writes while it
  compiles the constructor: `GameMapHeader.h` was read behind `Campaign.h`.
  Without the inline constructor the destructor is written only when
  `~TGameMapHeader` is emitted and closes the run.
- The template instances of the closing batch follow the same reading order
  class by class, so an include order moves them too (`Campaign.obj`: six
  more names in retail's order with that one change).

## The closing batch: template instances (2026-12-07, lane FO-B)

Measured on scratch sources with the campaign editor's flags (`/O2 /Op /MT
/GX /GR`, no precompiled header; `/Ob0` added where every body has to show)
and on `DIBSection.cpp`, `Army.cpp` and `Campaign.cpp` with both editors'
flags. Two things decide the order, and they have to be told apart.

**What is written, and what is emitted.** The front end writes the instances
in the order below. The object holds each body where it was both written and
needed: a body that nothing emitted so far references waits, and after each
emitted function the earliest written body that is now referenced comes
next. So one source gives another order when the optimizer expands a call:

| Source (`D<T> : B<T>`, both with virtual destructors; `E : D<int>`) | Closing batch |
| --- | --- |
| `/Ob0` | `D()`, `~D`, `v2`, `v3`, `~B`, `v1`, `??_GD`, `??_GB`, `B()`, ... |
| `/O2` (`E::~E` expands `~D`) | `v2`, `v3`, `~B`, `v1`, `??_GD`, `~D`, `??_GB` |

`~D` is written in its declaration place and emitted behind `??_GD`, its
first caller left. Retail's `Army.obj` (h3ccmped) has `basic_string::erase`
(0x401a90) the same way: written with `assign`, emitted behind
`TReadFailure`'s copy constructor (0x401910), the first function that calls
it out of line.

**The order the instances are written in.** In rounds:

1. A round takes every class template instance in the order the classes
   were instantiated, and of each class the bodies defined in the class, in
   declaration order: every virtual member, and every member referenced so
   far. What a body of the round references waits for the next round.
   - `S` declares `c, a, b, d`, `a` takes `&S::c`, the source takes `d`,
     `a`, `b`, and three members of `R`: `a, b, d`, then `R`'s three in
     declaration order, then `c`.
   - Five templates defined `A..E` or `E..A` and used in a third order come
     in the order of use. A class that an earlier declaration instantiated
     (`struct H2 { S<int> s; };`) keeps that earlier place when another
     class is used first.
   - A derived class stands ahead of the base its instantiation pulled in.
     `enum { k = sizeof(B<int>) };` or a template definition with the
     non-dependent base `B<int>` ahead of it puts the base first; a typedef,
     a pointer member and a reference parameter do not.
2. Behind each round come the compiler's own members the round made
   necessary: a deleting destructor when the first constructor or
   destructor of its class is compiled (in that order of need), the implicit
   copy constructor of a class when its first `throw` is compiled.
3. The members defined OUTSIDE their class come when the in-class rounds
   have run dry, class by class in declaration order (not in the order of
   the definitions). With `B` and `D` as above and the bodies behind the
   classes in the order `D::v3, B::s3, B::v1, D::~D, B::s0, D::v2, B::n1`:
   `D()`, `~B` (in class), `??_GD`, `??_GB`, `B()` (in class, second round),
   then `B::s0, B::v1, B::s3`, `D::~D, D::v2, D::v3`, and `B::n1`, which
   `~D` references, one round later.
4. Function template instances, and the instances of a member template of
   an ordinary class, come behind the class members, in the order they were
   first named while the source was read. A member template's instance has
   the plain member's name (`?read@TRawIStream@@QAEAAV1@PADI@Z`). In
   `Campaign.obj` the out-of-class members of rule 3 and these instances
   form one sequence in reading order: `TRefCountingPtr`'s members for
   `TCampaign` and `TScenario` lead or follow the string reader's `read` and
   `copy` as `Campaign.h` is read ahead of or behind the stream header.
5. What the instances of 3 and 4 reference starts further rounds.

**An exception class's copy constructor** is written when the first `throw`
of the class is compiled. An inline member of an ordinary class is compiled
where the class is read, whether or not anything calls it, so a throw in one
puts the copy constructor into the run behind the first function that
throws. A throw in a template is compiled in the closing batch, and the
copy constructor comes behind the instances of that pass.

The same holds for an inline member defined behind its class: its throw is
compiled where the definition is read. `gzinflatebuf` (all three images)
has `TGzInflateBuf(streambuf*)`, `TDataError()`, `~TDataError`,
`TDataError`'s copy constructor, `??_GTGzInflateBuf`, `~TGzInflateBuf`
(game 0x4d6050..0x4d6820). The deleting destructor is written when the
constructor is compiled, so the copy constructor ahead of it means the
first `throw TDataError()` was read before the constructor: `_mustGetC`
(inline, throws) is defined beside the other byte readers ahead of it.
Defined last, the copy constructor followed `??_GTGzInflateBuf`. The map
editor, whose constructor calls `_mustGetC` out of line, shows the place:
`_mustGetC` (0x4499bf) between `~TDataError` and the copy constructor.
`TDataError()` (inline) stands right behind the constructor only as an
in-class body; defined behind the constructor it followed the compiler's
members written there.

What retail shows with these rules:

- `DIBSection` (both editors): `~TBitmapBase`, `??_GTBitmapBase`,
  `??_GTBitmap`, then `operator=`, `create`, `destroy`, `~TBitmap`,
  `allocate`, `free`, `computePitch`, then `copy`. The seven behind the
  deleting destructors are defined outside their classes (rule 3) and
  `~TBitmapBase` in its class. `??_GTBitmapBase` leads `??_GTBitmap` when
  `TBitmap()` is not in the first round: with a declared
  `T16bppBitmapBase()` it is first referenced inside the batch. As in-class
  bodies `allocate`, `free` and `computePitch` led the batch.
- `Army` (h3ccmped): the copy constructors of `TReadFailure`,
  `TRuntimeError` and `TWriteFailure` (0x401910, 0x401bb0, 0x401d20) close
  the batch, so no ordinary function of the unit throws them: the bulk
  `read` and `write` of the campaign editor's stream header are member
  templates. The map editor's object has the two copy constructors in the
  runs behind `operator>><short>` and `operator<< <short>` (0x402428,
  0x402524), which its ordinary `read` and `write` give; with member
  templates they close that batch too. So the two editors' stream headers
  differ here and each editor's `Army.cpp` read its own (retail compiled the
  campaign editor's copies of the shared sources in `CampaignEditor\`).
  The tree compiles one `Army.cpp` for both images. An added INCLUDE
  directory (the campaign editor's ahead of `include/Editor`) gives the
  campaign editor's object retail's order, but every include then probes one
  more directory and RTTI groups move in other objects (`MainFrame` 40,
  `CampaignEditor` 80, `Campaign` 24 section lines). Applied instead (lane
  OO), as retail had it: the campaign editor compiles `Army.cpp` as
  `CampaignEditor\Army.cpp` (compile-paths.tsv) with its `RawStream.h`
  staged beside it (`config/retail/h3ccmped/header-paths.tsv`, cc_wrap
  `--beside`), and `Army.cpp` reads the plain `"RawStream.h"`, which a
  quoted include finds in the source's own directory first; the map
  editor's `Editor\Army.cpp` and `Editor\ObjectType.cpp` now read the map
  editor's header beside them (`config/retail/h3maped/header-paths.tsv`).
  The game's ObjectType.cpp reads the Game copy through INCLUDE. `Army` 1 -> 0 names out (6/6 exact), the map editor's
  object unchanged; `MainFrame`, `CampaignEditor`, `Campaign` and the other
  objects compiled in `CampaignEditor\` are byte-identical with and
  without the staged header (nothing else names it plainly).
- `Campaign`: `TRawIStream::read` (0x40d6c0) and `std::copy<char*>`
  (0x40d700) stand behind `TRefCountingPtr`'s out-of-class members for
  `TCampaign` and `TScenario` (0x40d420..0x40d620) and ahead of the cloners'
  `setClone` (0x40d720). `read` is a member template, and the stream header
  is read behind `Campaign.h`: the string reader, an ordinary inline
  function, names both where it is read. With the header read first they
  led the four out-of-class members. `CampaignDoc`'s `write` (0x4167b0)
  follows `~TArray<unsigned, 4>` the same way.
- `Campaign`, the head of the batch. Retail's first three rounds agree on
  one class order: `auto_ptr<TCampaignScenarioMap>` (0x40afa0, the fold's
  survivor), `TRefCountingPtr<TCampaign::_TImpl>` (0x40afc0), `bitset<5>`
  (0x40afe0, 0x40b260, 0x40bc20), `auto_ptr<TScenarioPrologue>` (0x40b050),
  `TRefCountingPtr<TScenario::_TImpl>` (0x40b090),
  `vector<auto_ptr<TScenarioStartingBonus>>` (0x40b0b0, 0x40b300, 0x40bd00),
  `_Tree<int, string>` (0x40b330), `bitset<156>` (0x40b630),
  `_Tree<int, TCustomHero>` (0x40b100, 0x40b660), `vector<TScenario>`
  (0x40b170, 0x40b850). By rule 1 that is the order the classes holding
  them were read: `TCampaign`, `TScenarioCrossover`, `TScenario`, the
  starting options, `TCampaignScenarioMap`, the map header, the source's own
  classes. `Campaign.h` has the options and the scenario map first. A
  scratch copy of `Campaign.cpp` with the header's classes in retail's order
  has the five names concerned in place (29 -> 24 names out on that copy);
  in the source file's own order (options, `TCampaign`, crossover,
  `TScenario`, map) it has 27. Applied (lane OO): `Campaign.h` reads the
  prologue, `TCampaign`, the crossover, `TScenario`, the options and the
  map in that order, `Campaign.obj` 28 -> 23 names out and no other object
  of the image moves. The tree's `TScenario::getPlayer(int)` (an in-class
  body returning `TCampaignScenarioMap::TPlayerInfo`, which needed the map
  first) had no native name; its three callers in
  `ScenarioPropsStartingOptionsPage` (0x42e5a0, 0x42f780) are exact as
  `getMap()->getPlayer(player)`, so it is gone.
- `Campaign`, lane OC (2026-12-07): rule 3's members enter the sequence of
  rule 4 where the source first names them, not where they are defined.
  `TRefCountingAutoPtr<TCampaignScenarioMap>`'s out-of-class constructor and
  destructor (0x40e990, 0x40ea60) follow `operator<<(ostream&, char)`, the
  last function template instance `TCampaign::_TImpl::exportText` names:
  `TScenario::_TImpl`, whose inline bodies name them first, is defined with
  its members behind `TCampaign`'s (with the implementation class beside
  `TCampaign::_TImpl` they came ahead of the cloners' `setClone`).
  `TRefCountingPtr`'s `operator=` (0x40ff90) and every
  `~TRefCountingWrapper` (0x40ed50, 0x40ee30, behind `??_GTScenario`) are
  out-of-class and implicit respectively; in the class, `operator=` pulled
  the wrapper's destructor and the auto pointer's deleting destructor into
  the first round. The map editor's `GameMap` shows the same members class
  by class in declaration order (h3maped 0x432b58..0x433c73: constructor,
  destructor, `operator=`, `_split`); its object went from 142 to 69 names
  out of retail order with no byte changed.
- `Campaign`: the right-hand equivalency testers' visits (0x40f7b0..0x40f8c0)
  stand behind the auto pointer wrapper's constructor (0x40f790), a round
  after rule 4's instances: the testers are class template instances that
  a member template instance (`setEquivalent<T>`, the map editor's
  `_test`) instantiates. Built in each ordinary visit they were in round 1.
- `Campaign`: `bitset<144>`'s reference assignment and `set` lead
  `bitset<145>`'s (0x40f4e0, 0x40f940): `artifact.h`'s combination record
  instantiates `bitset<kNumArtifacts>` before the crossover's creature plane.

**Indirection rounds (lane OL1, 2026-12-12).** A member reached through
one more inline member is written one round later. `bitset<N>::_Xran` is
written in the round after `test`: the source calling `test` puts `_Xran` in
round 2, `operator[]` (const, or the non-const `reference` and its bool
conversion) in round 3. `ai_player`'s `bitset<9>::_Xran` follows
`bitset<144>`'s and the vector insert group (0x4346d0, 0x4347a0, 0x434ad0)
only with the alliance tests written as `[]`, which the /Od SoD 3.1 body
(0x466370) calls.

`game` illustrates an ambiguity at a round boundary. Retail has
`bitset<4>::test` (0x4cf960) immediately after the round-1 members of
`bitset<28>`. A direct `.test` would put it in round 1 but expands it in
`readMapPlayerSlot` (97.25%). SoD 3.1 calls const `operator[]` there
(0x549b90 to 0x558e60). Keeping that call and reading `gamecontext.h`
before `game.h` instantiates the four-bit mask early. Its `test` then
opens round 2 and `_Xran` (0x4d1850) opens the next round of retained
bitset members. The call at 0x4c3fd1 remains exact. The same include
order in the selection window puts `flip` and `_Tidy` (0x58eae0,
0x58eaf0) immediately before the tree assignment at 0x58eb10.

## An uncalled header inline writes its references in the first round (2026-12-14, lane P19)

An inline member of an ordinary class is compiled where its class ends,
whether or not anything calls it, and what it names counts as referenced
for the first round of the closing batch. A body that nothing emits still
moves the bodies it names. A default-constructed local or temporary of a
class template instance instantiates that class at the end of the
enclosing class and writes its destructor in round 1; the destructor's own
callees follow in the next rounds. An object that needs them only later
(through a deleting destructor or an inlined caller) then emits them as
one run behind their first caller.

Measured with one uncalled `SCampaign` member added to `customcampaign.h`:
campaignwindow's and customcampaign's bodies out of retail order (of 17 and
58 that retail keeps; customcampaign's one left is `vector<type_artifact>::_Ucopy`,
which the link takes from another object) and SoD 3.1's successors
(campaignwindow 120 bodies, customcampaign 572):

| Body of the uncalled inline | Out of retail order | /Od successors |
| --- | --- | --- |
| none | 3, 3 | 103, 524 |
| `std::vector<hero> heroes;` | 0, 1 | 117, 536 |
| the same and `carryover_pool.size()` | 0, 1 | 120, 536 |
| `carryover_pool.push_back(std::vector<hero>())` and the size | 0, 1 | 120, 536 |
| the push and a temporary artifact vector | 0, 1 | 109, 527 |
| `carryover_pool[pool] = std::vector<hero>();` | 4 (`operator=` and `hero::operator=` in round 1) | - |
| `std::vector<hero> heroes = carryover_pool[pool];` | 2 (the copy constructor in round 1) | - |
| a declaration taking `std::vector<hero>` by value | 3 | - |

A declaration alone writes nothing. The body decides which members enter
round 1: the copy constructor and assignment have to stay out of it here.
Instantiating the class early also moves compiler state: in Complete
`placeCrossoverHeroes`, `CEnterNameEdit::OnKillFocus` and `army::do_attack`
lose their 100% while `game::TransmitSaveGame`, `monsters_sell_out` and
`FindCombatPath` regain it (an unrelated inline in the same place moves only
`monsters_sell_out`).

## A following symbol can keep two identical bodies apart (2026-12-12)

VC6 SP3 sometimes includes a COFF string-table entry in the checksum of
the preceding section. This matters to /OPT:ICF. LINK 6.00.8447 compares
the two contributions' checksums at 0x43427c..0x4342aa. Two different
nonzero values prevent the fold even when the code, selection, relocations
and targets all agree. Check the section symbol's auxiliary record at +8
before inferring different inline qualifiers from two surviving copies.

The compiler accumulates each section's checksum in C2.DLL at
0x1071ef7b..0x1071ef99 through MSPDB60!SigForPbCb. Its CRC32 starts at
zero and has no final complement. In Python the equivalent is
`zlib.crc32(data, 0xffffffff) ^ 0xffffffff`. I recorded the chunks entering
this routine during a replay of singleselectionpopups.cpp at a1fc46a0e.
The clean and observed replays of the same four C1 streams agreed on the
42,663-byte object outside the COFF timestamp.

* Sections 56 and 63, the two widget `Main` methods, both held
  `55 8b ec 8b 45 08 50 e8 00 00 00 00 5d c2 04 00` and called
  `widget::Main`. Section 63 had the CRC of those bytes, 0xa552fc2e.
  Section 56 had 0xac340776. The extra 48 bytes in its checksum were
  `?Draw@Bitmap816@@QBEXHHHHPAVBitmap16Bit@@HH_N@Z` including the
  terminating zero. The following body was `CBitmapWidget::Draw`, the
  first user of that name. The name occupies no space in either body.
* The first terrain initializer (section 3) had the CRC of its 96 bytes
  followed by `_kSandMask` and a zero, 0xe34f2b39. The next initializer's
  checksum ended with `_kGrassMask` and a zero.

Dreamcast places both private widget classes in singleselectionpopups.cpp,
each with its constructor, Main, zBufferDraw and Draw in that order. With
the methods in their classes both Main checksums are 0xa552fc2e. LINK
shares the two bodies with CAdvancedOption's as retail does. Which copy
survives is a separate question. No change to LINK or the objects' marks
was needed to recover the group.

## Inline bodies of a precompiled header (2026-12-07)

Under `/Yu` an inline body of the precompiled header that a source function
needs out of line is emitted behind that function only when its offset in
the header's stream is below the offset of the unit's next needed function
in the unit's own stream
([the rule](#function-order-ascending-offset-in-the-il-stream-2026-12-07)).
Otherwise it waits until the unit's functions have passed it, the template
instances of the closing batch included, and a body beyond the end of the
unit's stream comes last. So the place of such a body says how many bytes
of IL the source had read ahead of the functions around it: every header
read behind `stdafx.h` moves all of the unit's functions up against the
header's bodies.

Scratch sources against the campaign editor's `.pch` (`/O2 /Ob0`; `f1`
uses bodies from all over the header, `f2` follows it):

| Read behind `stdafx.h` | `f2` at | Last header body emitted behind `f1` | First one deferred |
| --- | --- | --- | --- |
| nothing | 0x484 | none | `CString::GetLength` (0x86e9) |
| `<vector>` | 0x9de0 | `CString::IsEmpty` (0x87d5) | `CSize::CSize(int, int)` (0xc80c) |
| 400 inline functions | 0x9b36 | `CString::IsEmpty` | `CSize::CSize(int, int)` |
| `<istream>` | 0xc897 | `CSize::CSize(int, int)` | `CPoint::CPoint(int, int)` (0xd22d) |
| `<string>` | 0xc8a9 | `CSize::CSize(int, int)` | `CPoint::CPoint(int, int)` |
| `<bitset>`, `<string>`, `<vector>`, `exceptions.h` | 0x12154 | `CFont::CreateFontIndirect` (0x11f4b) | `CBitmap::CBitmap()` (0x12283) |

Retail's objects against the tree's, from the replay with the header's
offsets shifted by S (the same as the unit's shifted by -S):

- `CampaignDoc`: `CDocument::IsModified`, `SetModifiedFlag` and
  `~CWaitCursor` (0x415b90..0x415bb0) follow `basic_streambuf`'s members of
  the closing batch, which needs S in 0x4040..0x7540.
  `ScenarioPropsCrossoverPage`: `CCheckListBox`'s destructors (0x42aa00)
  follow `bitset<145>::_Tidy`, S above 0x3807. `EditStartingBonusDlg`:
  `CSpinButtonCtrl`'s deleting destructor (0x421bf0) follows
  `~_TTypeDlgs`, S above 0xb62. `CampaignMapWnd` allows 0x6dc0 at most.
  All three had read the resource manager's headers (17,201 bytes, 0x4331)
  through `campaignmap.h`, which uses nothing of them; without that include
  the three stand as in retail and no other object's placed names move.
- `CampaignEditor`: retail has `TMemoryDC`'s destructors (0x403940,
  0x403ae0) ahead of `CDC::PtVisible` and `RectVisible` (0x403af0,
  0x403b10), so `MemoryDC.h`'s bodies stood below 0x16006 of the unit's
  stream; the source reads the resource manager's headers behind it.
  `CWnd::BeginModalState` and `EndModalState` (0x2328b, 0x2330e) follow the
  source's last function (0x2195f in the tree) and precede the template
  instances (0x27e98 and up); the two class headers that were tried in place
  of three trait-table declarations
  ([editor link](../reference/editor-link.md)) are 39 KB and put the
  source's functions past them.
- `MemoryDC` (h3ccmped): `CGdiObject::CGdiObject()` (0x109eb) follows
  `setMenuItemText` (0xe706 in the tree) and precedes
  `~TGDIObjectSelector<CBitmap>` (0x12aac). The unit can read 8.4 KB more
  or 8.9 KB less than `<string>` ahead of its functions; `<vector>` is
  21.7 KB. The map editor's object keeps `CDC::SelectObject` and `BitBlt`
  behind `setMenuItemText` either way.
- Open: `EditStartingBonusDlg`'s `CButton::CButton()` (0x421420, 0x242c2 of
  the header's stream). The dialog's constructor (0x420cf0) needs it, and
  retail emits it between `visit(const TScenarioBonusArtifact&)` and
  `visit(const TScenarioBonusSpellScroll&)`, which stand 0xe6 bytes apart
  (0x2d71b, 0x2d801 in the tree): the unit's stream ahead of them was
  37,977 to 38,207 bytes shorter than the tree's. `Editor/Hero.h` and
  `Editor/Town.h` add 39,007 there; the source uses `TTown`'s building
  traits and the hero skill tables of the two.

## Known difference

The build's objects are compiled this way; the other tools that run CL
themselves are not (the `/Z7` objects of `homm3 sema diff --source`, the
`homm3 vc6` probes and captures). They give CL checkout spellings and a
running clock, so an object of theirs can order RTTI groups and batches, and
lay out anonymous-namespace statics, differently from the build's object of
the same unit. Function bytes are the same.

## Tools

For the function order, kept in lane FO's scratch directory, not in the
tree: `a_c1xx.c` and `a_c2.c`, shims for the C1XX and C2 slots (int3
breakpoints at given addresses, hardware watchpoints, registers and chosen
memory fields logged, a dump of the front end's memory); `exo.py UNIT`
compiles a unit as the build does and lists its functions in C2's order
with their offsets, `exs.py` replays the order with the header's offsets
shifted and counts names out of retail's order, `prefix.py FILE` gives the
offset reached after each `#include` of a file.

For the address-ordered batches, kept under ignored `build/order/` of the
lane's worktree, not in the tree:

- `shim/c1xxshim.c` and `shim/build.py`: a `C1XX.DLL` that forwards to the
  pinned one (`C1XX_real.dll` in an overlay of the toolchain, as
  [the C2 shim](shim.md) does for the back end). With `HOMM3_C1XX_DUMP`
  set it patches the import slots of `VirtualAlloc` (RVA 0xbd234),
  `VirtualFree` (0xbd238) and `MapViewOfFileEx` (0xbd1c8), logs them, keeps
  freed memory (`HOMM3_C1XX_KEEP`) and after the pass writes every region
  the front end reserved, and its own image, to a file. With
  `HOMM3_C1XX_INSERTS` it hooks 0x1040de5a and records every hash insert
  (caller, table, key, value, bucket count, hash kind). Objects compiled
  through it are the same as without it.
- `tables.py` finds the generic tables in a dump and checks the bucket rule;
  `t7.py` finds a symbol by name; `v1.py` compares an object's batch order
  with the class hashes.
- `h.py` compiles one unit with every string under control (source spelling,
  include spellings, `/Fo`, directory, environment, source text);
  `e1.py` .. `e11.py` are the experiments above, `variants.py`,
  `classify.py` and `reach.py` the two measurements, `twotrees.py` the proof,
  `cmpobjs.py` the before/after comparison of every object of an image.
