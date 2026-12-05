# Data layout

How VC6 places globals and statics inside one object's `.data` and `.bss`,
measured with the pinned compiler (`game_o2_mt_gr_windows` flags) on
generated test units. Each unit placed hundreds of objects of every size
and kind after `char p[n]` arrays with n = 1..17, 259, 260 and 297, and
the placement was read from the COFF symbol table. The size-from-slot proof
(see [data matching](../tooling/data-matching.md#verified-game-bytes)) uses
these rules.

## Order

- `.data` (initialized) is emitted in definition order.
- `.bss` holds two runs. Objects defined without an initializer come
  first, in an order VC6 derives from each symbol's own decorated name;
  objects defined with an explicit zero initializer (`int x = 0;`) follow,
  in definition order. Measured on a scratch source of fourteen globals,
  and visible in retail: the `global` object's `.bss` ends with 26 objects
  (0x6989c8..0x698a3b) in the order Dreamcast's `global.cpp` defines them,
  each a zero in Dreamcast's `.data`.
- The name order is a property of the names alone: renaming one local
  static moves only that static, and adding an unrelated global inserts it
  without reordering the rest (measured on the editors' cspriteframe.obj).
  A local static's name carries its scope number
  (`?kOpaqueRunCode@?8??Draw...`) and a guard's its `$S` count, so moving a
  declaration to another scope moves it and its guard. No simple
  polynomial, shift/xor, ELF or FNV hash modulo a bucket count up to 8191
  fits the measured orders.
- So the retail order of an object's uninitialized globals verifies their
  original spellings. Compiled under Dreamcast's names, in reversed
  definition order, the 45 uninitialized objects of `global`
  (`giSetupGameType` .. `bShowIt`) come out in retail's address order
  exactly, the byte flag `gbRetreatWin` flush behind `gLastFilename[351]`
  included; under this tree's `g_` names they do not. The ten `terrain.h`
  masks under Dreamcast's names (`kDirtMask` .. `kRockMask`) come out as
  Lava, Rock, Dirt, Snow, Rough, Swamp, Subterranean, Water, Grass, Sand,
  the order of every retail mask run's stores. Independent C1 runs of one
  source can still order `.bss` differently (see [inliner](inliner.md)).

## Packing

Objects are packed without gaps beyond the alignment of the object that
follows. Object sizes and section sizes are not rounded up: a `char` or
`bool` directly follows a `char[n]` of any tested length, and 82 of the
tree's `.bss` sections have a size that is not a multiple of 4.

## Placement alignment

| Object | Placed on |
| --- | --- |
| 1-byte scalar or class (`char`, `bool`, `unsigned char`, a one-char struct) | 1 |
| 2-byte scalar or class (`short`, a two-char struct) | 2 |
| 4-byte scalar, pointer, enum, `float`, 4-byte class (`std::bitset<10>`, `struct { char x[4]; }`) | 4 |
| 8-byte scalar (`double`, `__int64`) | 8 |
| Class of 8 bytes or more, whatever its members (`struct { char x[9]; }`, a 212-byte `configStruct`) | 8 |
| Any array | max(4, the element's placement) |

Arrays are 4-aligned even when the element is a `char` and the array has
one or two elements; an array of 8-aligned elements (`double[2]`,
`struct { int a, b; }[2]`, `__int64[3]`) is 8-aligned. The rules hold in
`.data` and `.bss` alike.

Classes of 3, 5, 6 and 7 bytes are placed irregularly: a
`struct { char x[3]; }` after a one-byte array sits directly behind it, but
after a three-byte array it skips two bytes; a 5-byte struct skips four
bytes from some starts and none from others. The tooling does not derive a
bound from them.

## Function-local static names

Measured on scratch units (VC6 SP3, `/O2 /Gr /GX`) against clang 21
(`--target=i386-pc-windows-msvc`), 2026-12-05:

- cl's scope number (`?x@?N??f@@...`) is a running count of the scopes the
  function has opened so far, not an identity of the static's own scope. It
  never decreases in declaration order, but its value moves with every block
  above the declaration. Two statics can tie: in
  `{ { static int y = 2; } static int y = 3; }` no scope opens between the
  two declarations, and cl gives both objects the same decorated name
  (`_?y@?3??f@@YIHH@Z@4HA` twice in one symbol table; likewise a nested
  block's `z` and the function-scope `z` declared after it). `.data` holds
  the tied pair in definition order; in `.bss` their order comes from the
  names (see Order above), so the object alone does not tell them apart.
- clang's code generator numbers the same-named statics of a function 1, 2,
  3 in declaration order, whatever their scopes, encoded as rank + 1 (`?1?`
  .. `?9?`, `?L@` for the tenth, `?BA@` for the fifteenth). libclang's
  cursor mangling does not: it writes `?1?` for every one.
- cl folds a static it never has to store (a `static int y = 3;` that is
  only read): it emits no symbol, while clang still counts it.

So the declaration rank among a function's same-named statics is the
identity the two share. `homm3.core.msvc_names` spells rank 1 with the
canonical `?1??` alone and rank k as `?1??...$DECLk`
(`msvc_names.DECL_RANK`): the labels count it on clang's AST
(`retail_labels.data.static_local_ranks`, passed to `msvc_names.data`),
`mask_names` and `compare.canonicalize` take it from the order of cl's
numbers in one object. The comparison binds a claimed family by rank only when the
candidate emits exactly as many members as the model claims and the
claimed ranks are 1..n. Otherwise, and for a tie outside `.data`/`.rdata`,
the candidate's statics keep their own spellings (a `kept-raw` sidecar row).

## Sections and contributions

Game objects emit `.data` and `.bss` sections aligned to 4, or to 8 when
they hold an 8-aligned object (every object in the tree). LINK starts each
contribution on its section's alignment. An address that is not a multiple
of 4 therefore never starts a contribution; an address that is 4 but not 8
modulo 8 can only start a 4-aligned one.

## Consequence for a buffer's size

A buffer that ends before a verified neighbour in the same contribution is
shorter than its slot by less than the neighbour's placement alignment. A
neighbour on 1 byte fixes the size; one on 4 bytes leaves three sizes open.
Where the neighbour could open another compiland's contribution, the
contribution alignment bounds the gap instead (7 when the neighbour is
8-aligned).
