# Retail link layout: what the image says about the original sources

Facts read from the retail image's code order, its CRT initializer table
(`__xc_a`..`__xc_z` at 0x65e000, 1,145 entries) and its data order. The
mechanisms are in [runtime-link](../vc6/runtime-link.md) and
[data layout](../vc6/data-layout.md); this file records what they show per
object. "Mask run" is the ten `terrain.h` initializers, "guard" the 32-byte
`std::ctype<wchar_t>::id` initializer that ends an object that reached
`<string>`.

## Reading an object from the table

An object's entries are in definition order, and each initializer's code
sits where its object is defined, between the functions around it. So the
table gives, per object: whether it included `terrain.h` (mask run first),
whether it reached `<string>` (guard last), the definition order of its
globals with dynamic initializers, and between which two functions each of
them was defined. `.rdata`/`.data` of one object are in definition order
too, which places the constant tables.

The guard always ENDS an object. A guard directly in front of a unit's
first function belongs to the previous object (tiles.cpp's old comment
read textwdgt's guard at 0x5bc870 as its own).

## Objects retail links that this tree does not

Retail's Rich header counts more C++ objects than we link. The table shows
objects without any surviving function, each between two alphabetical
neighbours; the Dreamcast module roster names three of them:

| Retail entries | Between | Object |
| --- | --- | --- |
| guard 0x44f7b0 | bitmap24, bitmap816 | `bitmap8` (Dreamcast module, 9 procedures; all unreferenced in Complete) |
| guard 0x4d5b80 | gametypewindow, `global` | `genericresource` (Dreamcast module, 3 procedures) |
| mask run 0x4d5ba0, 0x4d5f70, 0x4d5f90, guard 0x4d5fb0 | `genericresource`, gzinflatebuf | `global` (Dreamcast module, 26 procedures): defines `CTimer g_globalTimer(0)` (0x6985a8) and `std::bitset<48> g_puzzlePiecesRemoved` (0x6976e8), in that order |
| guard 0x491f00 | dimensiondoorwindow, drawing | unknown |
| 0x52bda0 (a `std::vector` global at 0x69ccd8, destructor 0x52bdd0), guard 0x52bdf0 | philai, puzzlewindow | unknown; the Dreamcast roster has `playvideo` in that slot |
| mask run 0x54df90, guard 0x54e360 | rmg, recruit | unknown; the map editor's `random_object_placer` would sort there if rmg's source was named `random_map*` |
| mask run 0x59b2c0, guard 0x59b690 | soundmgr, spellbookwindow | unknown |

`global` is why `kb` and `puzzlewindow` each run one initializer retail's
objects do not: this tree defines the timer in kb.cpp and the puzzle bitset
in puzzlewindow.cpp. The data claims that follow gametypewindow's own in
each data region (`.data` 0x677d88..0x678288, `.bss` 0x6972e8..0x6976f0,
and 0x698a04..0x698a38 around gametypewindow's 0x698a2c) are attributed to
kb, game, misc, findpath, advmgr, remote, town, cmbtmgr, winmgr and
soundmgr today. They lie in `global`'s link slot; they have not been
checked one by one.

Objects with no guard (the source reached no `<string>`): `gzfile`
(0x4d6c50..0x4d6dbf), `tiles` (0x5bc890..0x5bc98f, Loki's `TilePoint.cpp`)
and `objnames` if it is an object of its own (0x41b500; the guard at
0x41bf00 follows forcefeedback.h's `t_create_failure` destructors).

## Sources compiled against a precompiled header

`rmg`, `objecttype`, `rmg_terrain`, `rmg_river`, `rmg_road` and
`rmg_voronoi` run the mask run first but hold its code late (see
runtime-link, "A precompiled header defers its initializers"). They are
not split objects. `objecttype`'s precompiled part also held `<iostream>`
after `terrain.h`.

## Seer hut: two objects, divided differently from our two units

- Object A, 0x56bd90..0x56c58f, no mask run: the `g_seerHutTextB`
  initializer (0x56bd90), `TSeerHutTextColumn`'s and `TSeerHutQuestText`'s
  members, the `g_seerHutTextA` (0x56c030) and `g_seerHutNames` (0x56c080)
  initializers, `loadSeerHutTextColumn` (0x56c120), the `g_seerHutNameList`
  reference initializer (0x56c3d0), `initializeSeerHutText` (0x56c3e0),
  guard 0x56c570.
- Object B, 0x56c590..0x574e4f: mask run, `joinTextList` (0x56c960) and
  the quest classes, guard 0x574e30.

This tree's `seerhuttext` owns `joinTextList` (object B) and defines text A
before text B; `seerhut` owns `initializeSeerHutText` and the name-list
reference (object A).

## Definition order and position, per unit

Applied (each object's initializers now pair with retail's):

- `cmbtmgr`: the seven `SLimitData` statics in class declaration order
  (combat area, grid area, drawbridge, left hero, right hero, main
  building, upper tower; 0x462610..0x462730).
- `remote`: `g_chatMan`, `g_logFile`, `g_thisNetPlayerInfo`,
  `g_turnDuration` (0x5521c0..0x5522b0), all before `calcCrcLong`.
- `advmgr`: `g_advMapViewLimits` (0x405db0) after
  `initializeExtraInfoText`, before `ExtraInfoUnion::getBlackBox`.
- `rmg`: `g_rmgDirections` (0x530da0) before `type_progress_bar`'s
  constructor; `g_rmgShipyardWaterOffsets` (0x541910) between
  `floodConnectionRegion` and `canPlaceShipyard`.
- `rmg_terrain`: `g_rmgTerrainPatternRanges` (0x5b3a10) after its class's
  constructor; the frame tables, the ten rules (0x5b3b60..0x5b3dc9) and
  `g_rmgTerrainRules` between `TRockTraits::pickTransitionTile` and
  `initializePackedCell`, ahead of `g_rmgReflectedNeighbours` in `.rdata`.
- `resourcemanager` (all three images): `g_resourceLodSlots` (0x559150),
  `g_resourcePath` (0x559230), `g_soundHeaderDescriptors` (0x5592b0),
  `g_resourceArchiveContexts` (0x559320), `g_resourceCache` (0x559400),
  all between the two adapter `read` functions and `AddToCache`; both
  editors keep the same order.
- `tiles`: includes `TilePoint.h` only.

Not applied:

- `resourcemanager`: retail emits `TResourceLODSlot`'s constructor
  (0x5591e0) right behind the slot table's initializer and ahead of the
  cleanup thunk (0x559200) and the destructor (0x559220); ours emits it
  after them, as an out-of-line definition does. An in-class constructor
  has not been tried. `.data` has `g_soundFileCd` (0x682e7c) before
  `g_soundFile` (0x682e80) and `g_soundFileCampaign` (0x682e84); ours
  defines `g_soundFile` first.
- `artifact`: same order as retail; its two table initializers are claimed
  functions whose bytes differ.

## Template members at an object's tail

VC6 emits the member functions of class templates after the object's
ordinary functions, in the order the source first used them, and LINK
keeps the first object's copy. `adventuremapwindow` is the first game
object and keeps most of `basic_string`: retail's tail is
`basic_string::_Tidy`, `vector::_Destroy`, `basic_string::assign(const
char*, size_t)`, `vector<int>::insert(iterator, size_t, const int&)`,
`bitset<10>::_Xran`, `logic_error`'s members, `out_of_range`'s,
`basic_string::assign(const basic_string&, size_t, size_t)`, `_Eos`,
`_Grow`, `max_size`, `_Copy`, `_Split`. Ours has `_Xran` second, right
after `_Tidy`: in the original, code using a string built from a `const
char*` and a `vector<int>` insertion was parsed before `terrain.h`'s masks
first needed `bitset<10>`.
