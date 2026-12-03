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

## Functionless objects

Retail's Rich header counts more C++ objects than the tree first linked.
The table shows objects without any surviving function, each between two
alphabetical neighbours. Dreamcast's module roster (its `sstModule`
records, in link order, which is the same alphabetical order reversed)
names most of them; seven are units now:

| Retail entries | Between | Object |
| --- | --- | --- |
| guard 0x44f7b0 | bitmap24, bitmap816 | `bitmap8` (unit). Dreamcast defines `Bitmap8Bit` there (9 procedures); `/OPT:REF` removed all of it |
| guard 0x4d5b80 | gametypewindow, `global` | `genericresource` (unit). Dreamcast defines `TGenericResource` (constructor, destructor); removed likewise |
| mask run 0x4d5ba0, 0x4d5f70, 0x4d5f90, guard 0x4d5fb0 | `genericresource`, gzinflatebuf | `global` (unit): see below |
| 0x52bda0 (a `std::vector` at 0x69ccd8, cleanup 0x52bdd0), guard 0x52bdf0 | philai, puzzlewindow | `playvideo` (unit). Dreamcast has `playvideo` and, behind it, `precompiledheaders` in this slot; the second contributes nothing in Dreamcast. If retail linked it too, the guard may be its and the vector's source reached no `<string>` |
| guard 0x491f00 | dimensiondoorwindow, drawing | `dpnetwin` (unit). Dreamcast's `dpnetwin.obj` sits exactly there and is functionless in Dreamcast too; its one contribution is `_GUID_Heroes3` in `.rdata`, which retail holds at 0x63dc18 between dimensiondoorwindow's and dxplay's vtables. The unit defines the GUID (it was in remote.cpp) |
| mask run 0x54df90, guard 0x54e360 | rmg, recruit | `random_object_placer` (unit, `src/editor/random_object_placer.cpp` on the game profile). The map editor's RTTI spells `Editor\random_object_placer.cpp`, which sorts behind the RMG source and ahead of recruit; in the game nothing references its functions, and the linked object leaves exactly the masks, the guard and 40 bytes of `.bss`, as retail's does |
| mask run 0x59b2c0, guard 0x59b690 | soundmgr, spellbookwindow | `unnamed_59b2c0` (unit, placeholder name). Dreamcast has nothing between soundmgr and spellbookwindow and no editor source sorts there: a source added later whose surviving content is its includes (retail's `.bss` has room for one mask set and nothing else between the neighbours' objects) |

### `global`

`global.cpp` defines the game's shared globals. Its retail data is
`.data` 0x67814c..0x6783df and `.bss` 0x6972e8..0x698a3f, between
gametypewindow's and hero's contributions; Dreamcast's `global.obj`
(segment contributions 3:0xca64+0x8a0 and 3:0x2c5b4+0x1530) owns the same
objects in the same order. All 92 data claims in those ranges were moved
there from the 23 units that referenced them. `global.h` declares the seven
that no visible header declared and a unit references (`gGameCommand`,
`giDebugBuildingToBuild`, `giScreenScroll`, `giSetupGameType`,
`gbTextEntryEscaped`, `gPalette`, `gbUseWaveout`).

- `.data` and the trailing `.bss` run 0x6989c8..0x698a3b (objects with an
  explicit zero initializer, see [data layout](../vc6/data-layout.md)) give
  the definition order; Dreamcast's `.data` interleaves the two the same
  way.
- The leading `.bss` run is in name order: it reproduces only under the
  original spellings (`giSetupGameType`, `gText`, `GlobalTimer`, ...).
- Slots no claim covers, named by Dreamcast's object at the same position:
  0x6783d4 `gbAllowTextEntryEscape` (1 in Dreamcast), 0x6976e0
  `giTCPNumPlayers`, 0x697790 `giTCPType`, 0x698a00 `glMilliCounter`,
  0x698a20 `gbDontTryRedbook`, 0x698a24 `gbDontTryMIDI`, 0x698a3c
  `gbShowAllMaps`.
- The full list, one row per object with its current name, Dreamcast name,
  retail address, type agreement and what a rename touches, is
  [original-names.tsv](original-names.tsv). Retail-only objects sit in the
  name-ordered run at 0x6972ec, 0x697778 and 0x6989c4; their names are
  unknown.
- Three claims sit where Dreamcast has another name: 0x698a18
  (`giCycleType`) at `giCycleType`, 0x6989d4
  (`gbInSmackMgr`) at `gbInSmackMgr`, 0x6989c0
  (`bShowIt`) at `bShowIt`.

Objects with no guard (the source reached no `<string>`): `gzfile`
(0x4d6c50..0x4d6dbf), `tiles` (0x5bc890..0x5bc98f, Loki's `TilePoint.cpp`)
and `objnames` if it is an object of its own (0x41b500; the guard at
0x41bf00 follows forcefeedback.h's `t_create_failure` destructors).

## Sources compiled against a precompiled header

`rmg`, `objecttype`, `rmg_terrain`, `rmg_river`, `rmg_road` and
`rmg_voronoi` run the mask run first but hold its code late (see
runtime-link, "A precompiled header defers its initializers"). They are
not split objects. `objecttype`'s precompiled part also held `<iostream>`
after `terrain.h`. Where the masks land is arithmetic over the bytes of
function bodies ahead of `terrain.h` in the precompiled part; the table of
what each of the six objects requires is in runtime-link, "The back end
merges two streams by offset". `objecttype`, `rmg_river`, `rmg_road` and
`rmg_voronoi` compile that way; `rmg` and `rmg_terrain` do not yet.

### Inferred choices in those include blocks

Retail fixes how many bytes of function bodies stood ahead of `terrain.h`
in each precompiled block (the window), not which headers supplied them.
Where this tree fills a window with something the evidence does not name,
the choice is listed here, to be revisited together.

| source | window (bytes of bodies ahead of `terrain.h`) | filled by | what would replace it |
| --- | --- | --- | --- |
| `objecttype.cpp` | 61,402 to about 62,800; `<map>`, `<string>`, `<vector>` give 60,971 | `exceptions.h` (1,013) ahead of `terrain.h` | the original text of `terrain.h` ahead of its masks (lines 1 to 69 of `E:\gamedcs\terrain.h`) or of `ObjectType.h`'s includes; any 430 to 1,850 bytes give the same object |
| `rmg_river.cpp`, `rmg_road.cpp` | above 59,400 (behind the source's whole stream) | `terrain.h` as the last include of the block | the include that carried `terrain.h` in `rmg.h`'s tree (see below); every position behind 59,400 gives the same object |
| `rmg_voronoi.cpp` | 61,000 to 68,000, and `rmg.h` outside the precompiled part | not satisfied: `terrain.h` is last and `rmg.h` precompiled, so the guard precedes the masks and `TRmgVector`'s operators are deferred | a block that ends ahead of `rmg.h` |

Tested and rejected (2026-12-03): "`objecttype.h` includes `terrain.h`". It
would explain the three objects whose masks stand directly ahead of that
header's bodies (`objecttype`, `rmg`, `rmg_terrain`), but then the objects
that run the masks would be exactly the sources that reach `objecttype.h`.
In this tree: game, 19 units run the masks without reaching it (misc, exec,
inputmgr, path, initialize, strip, winmgr, quickinfowindow, soundmgr,
mainmenu, dimensiondoorwindow, text, hexcell, fly, multiplayerwindow, diff,
combatoptionswindow, netmsg and the unnamed object), and kbwin and
rmg_support reach it and run none; h3maped, 9 run them without it and 11
reach it through `Hero.h`, `GameMap.h` or `GameObject.h` and run none;
h3ccmped runs no masks at all and 8 of its sources reach it through `Hero.h`
and `GameObject.h`. Too many exceptions, with original-looking chains.
What does fit all three images: `rmg.h` reads `terrain.h` directly ahead of
`objecttype.h`. Every source that reaches `rmg.h` runs the masks in retail
(game: rmg, rmg_terrain, rmg_river, rmg_road, rmg_voronoi,
random_object_placer, singleselectionwindow, singleselectionpopups,
scenarioinfo; h3maped: the same rmg sources; h3ccmped: none reaches it),
with one exception, rmg_support, whose include of `rmg.h` is this tree's
(retail's object there is the line-placement source). Not applied yet: it
gives `rmg_terrain` its masks (K 96.5 KB, window 88.4 to 113.5), and `rmg`
needs its window of 160 bytes met besides.

## Seer hut: two objects

- Object A, 0x56bd90..0x56c58f, no mask run: the `g_seerHutTextB`
  initializer (0x56bd90), `TSeerHutTextColumn`'s and `TSeerHutQuestText`'s
  members, the `g_seerHutTextA` (0x56c030) and `g_seerHutNames` (0x56c080)
  initializers, `loadSeerHutTextColumn` (0x56c120), the `g_seerHutNameList`
  reference initializer (0x56c3d0), `InitializeSeerHutText` (0x56c3e0),
  guard 0x56c570. This tree's `seerhuttext`.
- Object B, 0x56c590..0x574e4f: mask run, `joinTextList` (0x56c960) and
  the quest classes, guard 0x574e30. This tree's `seerhut`.

Both units follow that division now. Dreamcast's `seerhut.obj` runs the
masks and holds `TSeerHut`, so object B is the original `seerhut.cpp`;
object A is a source added for Complete's spreadsheet text. It links
between `search` and `seerhut`, so its name sorted before `seerhut`
(`seerhuttext` would not).

## Definition order and position, per unit

Applied (each object's initializers now pair with retail's):

- `cmbtmgr`: the seven `SLimitData` statics in class declaration order
  (combat area, grid area, drawbridge, left hero, right hero, main
  building, upper tower; 0x462610..0x462730).
- `remote`: `chatMan`, `logFile`, `g_thisNetPlayerInfo`,
  `g_turnDuration` (0x5521c0..0x5522b0), all before `calc_crc_long`.
- `advmgr`: `g_advMapViewLimits` (0x405db0) after
  `InitializeExtraInfoText`, before `ExtraInfoUnion::get_black_box`.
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
  has not been tried. `.data` has `SoundFileCD` (0x682e7c) before
  `SoundFile` (0x682e80) and `g_soundFileCampaign` (0x682e84); ours
  defines `SoundFile` first.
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

## Name order beyond `global`

`kb` shows the same effect. Dreamcast's `kb.obj` owns 29 uninitialized
globals; compiled under their Dreamcast names (types reduced to what the
decoration needs), VC6 orders them so that the 24 with a retail claim
(0x699258..0x69961b) come out in strictly ascending retail address, none
out of place. Under this tree's names kb's own 14 of them step backwards
seven times, and `global`'s 43 twenty times. The run also says where those
objects were defined: retail and Dreamcast agree they are `kb.cpp`'s, while
this tree defines some of them in soundmgr, remote, multiplayerwindow,
misc, hiscore and others (the unit column of original-names.tsv). `advmgr`
and `remote` could not be tested the same way: the scratch generator
(`build/layout/bssnames.py`) handles only plain global types and too few
of their objects mapped to a claim.
