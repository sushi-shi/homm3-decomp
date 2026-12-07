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

## Inline bodies of a precompiled header (2026-12-07)

Under `/Yu` an inline body that came out of the precompiled header and that
a source function needs out of line is not emitted behind that function. It
waits for the closing batch, where the header's bodies come in the header's
definition order (`afx.inl` ahead of `afxwin1.inl`, `CSize` ahead of
`CGdiObject` ahead of `CDC`). A source that reads nothing but the header
defers every one of them (scratch `e1`, `e2` of lane FO against the campaign
editor's `.pch`, `/O2 /Ob0`).

The bodies EARLY in the header's definition order are emitted behind the
function after all, up to a limit that rises with what the source read
behind the header:

| Read behind `stdafx.h` | Last header body emitted behind its user | First one deferred |
| --- | --- | --- |
| nothing; 400 inline functions; 100 classes; 100 uninstantiated templates; `<memory>`, `<stdexcept>`, `<xstring>`, `<utility>` | none | `CString::GetLength` |
| `<vector>`, `<xlocale>`, `<ios>`, `<streambuf>` | `CString::IsEmpty` | `CSize::CSize(int, int)` |
| `<istream>`, `<string>`, `<bitset>` | `CSize::CSize(int, int)` | `CPoint::CPoint(int, int)` |
| `<bitset>`, `<string>`, `<vector>`, `exceptions.h` (the editors' common block) | `CRect::Width` | `CBitmap::CBitmap()` |
| the same and `MemoryDC.cpp`'s three functions ahead of `drawTransparentBitmap` | `CBitmap::GetBitmap` | `CDC::CreateCompatibleDC` |

The limit is a running count: taking the members of `<vector>`'s
`vector<bool>` out one at a time lowers it step by step, and no single
declaration carries it. What is counted was not found; ordinary classes,
inline functions and uninstantiated templates are not.

What follows from it:

- `MemoryDC` (h3ccmped). Retail emits `CGdiObject::CGdiObject()` (0x4293e0)
  in the closing batch, behind `setMenuItemText` and directly ahead of
  `~TGDIObjectSelector<CBitmap>` (0x4293f0). That needs the campaign
  editor's precompiled header (without one the body follows
  `drawTransparentBitmap`) and a source that reads `<string>` but not
  `<bitset>` and `<vector>` behind it (with the whole common block the limit
  is past `CGdiObject`). The unit reads the campaign editor's `.pch` through
  `/Yu"Editor/stdafx.h"` and a named `/Fp`; the map editor's object keeps
  `CDC::SelectObject` and `BitBlt` behind `setMenuItemText` either way.
- `CampaignEditor`: `CWnd::BeginModalState` and `EndModalState` moved from
  the tail to retail's place when two class headers were read instead of
  three declarations ([editor link](../reference/editor-link.md)). That
  reads as this limit rather than as the classes themselves; it was not
  measured again.
- Open rows of this kind: `CampaignDoc` (`CDocument::IsModified`,
  `SetModifiedFlag`), `EditStartingBonusDlg` (`CButton`'s constructor,
  `CSpinButtonCtrl`'s deleting destructor), `ScenarioPropsCrossoverPage`
  (`CCheckListBox`). Each says how much the source had read ahead of the
  function concerned; none is an address-ordered batch.

## Known difference

The build's objects are compiled this way; the other tools that run CL
themselves are not (the `/Z7` objects of `homm3 sema diff --source`, the
`homm3 vc6` probes and captures). They give CL checkout spellings and a
running clock, so an object of theirs can order RTTI groups and batches, and
lay out anonymous-namespace statics, differently from the build's object of
the same unit. Function bytes are the same.

## Tools

Kept under ignored `build/order/` of the lane's worktree, not in the tree:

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
