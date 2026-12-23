# Retail link layout: what the image says about the original sources

Facts read from the retail image's code order, its CRT initializer table
(`__xc_a`..`__xc_z` at 0x65e000, 1,145 entries) and its data order. The
mechanisms are in [runtime-link](../vc6/runtime-link.md) and
[data layout](../vc6/data-layout.md); this file records what they show per
object. "Mask run" is the ten `terrain.h` initializers, "guard" the 32-byte
`std::ctype<wchar_t>::id` initializer that ends an object that reached
`<string>`.

## Complete link result (2026-12-19)

The game builds with **unmodified VC6 SP3 LINK 6.00.8447**.
After compiling the game objects, run the two commands below from
the Complete tree. The first writes the raw image. The second applies
the [reviewed release edits](../../config/retail/post-link-edits.tsv)
to 461 bytes in a separate file and compares it with the GOG executable.

```sh
homm3 link
homm3 link --post-link
```

| File in `build/exe/` | Comparison | Equal bytes | SHA-256 |
| --- | --- | ---: | --- |
| `HEROES3.candidate.EXE` | Reconstructed pre-edit image | 2,732,032 / 2,732,032 | `be59a0885795071b482ed02400a699497781d9ee684865ccde193d4f1447fc27` |
| `HEROES3.shipped.EXE` | Pinned GOG Complete 4.0 | 2,732,032 / 2,732,032 | `057c9d88e7206f6669a4615de2c6e02ab6c4e2d570a9e2badf07fe0bd6247274` |

The link uses the raw VC6 objects under `build/objdiff/base`, the retail
library order, the original timestamp and the native SP3 runtime.
The executable that Wine runs as `link-native-crt.exe` is byte-identical
to the toolchain's `LINK.EXE` (SHA-256
`9672e578fdfaa43bdb8e9c16071682988665cb90bba2904bf02f6a5576d8ffbc`).
There are no unresolved externals or duplicate symbol warnings.

All 4,830 tracked functions match in the incremental VC6 report,
including the initializer at 0x559320. Its 12 archive arrays are
namespace constants. VC6 gives them internal C names even inside
`ResourceManager`'s anonymous namespace. The source labels now resolve
those names against the owning object. The final comparison used 182
objects with current compiler input receipts. Changes to a single
profile can leave other units pending by manifest timestamp alone.

The [default font constructor](icf-array.md#the-discarded-font-constructor)
accounts for the final change of order. LINK places the hero customization
map destructor at 0x45b140. All 211 fold groups have their retail addresses.
The older [fold table](../../config/retail/icf-survivors.tsv) serves only
as a diagnostic reference. `--stock-icf` runs the same linker in a separate
output directory for existing comparison commands.

## Confidence in link inputs

**Proven** inputs survive in native evidence, such as a path in an RTTI
name. **Reconstructed** inputs follow from a compiler or linker rule
and consistent observations, such as declaration order recovered from
the initializer table. **Provisional** inputs are plausible alternatives
the evidence has yet to distinguish. Record the assumptions and the
remaining alternatives when adopting one.

The layout itself is evidence. A decorated name can constrain a compile
time, and a hash interval can distinguish meaningful names for the same
operation. Check the consequences in other objects and builds where
possible. A spare declaration, a name chosen only for its hash or a
forced address adds no evidence about the original input. Keep link
controls such as the [fold comparator](#fold-survivors-as-a-link-step-lane-ol3-2026-12-12)
separate from claims about the source.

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
| guard 0x4d5b80 | gametypewindow, `global` | `genericresource` (unit, `src/ResourceManager`). `TGenericResource` (Dreamcast and Loki: constructor, destructor) and its one caller `ResourceManager::GetResource` are restored; nothing calls them, so `/OPT:REF` removes all of it |
| mask run 0x4d5ba0, 0x4d5f70, 0x4d5f90, guard 0x4d5fb0 | `genericresource`, gzinflatebuf | `global` (unit): see below |
| 0x52bda0 (a `std::vector` at 0x69ccd8, cleanup 0x52bdd0), guard 0x52bdf0 | philai, puzzlewindow | `profile`. The [SoD profiler](od-structure.md#the-profiler-between-philai-and-puzzlewindow) and HD vector destructor identify a vector of marker pointers. Complete retains only its static lifetime and the locale guard. |
| guard 0x491f00 | dimensiondoorwindow, drawing | `dpnetwin` (unit). Dreamcast's `dpnetwin.obj` sits exactly there and is functionless in Dreamcast too; its one contribution is `_GUID_Heroes3` in `.rdata`, which retail holds at 0x63dc18 between dimensiondoorwindow's and dxplay's vtables. The unit defines the GUID (it was in remote.cpp) |
| mask run 0x54df90, guard 0x54e360 | rmg, recruit | `random_object_placer` (unit, `src/Editor/random_object_placer.cpp` on the game profile). The map editor's RTTI spells `Editor\random_object_placer.cpp`, which sorts behind the RMG source and ahead of recruit; in the game nothing references its functions, and the linked object leaves exactly the masks, the guard and 40 bytes of `.bss`, as retail's does |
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

### Ownership of the adjacent-tile table

Loki's `computeAdjacentDirs` at `0x08184ee0` retains the filename
`TilePoint.cpp` and the five parameter names in its assertions. The game
builds the same edge mask at `0x5bc910` (Chinese SoD `0x6cde60`) and
h3maped builds it at `0x4bf3f4`. Both use the clockwise offsets declared
in `include/Editor/TilePoint.h`. The original Windows game filename is
uncertain.

The game manifest currently compiles `src/Game/tiles.cpp` as `tiles` and the
editor compiles `src/Editor/TilePoint.cpp` as `TilePoint`. Sharing one
definition would require preserving the game's `tiles` object name when
the source basename differs. The label extractor uses that basename for
its claim fragments. A shared definition would also need to retain both
`akAdjOffset` addresses, `0x6a80a8` in the game and `0x5a5028` in the
editor. `VA_AT` covers the function, while the editor's placement table
currently has no entry for the offset array.

## Sources compiled against a precompiled header

`rmg`, `objecttype`, `rmg_terrain`, `rmg_river`, `rmg_road` and
`rmg_voronoi` run the mask run first but hold its code late (see
runtime-link, "A precompiled header defers its initializers"). They are
not split objects. `objecttype`'s precompiled part also held `<iostream>`
after `terrain.h`. Where the masks land is arithmetic over the bytes of
function bodies ahead of `terrain.h` in the precompiled part; the table of
what each of the six objects requires is in runtime-link, "The back end
merges two streams by offset". All six compile that way.
Chinese SoD also preserves the seventh case, `random_object_placer`.

### The game's project setting

All 145 game sources now use VC6 automatic precompilation. The
[header survey](header-boundaries.md#the-game-project) separates
the 131 files sharing the common prefix from the 14 that precompile
local includes. The extra declaration numbers in two of these files
remain provisional.

The original experiment on 2026-12-03 measured a different question.
It let VC6 precompile every leading include in every source, or
forced the same boundary everywhere. The table uses the smaller
function inventory of that revision. Across 145 objects, the experiment
counted an initializer as misplaced if it landed more than two named
functions from its retail position.

| model | misplaced initializers | exact functions |
| --- | --- | --- |
| Original trial with `/YX` on six files | 11 (`rmg_voronoi`'s open masks) | 4,597 of 4,676 |
| `/YX` on every source's whole leading block | 805 (masks deferred in all 80 mask objects) | 4,594 |
| `/YX`, one `.pch` in retail (alphabetical) build order | 805 | 4,493 of 137 that compile |
| `platform.h` and C headers precompiled, `hdrstop` behind them | 88 (the six lose their deferral) | 4,528 of 141 (`bitmap16`, `bitmap24`, `palette`, `cspriteframe` fail on `windows.h`'s `min`/`max`) |
| `<string>` precompiled, `hdrstop` behind it | 91 (the six; `gzfile` and `tiles` gain a guard) | 4,590 (`cspriteframe` x3, `OnKeyPress` lost; `OnKillFocus`, rmg's `generate` gained) |

- No `/Yc` stub was linked. The C++ compiler's Rich entry (11/8447)
  counts 145 objects in retail and in the candidate, the game's 145
  units. A stub that precompiles `<string>` also runs the
  `ctype<unsigned short>::id` guard itself (measured), and retail runs
  nothing between `profile`'s guard (0x52bdf0) and `puzzlewindow`'s
  masks (0x52be10), where Dreamcast's `precompiledheaders` sorts.
- `terrain.h` opens with `<bitset>`, about 41 KB of `<string>` and
  `<istream>` bodies, so a precompiled `terrain.h` puts its masks behind
  every function of a source whose headers are all precompiled. The 83
  objects that run their masks first did not precompile it.
- `/YX"header"` on a source that does not include the header precompiles
  its whole leading block, as `/YX` does; a reused `.pch` that is not a
  prefix of the source's includes is written again. The earlier
  `cspriteframe` source numbered its first guard `$S25` with `<string>`
  ahead of it whether read, precompiled, or reused through `/Yu` or
  `/YX`. The counter travels in the `.pch`. The [sprite and hero
  headers](../vc6/runtime-link.md) now account for the game guard at
  `$S38` without identifying the precompiled portion of the prefix.
- Complete alone cannot identify a common prefix when it changes no
  emitted body. The Chinese compiler's path case, the campaign stream
  functions and the terrain masks distinguish automatic header reuse
  from an explicit `/Yu` compilation. The original filenames and the
  full prefix remain open.

### Inferred choices in those include blocks

Retail fixes how many bytes of function bodies stood ahead of `terrain.h`
in each precompiled block (the window), not which headers supplied them.
Where this tree fills a window with something the evidence does not name,
the choice is listed here, to be revisited together.

| source | window (bytes of bodies ahead of `terrain.h`) | filled by | what would replace it |
| --- | --- | --- | --- |
| `objecttype.cpp` | 61,402 to about 62,800; `<map>`, `<string>`, `<vector>` give 60,971 | `exceptions.h` (1,013) ahead of `terrain.h` | the original text of `terrain.h` ahead of its masks (lines 1 to 69 of `E:\gamedcs\terrain.h`) or of `ObjectType.h`'s includes; any 430 to 1,850 bytes give the same object |
| `rmg.cpp` | four masks, `tryAddObject`, six | standard headers, `abstractfile.h`, `map_io.h` and `armygrp.h` precede `rmg.h` | The geometry precedes the terrain masks in SoD ([header boundaries](header-boundaries.md#the-generators-precompiled-part)). Complete still emits ten ahead of `tryAddObject`. |
| `rmg_river.cpp`, `rmg_road.cpp` | the ten masks land after the guard at 0x55ef00 or 0x55f470 | `lineplacement.h` first, then `terrain.h` for the masks and `terrain_type.h` for water and rock | SoD 3.1 emits the line placement header's bodies among the functions, ahead of the guard: the header stood low in the stream. |
| `rmg_terrain.cpp` | ten masks behind `TTerrainPlacementOp::_TImpl::~_TImpl` (0x5b76f0), ahead of the template tail | placement interface and the tile it exchanges, then `terrain.h` | the point constructor, both destructors and the masks now land in order. The tile type aliases are provisional. |
| `rmg_voronoi.cpp` | 61,000 to 68,000, with the point operations below 8,000 | `rmg_point.h` before the containers, `terrain.h` through `rmg.h` | the five operators come from the geometry header. The two file-local predicates belong to the Voronoi source |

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
What does fit all three images, and is applied: `rmg.h` reads `terrain.h`
directly ahead of `objecttype.h`. Checked against retail's initializer
tables, not against include reach alone (2026-12-03; the mask runs of each
image located by their code, ten consecutive entries of 89, 96, 97 and
seven of 95 bytes in the game and ten 39-byte bodies 0x2c apart in the map
editor, and named by the claimed functions around them):

| image | mask runs | sources that reach `rmg.h` | of those, no run in retail | runs without reaching `rmg.h` |
| --- | --- | --- | --- | --- |
| game | 90 | rmg (0x5357e0, deferred), random_object_placer (0x54df90), rmg_voronoi (0x5fdf50) | none | 87 |
| h3maped | 116 | rmg (0x499bfb), random_object_placer (0x4af2b0), rmg_voronoi (0x4cc3fa) | none | 113 |
| h3ccmped | 0 | none | none | none |

The river and road operations each test their adapter's terrain against
water and rock, including the erase path. Both images run the terrain
masks here (game 0x55ef20, 0x55f490, editor 0x4b39db, 0x4b4041).
Both sources use the line-placement interfaces directly. Reading the
whole generator through `rmg.h` or `tiles.h` also instantiates the
cell's object vector methods and moves both guards behind the masks.

The line-placement source (`rmg_support`, game 0x4f9be0, map editor
0x4587ed) runs no masks in either image: the game's table has nothing
between levelupwindow's run (0x4f84b0) and mainmenu's (0x4faed0), the map
editor's nothing between 0x45804c and 0x458fb1. Its include of `rmg.h` was
this tree's and is gone, along with `tiles.h`, which forwards to `rmg.h`.
It reads `lineplacement.h` and `TilePoint.h`, and names
`<string>` itself for the guard that ends its game object (0x4fa570).

The terrain painter (game 0x5b7900, map editor 0x4ba6b5) gets the
masks independently. The three selection-screen sources already included
`terrain.h`. Only singleselectionwindow needs the generator's progress
interface, which is declared by `progress_bar.h`.

### The generator's map adapters

The four tile records have the same size, but the constructors and the
conversions distinguish them. Loki names `TMapLineFilter::TCellInfo` and
its two constructors (0x83664f8, 0x8366504). Its `getInfo` and
`_getCellInfo` take an output pointer. The setters take a const reference.
SoD 3.1 constructs the common record in the line filter and eraser at
0x59d110 and 0x59d382. The terrain map constructs its return value from
four getters (0x5f86cc..0x5f86f0). The river and road maps call different
default constructors (0x6024d0 and 0x602570) and fill their tiles one
field at a time. In the opposite direction the line operations call
0x649eb0 and 0x64a960 to convert the filter record for the map. Mac
0x253ae0 and 0x253ba8 show the same conversions. The nested `TTile` names
are inferred. These conversions explain the field stores at 0x55edc0 and
0x55f350 without a special terrain assignment operator. The two fold
records retain the same objects and addresses.

The map comes before its road and river views in SoD 3.1 (0x5f8580..
0x5f9090) and on Mac (0x22eadc..0x22f3fc). SoD first emits the cell's object
vector at 0x622e20, then the rule's integer vector methods at 0x623110,
the prototype outline at 0x623210 and the rule vector at 0x623680.
Defining `type_obstacle_weight` in the source placed the integer methods
at 0x624930. Its definition belongs between the cell and prototype link
in the header. The game map format is only needed by the source.
Reading the Windows SDK after the generator declarations also preserves
the order of the two calls in `copy_backward` at 0x54dbc0. The earlier
SDK include reversed them and the comparison (three bytes).

The game now emits `getMapItem` and the river and road deleting
destructors between `decorateMapCell` and `decorateMap` (0x5378e0,
0x537910, 0x537940).

### The terrain and line operations

The line walker, eraser, filter, terrain painter and placement operation
all call the empty base constructor at 0x59d8e0 in SoD 3.1 (0x59d87f,
0x59dd8f, 0x649c02, 0x6bcb44, 0x6c0cd4). The Loki editor calls the same
`TUncopyable` constructor at 0x836649c from the first three and from
`TTerrainPlacementOp`. Only the filter had this base in the reconstruction.

The tile pickers' defaults survive in Loki's function strings (0x365940,
0x365ac0, 0x365fa0, 0x366100). SoD 3.1 calls the unsigned maximum at
0x6bf5f0 in all four tests of the previous tile number and at both calls
which omit it (0x6bb9e4, 0x6c0bdf). The two transition routines take
references to eight entries. The cache getter converts the packed
terrain field to `TTerrainType`. Both arguments to `getTransType`
have that type in Loki (0x817e078). Using it here preserves the
Windows bodies at 0x5b3e40 and 0x6bbda0 and the caller's code.

With the limit supplied by `<limits>`, the ten masks start at 0x5b7900
in both links. Loki's older placement code reads the editor's `GameMap.h`
and takes a map layer directly. Including it here also changes the
packed vector fill at 0x5b8060. Complete uses the abstract map.

**Proven.** SoD 3.1's line placement object emits the unsigned point
constructors at 0x59de30 and 0x59de50, the x and y setters at 0x59de90
and 0x59dec0, then the getters at 0x59def0 and 0x59df10. The extent
constructor follows at 0x59df30. Both callers of `eraseLines` pass two
tile points to that constructor, one for the origin and one for the
dimensions.

**Reconstructed.** In Complete the point constructor at 0x5b76b0 precedes
the owning pointer destructor at 0x5b76d0 and the painter destructor at
0x5b76f0. VC6 needs the complete unsigned point before the owning
`auto_ptr` specialization. Independent unsigned typedefs left the point
constructor at 0x5b78e0. Deriving the point from the extent instead put
the extent methods first in a VC6 unoptimized build of the line walker,
reversing the observed order.

**Provisional.** `TTileExtent` takes both coordinate types from
`TTilePoint::value_type`. The general extent names its two point types
`TPosition` and `TSize` since their component types can differ. This
reproduces both orders. The spelling and the use of nested typedefs
remain inferences. Without the two extent aliases VC6 interchanges two
loads in the generator's `writeMapHeader` at 0x54a134. The same change
occurs without the coastal setter that SoD calls at 0x5f74f2.

### Placing objects in the generator

SoD 3.1 reads the terrain and template of the outline's zone through
0x602fe0 and 0x602fc0 (0x5f70f7, 0x5f710a). The signed cell zone getter
at 0x5ff8f0 serves the outline and both object footprint tests. The
coastal pass calls 0x5ffff0 to update bit 21 of the word at +0x28.
The river pass reads object properties, position and trigger coordinates
through their accessors at 0x61ef8f..0x61efe7. Generation loads the
current zone once at 0x61f48d and reads the level count through the
same accessor as the header writer (0x61f392, 0x61f5b2, 0x61f7e2).

SoD 3.1's map placement at 0x5f83b0 sets the object's position by
value (0x6012b0), tests each footprint cell with the loop coordinates,
and calls the entrance and passability setters (0x601100, 0x600130).
Both paths call the cell's `addObject` at 0x5ff250. Its `push_back`
takes the address of the incoming pointer at 0x5ff25c. This accounts
for the pointer temporary in Complete's expanded calls at 0x531ea0.
The map accepts the same object pointer as its two callers.

The three-coordinate constructor and the position operations are
inline in the only source that uses them. Mac expands them even in
the road and river callers. SoD 3.1's operator at 0x5fdc00 calls the
constructor at 0x5fd6f0. VC6 emits the retained copy immediately behind
`addGuard` in the game (0x5355c0) and the map editor (0x49d2c7).
The empty constructor stays available to the random object placer.

Mac puts the field predicate (0x23482c) between the generator destructor
and placement rules, and the work list insertion (0x240e18) immediately
before the island flood. SoD 3.1 keeps each folded virtual next to its
class's other definitions. The generator constructor at 0x5ff920 reads
the progress total through a getter at 0x5ffa90 before calling the
virtual setter. Retail has four terrain initializers before
`tryAddObject`, six after, then the generator's deleting destructor at
0x536170 ahead of the terrain map destructor pair at 0x5361a0 and
0x5361b0.

The post-tested outline walks previously reproduced that order.
SoD 0x5f9bf0 and 0x5ff480 both count four turns with a test before
the body. The counted loops also reproduce every named Complete
function. With the earlier file-local helpers the game object had a
seven/three mask split and sections 322, 324, 325 put the terrain
pair first. Reading all the standard headers and shared utilities
ahead of `rmg.h` gave one/nine and changed the creature quest
generator. Reading only the standard headers first kept seven/three
and also changed that function. Both experiments were discarded.
The [array replay](icf-array.md#file-local-helpers-and-the-voronoi-source)
keeps the unresolved destructor order explicit.

### The Voronoi source

Retail keeps the point and vector operators behind `compute_voronoi_vertices`
(0x5fdcb0 through 0x5fdd40) and the terrain masks behind the final
template body. The operators must be visible early enough to be
emitted with their caller. Two readings can explain the offsets.

- The whole include block was precompiled and the point and vector types
  stood in a header of their own, read ahead of `<string>` and `<vector>`
  (58.5 KB together) and so ahead of the masks at 61 to 68 KB; `rmg.h` read
  that header too. This keeps "`rmg.h` reads `terrain.h`" as the only route
  to the masks.
- The precompiled part ended ahead of `rmg.h`, whose whole tree (about
  50 KB) then opens the source's stream and pushes the masks' place to 111
  to 118 KB. That needs a precompiled part with `terrain.h` in it and that
  much ahead of the masks, which the Voronoi source's own includes do not
  have: a `.pch` left by another source and reused (`/YX` reuses one whose
  header list is a prefix of the source's includes). The terrain-placement
  source is the only one whose window as first measured (88.4 to 113.5
  KB) overlaps, at 111 to 113.5 KB, and it is the `/YX` source compiled before this one if the
  six were compiled in name order with one `.pch`. But its include list
  would then have to be the opening of the Voronoi source's, and hold
  `terrain.h` without `rmg.h`, while `rmg_terrain`'s masks stand directly
  ahead of `objecttype.h`'s bodies as `rmg`'s do. The same reuse does not
  explain `rmg`'s window: the `/YX` source ahead of `rmg` is `objecttype`,
  whose precompiled part holds `<iostream>`'s two initializers, and `rmg`
  does not run them, so `rmg` wrote its own `.pch`.

The first reading is now implemented. The second would also need a matching
prefix in the terrain-placement source.

The two predicates have stronger evidence. Mac puts orientation
(0x25c2b4) and squared distance (0x25c3b4) before `isPointOnSegment`
(0x25c3ec). Both have direct calls and no incremental jump in SoD.
Defining them as file-local functions in the Voronoi source lets
VC6 expand the early uses and retain both bodies after `insert`
at 0x5fdae0 and 0x5fdb10. That order previously looked like evidence
for header inlines. Only the operators still need the early geometry
header. The map editor expands orientation everywhere.

## Seer hut: two objects

- Object A, 0x56bd90..0x56c58f, no mask run: the `g_seerHutTextColumns`
  initializer (0x56bd90), `type_quest_text_set`'s and `type_quest_text`'s
  members, the `g_questGuardTextColumns` (0x56c030) and `g_seerHutNames` (0x56c080)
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
- `remote`: `chatMan`, `logFile`, `gsThisNetPlayerInfo`,
  `g_turnDuration` (0x5521c0..0x5522b0), all before `calc_crc_long`.
- `advmgr`: `mapLimits` (0x405db0) after
  `InitializeExtraInfoText`, before `ExtraInfoUnion::get_black_box`.
- `rmg`: `g_rmgDirections` (0x530da0) before `type_progress_bar`'s
  constructor; `g_rmgShipyardWaterOffsets` (0x541910) between
  `floodConnectionRegion` and `canPlaceShipyard`.
- `rmg_terrain`: `TRockTraits::_s_kGroundShapeMap` (0x5b3a10) after its class's
  constructor; the frame tables, the ten rules (0x5b3b60..0x5b3dc9) and
  `g_rmgTerrainRules` between `TRockTraits::pickTransitionTile` and
  `initializePackedCell`, ahead of `g_rmgReflectedNeighbours` in `.rdata`.
- `resourcemanager` (all three images): `g_resourceLodSlots` (0x559150),
  `LODPath` (0x559230), `g_soundHeaderDescriptors` (0x5592b0),
  `g_resourceArchiveContexts` (0x559320), `g_resourceCache` (0x559400),
  all between the two adapter `read` functions and `AddToCache`; both
  editors keep the same order.
- `tiles`: includes `TilePoint.h` only.
- `resourcemanager` (all three images): SoD pairs each adapter's out-of-line
  `write` with its own `read` at 0x63ee60/0x63eea0 and 0x63eec0/0x63ef00.
  Complete has the surviving
  body at 0x559140 between the LOD read (0x559110) and the slot table's
  initializer (0x559150), the map editor at 0x4daca0 between 0x4dac80 and
  0x4dacc0. An in-class body came out with the vtable. Keeping each
  adapter together makes the LOD write the only possible survivor.
  The game also folds `CHeroWindowEx::OnWidgetDeselect` into that group.
- `adventuremapwindow`: `g_aiSleepHotkeys` and `g_aszSleepIcons` are
  defined between `SetElevationToggleImage` and `SetSleepImage`: retail's
  `.data` runs `g_aszElevationIcons` (0x65f22c), the first function's
  `previousLevel` (0x65f234), `g_aszSleepIcons` (0x65f238), the second's
  `previousImage` (0x65f240).
- `gametypewindow`: `NewLoadPic` (0x6780e8) ahead of
  `lastIMHoverID` (0x6780f0).
- `adventuremapwindow`: `Open` catches `const
  force_feedback::t_enclosure::t_create_failure&` (retail's handler record
  0x647df0: adjectives 9, type descriptor 0x65f2b0 in that object's own
  `.data`); the class is declared in `forcefeedback.h`.
- `objecttype`: the slot-traits destructor's body is in the class in
  `objecttype.h`; the game object has the deleting destructor behind the
  masks and ahead of `<iostream>`'s pair, as retail (0x516560).
- `wingraph`: `ResizeWindow` behind `DDRestoreSurfaces`, its Dreamcast
  place: the order of USER32's names in the import table
  ([external order](../vc6/external-order.md)).

Not applied:

- `resourcemanager`: retail emits `t_lod_traits`'s constructor
  (0x5591e0) right behind the slot table's initializer and ahead of the
  cleanup thunk (0x559200) and the destructor (0x559220); ours emits it
  after them, as an out-of-line definition does. An in-class constructor
  has not been tried. `.data` has `SoundFileCD` (0x682e7c) before
  `SoundFile` (0x682e80) and `g_discSoundFile` (0x682e84); ours
  defines `SoundFile` first.
- `artifact`: same order as retail; its two table initializers are claimed
  functions whose bytes differ.

## The Victor library

`victor.lib`'s members follow every game object in LINK's pull order; the
member boundaries, their order and the partially identified data records are
derived in [victor-library.md](../vc6/victor-library.md), "Library members".
Fourteen units stand for retail's fifteen members with linked content (the
colour-reduction member's tables are written in `onebit`). Bytes copied
from retail preserve the parts of four records whose consumers were discarded.
The table records the two inferred placements that remain. The lock
assignment (lock 0 `wtaverage` .. 7 BMP), the print member's 64 bytes of
`.rdata` and 120 bytes of `.data`, and the colour tables (0x644130..0x644450,
now the palette member's, `victor_palette`) are no longer inferred: the
period Victor DLLs fix them (victor-library.md, "Period copies of the
library").

| choice | window | measured | what would replace it |
| --- | --- | --- | --- |
| 40 bytes at 0x68d628 and 232 bytes at 0x68d658 in `savetif` | the TIFF member, or a lock member's of its own ahead of the TGA member | same bytes either way | the code that read them (both share TIFF's PackBits code 0x8005) |

## Import libraries and dropped imports

Measured with scratch links (2026-12-04, lane GL; `build/layout-gl/iat`,
ignored) and checked against the whole game link:

- **IAT order.** LINK sorts every `.idata$5` contribution in load order
  by DLL name (`strcmp`) with MSVCRT's `qsort`
  (`icf_survivors.vc6_qsort`). The array holds each loaded import's thunk
  slot and each DLL's null-thunk member at its load position, and also
  the imports `/OPT:REF` later leaves out of the table (their only
  referrers were dropped COMDATs): they take part in the sort and then
  vanish. A DLL's slot order is what the unstable sort leaves for equal
  keys, so it is a function of the whole sequence of keys: one import more
  or less anywhere moves slots in every DLL. Long-format import members
  behave as short ones. The model predicts all 274 slots of the
  candidate's IAT from linksim's load order (the editor lane's
  `build/editor-link/s5/linksim.py`) and 14 of 25 in a scratch link if the
  dropped imports are left out (25 with them).
- **Rich `Import0` (1/0)** counts every loaded short import object, dropped
  ones included (scratch: 31 = 25 in the table + 6 dropped).
- **Retail's libraries.** Retail counts 69 objects without `@comp.id`: 21
  Victor members (victor-library.md), cguid, dxguid, and 46 members of
  mss32's and smackw32's import libraries in the old long format (31 + 11
  imports, a descriptor and a null thunk each), and only two `Linker600`
  8168 descriptor pairs (binkw32, IFC20). LINK 5.10 (VC5 SP3) already
  stamps `@comp.id` 2/7303 on every long-format member, which retail has
  none of, so the two came from an older tool.
  `homm3.build.import_libraries` writes them in that format
  (config/retail/import-libraries.tsv `long-format`).
- **Dropped imports: d = 39** (corrected 2026-12-05, lane IM). Retail's
  1/0 is 270 and its table holds 274 imports: 42 from the long-format
  mss32/smackw32 members and `DirectDrawCreate`, which DDRAW.LIB also
  supplies as a long-format member (Rich 19/9049, equal in both images).
  So retail loaded 270 - (274 - 43) = 39 short imports that `/OPT:REF` then
  dropped. The candidate loads 4 (`FatalAppExitA`, `TlsFree`,
  `GetCurrentThread`, `SetConsoleCtrlHandler`, all LIBCMT's), so 35 are
  missing. Each is a function the original objects compiled and the image
  does not hold. Its name is not recoverable from the image (no orphan
  hint/name strings remain); its DLL and its run are (below).
- **winfile.** Dreamcast's `winfile.obj` has GetLastError, UpdateError,
  Rename, SetAttribute, GetAttribute and fourteen CFindFile methods with no
  retail body. Restored (dropped by `/OPT:REF`), they put
  `GetFileAttributesA` ahead of `WriteFile` and `FindClose`,
  `FindFirstFileA`, `FindNextFileA` at the end of KERNEL32's first run, as
  retail's pull order has them.

### Where the dropped imports were loaded (lane IM, 2026-12-05)

Scratch and tools: `build/imports-im` (ignored; NOTES.md there).

- **Hint/name order is load order.** LINK writes the hint/name records
  (`.idata$6`) unsorted, in load order across all DLLs: on the candidate
  game link they equal linksim's import order for all 264 named imports.
  Retail's load order of its present named imports is therefore read off
  the image; only ordinal imports (WSOCK32's ten), null thunks and dropped
  imports are unknown.
- **Runs.** LINK pulls import members one library scan at a time, so the
  load sequence is a series of runs, each of one DLL: the game's is
  VERSION, WINMM, mss32, smackw32, DDRAW, WSOCK32, KERNEL32, USER32,
  GDI32, ADVAPI32, SHELL32, ole32, binkw32, IFC20 (pass 1: the objects'
  references), then KERNEL32 and GDI32 again (pass 2: references of the
  Victor and LIBCMT members pulled in pass 1). Retail's named order has
  the same runs. A DLL's null thunk ends its first run (the descriptor is
  appended to the unresolved list behind the run's own references).
- **The permutation depends on run lengths only.** The `qsort` compares
  DLL names alone, so the IAT is a function of the run-length vector, and
  a dropped import is +1 to one run. For a vector, each DLL is feasible
  when some placement of its dropped imports inside their runs (null thunk
  and LIBCMT's four known drops fixed) makes its present imports, in
  retail's load order, land in retail's slots. The test reproduces the
  candidate's own table for every DLL of the three images. The Rich
  header is masked with a checksum over all its entries, so its bytes only
  drop once every count matches.
- **No invisible DLL.** A DLL whose imports are all dropped leaves the
  table entirely (scratch link), but Rich 19/8034 (each DLL's descriptor
  and null-thunk members) is equal in all three images, so every dropped
  import belongs to a DLL the table names.
- **Game (35 insertions).** With the editors' Victor result below as a
  floor (pass-2 GDI32 at least 10), the vectors with insertions in WINMM
  (up to 3), KERNEL32 and USER32 pass 1, GDI32 pass 1 (up to 5), ADVAPI32
  (up to 4), IFC20 (up to 10), KERNEL32 pass 2, a new pass-2 USER32 run
  (up to 15), GDI32 pass 2 and a pass-3 KERNEL32 run (up to 10) have
  exactly two solutions (24 million tested): KERNEL32 pass 1 **+2**, IFC20
  **+1**, a pass-2 USER32 run of **2**, and KERNEL32 pass 2 / GDI32 pass 2
  **+9 / +21** or **+11 / +19**. So the game objects' dropped code named
  two KERNEL32 functions and one IFC20 import that retail does not hold,
  and nothing new from USER32, GDI32, ADVAPI32 or WINMM; the other 32 are
  pass-2 imports of library members that only dropped code reached. VERSION,
  WSOCK32, SHELL32, ole32 and binkw32 were held at 0.
- **Editors.** Every named import is already in retail's load order
  (imports-pull 398/398 and 444/444); the whole IAT difference is the
  dropped imports (Rich 1/0: h3ccmped 504 against 490, h3maped 526 against
  514). The search over every run (small DLLs capped at
  1 to 3) finds exactly one solution per editor (complete searches,
  10,062,410 vectors for h3maped, 30,421,442 for h3ccmped): h3ccmped pass-2 KERNEL32
  **+3** and pass-2 GDI32 **+11**, h3maped **+2** and **+10**, every pass-1
  run unchanged. The editors' dropped imports are all imports of library
  members pulled in pass 1 (Victor's, and h3ccmped's extra LIBCMT member's
  one KERNEL32 import).
- **Rich, all three images.** 0/0 was retail +7 everywhere (69/62, 80/73,
  80/73): seven Victor members that only dropped code reached. Lane VR2's
  print and view cascades restore exactly seven (`copy`,
  `resize`, `rgbtopal`, `victor_mediancut`,
  `victor_colorreduce`, `victor_palette`, `victor_palconv`); 0/0 now
  matches in all three images, with `savepcx` (which the game's dropped
  `Bitmap8Bit::exportPCXFile` names) inside the `pcxinfo` member. Victor's
  objects are `/Gy` (every `.text` a COMDAT), and LINK keeps a loaded
  member's non-COMDAT sections while dropping its unreferenced COMDATs
  (scratch link), so such a member leaves only its data. The editors' pass-2
  result (+10/+11 GDI32, +2 KERNEL32) is the same library code, consistent
  with Victor's file and GDI routines (the dropped writer of
  `g_victorCreateDibSection` with `GetVersion`, `LoadLibraryA` and
  `GetProcAddress`, `savepcx`, which Dreamcast's `Bitmap8Bit::exportPCXFile`
  calls). There is no native body for any of them. Other differences: the
  game's 10/8168 +2 (LIBCMT C members), the editors' 11/8447 +2 (C++
  objects; +1 since `genericresource`, below), 12/7291 +1 (an OLDNAMES
  alias) and h3ccmped's 10/8168 +1.

Open items (inferred, no evidenced body yet):

| image | run | DLL | count | lead |
| --- | --- | --- | ---: | --- |
| game | pass 1 | KERNEL32 | 2 | dropped game code; Dreamcast's `mmdbf` (csprite) and `inputManager::FocusTheWidget` call `OutputDebugString` (absent from retail) but are controller/debug code |
| game | pass 1 | IFC20 | 1 | restored: `t_enclosure::t_impl::change_parameters` (`CImmEnclosure::ChangeParameters`), dropped by `/OPT:REF`; the /Od SoD 3.1 build keeps it (below) |
| game | pass 2 | USER32 | 2 | new run: Victor members (USER32 functions no game object imports) |
| game | pass 2 | KERNEL32, GDI32 | 9+21 | Victor's members and LIBCMT's two; since lane VR4 (TIFF) only this solution fits the candidate's runs, Victor's GDI32 +21 is loaded and one pass-2 KERNEL32 import remains (the two missing LIBCMT members) |
| editors | pass 2 | KERNEL32, GDI32 | see above | Victor's seven members; h3ccmped's extra KERNEL32 import is its extra LIBCMT member |

The editors' two C++ objects (lane IM2, 2026-12-05): `GetResource`,
restored in `resourcemanager.obj` (Dreamcast resourcemanager.cpp:438, Loki
between `SetPixelFormat` and `GetBitmap816`), names `TGenericResource`'s
constructor, so the Libraries archive loads `genericresource` in both
editors although `/OPT:REF` drops every function of it: 11/8447 is now
retail -1 in each (h3maped 284 of 285, h3ccmped 153 of 154). The member
runs no initializer, and neither retail editor has an unmatched one
(`initializers` 0 before and after). Nothing references `Bitmap8Bit`
(Loki compiles it unreferenced), so a Libraries `bitmap8` would not load;
the second object is open: Loki's file list names no other Windows
source we lack (all its files map to units except `Bitmap8.cpp` and the
Linux `cppbridge.cpp`).

What remains per tool id after it (retail minus candidate; measured again 2026-12-06, lane LX):

| tool id | game | h3maped | h3ccmped | leads |
| --- | ---: | ---: | ---: | --- |
| 0/0 (Victor) | 0 | 0 | 0 | closed by lane VR2's cascades ([victor-library](../vc6/victor-library.md)) |
| 1/0 (short imports) | 4 | 0 | 0 | the game's four open runs above; the editors' Victor imports are loaded |
| 10/8168 (LIBCMT C) | 2 | 0 | 1 | game: members of the dropped Victor or game code (pass 2); h3ccmped: one member whose one KERNEL32 import h3ccmped does not otherwise name (single-import candidates include `_getpid`, `_mkdir`, `_chmod`, `_rmdir`, `_strdate`, `_strtime`, `_getdrives`, `_beep`/`_sleep`) |
| 11/8447 (C++) | 0 | 1 | 1 | open |
| 12/7291 (OLDNAMES) | 0 | 0 | 0 | closed by the `strdup` app-name copies (confirmed by the 2026-12-06 links) |

OLDNAMES: each editor loads one alias member (`_stricmp`, from three
Libraries members) where retail loads two, and LIBCMT does not grow in
h3maped, so the second alias names a CRT function both editors already
link. The only alias targets the editors' own objects call by their
underscore names are `MapEditor.obj`'s and `CampaignEditor.obj`'s
`_strdup` (`_tcsdup` in each `InitInstance`, three calls each), so one of
them was spelled `strdup` in each editor. The app-name copy now is (the
registry and profile copies keep MFC's documented `_tcsdup(_T(...))`
idiom); both objects reference `_strdup` and the function bytes are
unchanged (2026-12-06; the linked count is checked at the next full link).
Nothing native spells those calls (Loki's InitInstance is GTK code). The other aliases whose targets both
editors load (`strcmpi`, `strnicmp`, `strrev`, `getcwd`, `itoa`, `open`,
`read`, `write`, `close`, `lseek`) would need a call the editors' objects
do not make.

### Measured again (lane LX, 2026-12-06)

Fresh objects of all three images, linked from the tree at 0fbf1d859 (scratch
`build/lx`, ignored; `/VERBOSE` logs there). The IAT model above (one
`qsort` over every loaded `.idata$5` contribution, null thunks and dropped
imports included, keyed by the member's DLL name) reproduces every named
slot of all three candidates from the verbose load order.

- **h3maped: imports 0, Rich 1/0 equal.** Only 11/8447 is short (284 of
  285).
- **h3ccmped: 1/0 equal, imports 15** (USER32 slots 10..24). Every named
  import is present; retail's load order differs in one place:
  `ClientToScreen`, `GetDC`, `ReleaseDC`, `GetWindowDC`, `BeginPaint`,
  `EndPaint` (MFC `wingdi.obj`'s) come right after `wincore.obj`'s
  `LoadIconA` in retail and after `cmdtarg.obj`'s
  `GetMenuCheckMarkDimensions` here. So retail's library scan loaded
  `nafxcw:wingdi` before `winocc` (the candidate: dlgcore, appdlg, appcore,
  wincore, strcore, winocc, cmdtarg, wingdi), i.e. a `wingdi` symbol stood
  in the unresolved list ahead of `CWnd::OnAmbientProperty`. The list
  begins with `CampaignEditor.obj`'s externals, where `TSplashWnd`'s vtable
  (`OnAmbientProperty`) precedes `CBitmap`'s. The data agrees: retail's
  `CampaignEditor.obj` emits `CGdiObject`'s RTTI ahead of `TSplashWnd`'s
  (`data-order`), and MFC's `wingdi` data precedes `cmdtarg`'s. Every
  function of the unit is exact, so what put `CBitmap` first in the
  original object is open.
- **Game: 266 of 270 short imports**, the four of the table above
  (KERNEL32 pass 1 +2, IFC20 +1, pass-2 KERNEL32 +1 with LIBCMT's two
  members, 10/8168 176 of 178). The IAT difference (153) is their
  permutation; nothing else differs.
- **Literals of dropped code.** A string literal is a pick-any COMDAT, so
  the first object that defines it keeps it even when its referrer is
  dropped, as long as a kept member names the same literal. Retail keeps
  LIBCPMT `fiopen.obj`'s mode strings in game objects: `"w"` at 0x6830a0
  behind resourcemanager.obj's `GetBackdrop` (and four zero bytes), `"a"`
  and `"r"` at 0x68c844/0x68c848 behind window.obj's `jktext.txt`. Neither
  source has such a literal: both objects held code (dropped by
  `/OPT:REF`) that opened a file. For resourcemanager the lead is
  Dreamcast's `ResourceManager::Report(const char* filename)` at line 2404,
  whose sixteen lines Dreamcast compiles out; window.cpp has no Dreamcast
  candidate.

### Where each dropped import stood (lane FX, 2026-12-07)

`homm3 verify import-slots LOG` reads the load order of a `/VERBOSE` link
and predicts the table (it reproduces all three candidates' tables slot for
slot). With `--runs DLL:N=+K` it takes the candidate's load order with
retail's run lengths and solves, DLL by DLL, which load positions were
dropped imports so that the others read retail's slots: the kept positions,
in the order the sort leaves them, must be order-isomorphic to retail's
slots read as load ranks. For the game, with the vector above
(`--runs KERNEL32.dll:1=+2 --runs IFC20.dll:1=+1 --runs KERNEL32.dll:2=+1`),
every DLL has a solution, and the solutions place the dropped imports:

| run | dropped | loaded after | which names |
| --- | ---: | --- | --- |
| KERNEL32 pass 1 | 2 | #1: one of `GlobalAlloc` .. `InitializeCriticalSection`; #2: one of `DeleteFileA` .. `FindNextFileA` (135 = 9 x 15 placements) | #1 an object from `dxplay` (behind its `GlobalAlloc`) to `mousemgr` (ahead of the first `TCSLock` user, `SetPointer`); #2 an object from `multiplayerwindow` (behind `DeleteFileA`) to the last one. Both are functions the objects emitted and `/OPT:REF` dropped: an external only optimized-away code names is not listed (probe: a call behind a constant-false inline, a dead store's branch, an empty loop and code behind `return` leave no undefined symbol) |
| IFC20 | 1 | `??1CImmEnclosure@@UAE@XZ`, the last import of the run (one placement) | code of `ForceFeedback.cpp` compiled behind `CImmEnclosure`'s scalar deleting destructor (0x4b6c30): a member of the effect holder or the enclosure the game never calls |
| KERNEL32 pass 2 | 13 | #1 ahead of `GetProcAddress`; #2..#8 among Victor's and LIBCPMT's (`GetVersion` .. `HeapReAlloc`); #9 `ResumeThread`; #10..#13 LIBCMT's four (5,184 placements) | #1..#8 are Victor's eight, in the candidate's order once `FreeLibrary` leads (below); #10..#13 are `FatalAppExitA`, `TlsFree`, `GetCurrentThread`, `SetConsoleCtrlHandler` where the candidate has them. **#9 is the missing one**: loaded right behind `thread.obj`'s `ResumeThread` and ahead of `wincrt0.obj`'s `GetModuleHandleA`, so a LIBCMT member that entered the search directly behind `_beginthread` and imports one KERNEL32 function nothing else names. Its symbol was first named by `soundmgr.obj` behind `_beginthread`, or by a later object (`window.obj`'s dropped file code, below, is one) |
| USER32 pass 2 | 2 | `BeginPaint` (one placement) | as the candidate |
| GDI32 pass 2 | 21 | at least three behind `CreateCompatibleDC`, two more behind `SelectObject` or later | Victor's; the candidate's order is among the 4,436 |

- **Victor's `FreeLibrary` leads the pass-2 run.** Retail has a dropped
  import ahead of `GetProcAddress`, `LoadLibraryA`, `GetVersion`. The
  library initializer (`victorLibMain`, a body `/OPT:REF` drops) is the
  only place the member names those three and `FreeLibrary`, and an object
  lists a function's externals in reverse order of first relocation, so
  the `FreeLibrary` call lies behind the lookups: attach handled ahead of
  detach. With the detach test first the member listed `FreeLibrary` last
  and **no** placement of the four missing imports reproduced retail's
  table; with attach first the candidate's whole load order is consistent
  with retail and exactly the 135 placements of the table remain (a search
  over every position of the four, 1.2 million tables). `imports` 153 ->
  151; both editors link to the same bytes as before.
- **`winfile`'s two bodies.** `File::Rename` and `File::SetAttribute` have
  no retail body, and Dreamcast compiles both hollow: `Rename` emits
  nothing on lines 98..105, between its second existence check and `return
  true`, and `SetAttribute` is the bare failure return over six lines.
  `winfile.obj` is inside both open windows: its pass-1 names
  (`GetFileAttributesA` .. `FindNextFileA`) are in #2's range of pass 1,
  and a CRT function it names behind `_access` loads its member between
  `access.obj` and `wincrt0.obj`, which is #9's place. With `Rename`
  calling the C library's `rename` (as `Exists` calls `_access`; LIBCMT's
  `rename.obj`, `/Gy`, no data, imports `MoveFileA`) and `SetAttribute`
  calling `SetFileAttributesA` (as `GetAttribute` calls
  `GetFileAttributesA`), the object lists `SetFileAttributesA` ahead of
  `GetFileAttributesA`, LINK loads `rename.obj` behind `access.obj` and
  discards both imports, and retail's table is then two imports away: a
  search over both positions leaves nine placements, the IFC20 one fixed
  and the KERNEL32 one in #1's window. The import names themselves cannot
  be read from the image (any KERNEL32 function at those two places gives
  the same bytes); the calls are the ones the class's other members make.
  Rich `1/0` 266 -> 268 of 270, `Utc12_C` 8168 176 -> 177 of 178,
  `imports` 151 -> 124, `winfile` 14/14 exact.
- **What still separates the game's table from retail's**: one KERNEL32
  name in an object from `dxplay` to `mousemgr` (`error`, `exec`, `game`,
  `hiscore`, `initialize`, `inputmgr`, `kb`, `kbwin`, `lodfile`, `misc`
  and `mousemgr`'s head are in that stretch), one IFC20 name in
  `ForceFeedback.cpp` behind the enclosure's deleting destructor, one more
  LIBCMT C member without data that needs no new import (anywhere; it was
  `fgets.obj`, [below](#the-four-that-were-left-lane-fi-2026-12-07)), and
  the `AIL_open_stream` / `AIL_set_stream_loop_count` transposition in
  `soundmgr` ([external order](../vc6/external-order.md)). None of the
  names is in the image; each needs the dropped caller's source.

### The four that were left (lane FI, 2026-12-07)

What the section above left open, with the evidence found for each. Scratch
downloads are in `/home/sheep/src/homm3-orig/ifc-research` (each directory
with its `SOURCE.txt`); nothing of them was executed.

- **The `soundmgr` transposition is closed.** A play-only worker,
  `ThreadResumeStream`, stood between `GetMP3Position` and
  `ProcessStopAndPlayMP3` ([external order](../vc6/external-order.md): the
  order needs a body there that opens a stream and then starts it without a
  loop count, and Dreamcast's line table leaves ninety source lines
  unrecorded at that place). `imports-pull` 263 -> 264 of 264: every named
  import of the game is now in retail's load order; `imports` 115 -> 113,
  `soundmgr` 29/29 exact. A dropped COMDAT also changes the array LINK's
  ICF sort reads, so survivors of unrelated fold groups move with it
  (`code-order` 220 -> 221, same-offset bytes 281,358 -> 282,153); that is
  the unstable sort of [fold survivors](#fold-survivors), not this body.
- **IFC20: restored (lane OU, 2026-12-07).** The IFC 2.0 SDK (headers,
  IFC20.dll 2.0.3, IFC20.lib) is on the Logitech WingMan Force Feedback
  Mouse SDK CD; `vendor/ifc-2.0.3` holds the headers and the DLL's 323
  export names, and `config/retail/imports/ifc20.def` names the 309 C++
  ones. The import order predicts a nonvirtual call after the constructor.
  In Chinese SoD 3.1 the constructor and destructor of
  `force_feedback::t_enclosure::t_impl` precede `get_boundary` (0x535020),
  `move` (0x5350e0) and `change_parameters` (0x5351c0). The last calls
  `?ChangeParameters@CImmEnclosure@@QAEHPBUtagRECT@@JJKKKKKKPAVCImmEffect@@J@Z`.
  The public `t_enclosure` forwards those operations at 0x5353f0,
  0x535530 and 0x535570. Nothing calls the forwarders. The object retains
  the import even though the final link discards those functions.
  The [Chinese jump table](od-structure.md#deleting-destructors)
  distinguishes the two classes.
  The build's other extra IFC name, `CIFCErrors::SetErrorHandling`, is an
  IFC 2.1 export: IFC 2.0 defines it inline over a data member, and
  `t_initializer` already calls it. The inline `t_impl::start` and
  `stop`, emitted behind the holder's `start` and `stop` there, are
  restored as well (both holder bodies stay exact).
- **KERNEL32, pass 1 (#1): a candidate restored (lane OU, 2026-12-07).**
  The unoptimized Chinese SoD 3.1 game (`versions/sod-chs-2000`,
  `homm3 odbuild`) opens game.cpp with a variadic trace, 0x538e10:
  `vsprintf` into a 4 KB buffer, then `OutputDebugStringA` of it and of
  `"\n"`. Its callers there (SaveGame, LoadGame, TransmitSaveGame,
  ReceiveSaveGame, the combat AI's moves and shots, GoBerserk,
  soundManager::Close) pass format strings Complete does not contain, so
  the calls are compiled out of the release build; a body defined
  unconditionally is still emitted, dropped by `/OPT:REF`, and leaves
  game.obj naming `OutputDebugStringA`, which retail's table lacks: one
  KERNEL32 name from an object between `dxplay` and `mousemgr`. It is
  restored as `DebugOut(char*, ...)`. The Chinese jump at 0x538e10 fits
  `?DebugOut@@YAXPADZZ` at 1916 within 1916–1917. The name is inferred.
  Its `/Od` body matches all 29 instructions. The other KERNEL32 extras
  belong to the localized release and its debug runtime.
  `GetTickCount` (font) and `GetFileSize` (0x5863b0, an "Init Font Error"
  loader) are the localizer's Chinese font code, the rest debug-CRT names.
  Earlier narrowing, kept for the record: Still one name, of an object from `dxplay`
  (behind `GlobalAlloc`) to `mousemgr`. Narrowed, not found:
  - It is not a name retail's table holds (a kept import named there would
    stand in the first run of the hint/name records).
  - It is not named by a source the editors also link (`error`, `font`,
    `gamecontext`, `genericresource`, `gzfile`, `gzinflatebuf`, `lodfile`),
    as far as the editors' objects list what the game's do: both editors'
    run lengths are solved with no dropped pass-1 KERNEL32 import.
  - Dreamcast's bodies of the stretch call two Win32 functions retail
    lacks, `GlobalMemoryStatus` (`NewfullMap::calc_cell_extra`,
    mapcell.cpp:4197) and `OutputDebugStringW`
    (`inputManager::FocusTheWidget`, inputmgr.cpp:309); the first is inside
    a function retail keeps without the call, the second in the console's
    controller navigation. Neither is an emitted-and-dropped body.
  - A later link of the game exists unprotected: the Polish 2004 edition's
    `Heroes3.exe` (archive.org `heroes3-pl-retro-portable`, 2,744,320
    bytes, SHA-256
    `b516794cb89719941d9cde51dbab6113f9ee3571eaca050aaf33f036d2226fba`,
    TimeDateStamp 0x40e04aad, compiler build 9782 objects in its Rich
    header, 265 named imports). Its first-run load order is retail's except
    that `GetFileAttributesA` is pulled behind `GlobalAlloc` and ahead of
    `DeleteCriticalSection`, by retained code at 0x4ec9b0: the game-context
    unit's directory probe (`detectGameContext`, an empty body in Complete),
    which in that build tests five files of the directory it is given
    (`h3blade.exe`, `data\h3ab_bmp.lod`, `data\h3ab_spr.lod`,
    `data\h3ab_ahd.snd`, `data\h3ab_ahd.vid`; the names are XOR-encoded in
    `.data`) and stores context 3 over a static default of 2.
    [The English and Chinese SoD builds](../versions/sod-3.1-chs.md#installed-game-detection)
    perform the same check for Armageddon's Blade. Complete has the empty
    body in the game and map editor. The campaign editor has no caller.
    GetFileAttributesA remains among Complete's imports, so this probe
    cannot account for the dropped import.
- **The LIBCMT C member without data.** Every C-library call of every
  Dreamcast body (9,684 procedures) was read against the members the
  candidate loads: the ones it does not load are `div` (the console's
  padded surface pitch in `Bitmap816` and `BMCreateSurface`, code Complete
  does not have), `pow` (`ReadDirectInputDevices`), the wide conversions
  and the SH4 arithmetic helpers. No native body names the missing member.
  h3ccmped's one (10/8168, 200 against 199) was not found either.
  **Found (lane OR):** the game's is `fgets.obj`, loaded by `winfile.cpp`'s
  `CTextFile::ReadLine`, a class Dreamcast does not compile and the /Od SoD
  3.1 game keeps whole; h3ccmped's is `fprintf.obj`, loaded by
  `ResourceManager::Report`. Both bodies are dropped; retail's "a"/"r" and
  "w" literals in `winfile.obj`'s and `resourcemanager.obj`'s `.data` show
  them ([editor link](editor-link.md), 10/8168 closed). The game's Rich block
  now equals retail's.

### Initialized data beyond `data` (lane LX, 2026-12-06)

`data` compares each contribution at its own retail address. After
978ab52b0 (combatMusicFile/combatMusic are command.obj's, as Dreamcast's
segment contributions show), a44b6139d and 6bd821f8e (catch clauses whose
handler records retail types `const T&`, `bool` or `...`) it is 12 bytes in
the game and 0 in both editors. The 12 are three vtable slots whose
targets are ICF survivors (`t_start_building_bonus::getIconIndex`, the
army/doll slot widgets' `??_E`): a fold row, decided by the whole code
array (above). What `data` cannot see, now counted by link-diff's
informational `data-order` / `data-spacing`, is still open:

| image | order breaks | spacing differences | mostly |
| --- | ---: | ---: | --- |
| game | 34 | 62 | EH tables (`$T`) and literals of non-exact functions, ai_player's and sacrifice_window's vtables, `__real` pick-any copies, the missing cspriteframe guard (`__xc` table 4 bytes short) |
| h3maped | 184 | 230 | RTTI (81) and EH tables (74) in emission order, GUIGameObject and GameMap above all, MapDoc's `TStreamBufFile`/`basic_stringbuf` descriptors swapped |
| h3ccmped | 44 | 65 | the MFC member order above, RTTI and EH tables in emission order |

Retail data no candidate contribution covers (beyond padding, the import
tables and the `__xc` table): in the game a curve at 0x6422fc
behind Earthquake's `iOff` (values 0..7..0, unreferenced, see below), a 64-byte byte table at 0x643e38, 123 bytes of
Victor `.data` at 0x68d2d5, EH tables of 88..160 bytes at 0x64bb58,
0x64d130, 0x651da8 and 0x657ec8, and small LIBCMT holes at 0x68f6e4..
0x6911dc; the editors' `.rdata` is about 1 KB and `.data` 2 KB short of
retail's (section virtual sizes).

## Data order recovered from the linked image (lane OX, 2026-12-11)

Walking the placed contributions of the game link in candidate order and
reporting where the candidate-minus-retail shift changes gave each section's
first difference; fixed in order, each a source fact (rules in
[data layout](../vc6/data-layout.md#sections-and-literals-of-initialized-data-lane-ox-2026-12-11)):
objnames stores 46 variant/base pairs in a flat `TAdventureObjectType[]`
table. In ai_player, 1.5 is a named constant
ahead of the effect table and its artifact-effect constructors interleave
with the get_value bodies (Dreamcast lines, /Od order); multiplayerwindow's
`CHeroSessions` constructor is inline at its Dreamcast line; sacrifice_window's
slot-widget constructors are ordinary definitions at their Dreamcast lines;
seerhut's artifact-quest constructors stand where the /Od game has them;
singleselectionwindow's turn-duration table has eleven rows and
`get_file_directory` stands behind `CSaveGameEdit::OnKeyPress`;
`CreatureBackgroundNames` is recruit.cpp's; cmbtmgr's and townmgr's `.data`
tables stand ahead of their `.rdata` name tables. `.rdata` is then identical
in place from 0x63a480 to 0x642330 and `.data` from 0x65f220 to 0x681720.

Open, with what is known:

- `.data` 0x65f1e8: the `__xc` table is one entry short, cspriteframe's
  ctype guard (see runtime-link; the guard needs `<string>` reached behind
  `DrawSpellEffect`, no native source shows where).
- The unused curve at Complete 0x6422fc and Chinese SoD 0x7ccf00 follows
  Earthquake's `iOff`. The three passes of 15 frames read only `iOff`, so
  they do not establish the curve's length. Dreamcast has the same bytes
  at file offset 0x1a31e4 despite having no named symbol there. Its
  `spells.obj` section 2 contribution runs from 0x5cd4 to 0x5e18, leaving
  52 bytes from 0x5de4 to the end, including alignment. Complete's next
  double is at 0x642330. The original RoE 1.0 US double follows 56 bytes
  after the curve starts at 0x5b8f18, which rules out 45 even with alignment.
  In Chinese SoD the next literal `c07spA0.def` is at 0x7ccf74, 388 bytes
  from the start of the contribution at 0x7ccdf0. The VC6 incremental
  link adds a fifth of the size and aligns to four. With 272 bytes before
  the curve, this requires 49–52 samples.

  Loki 1.3.1a preserves a separate effect between Earthquake and
  SpellCastWorkChance. The function at 0x81a7928 moves a wave from
  left to right in steps of four columns. At 0x81a7a28 it compares
  each column's previous offset with one unsigned byte from 0x838db80,
  the same curve as in Complete. At 0x81a7a53 it scales that byte to
  skip rows in the source bitmap, then copies 16-bit pixels. The loop
  at 0x81a7b15 includes index 50, establishing 51 used entries centered
  on index 25. Loki 1.2 has the same operation at 0x81a1bf8.
  Complete 0x5a7d4e compares the pointer with the end of `iOff` without
  loading the curve. `g_waveColumnOffsets` describes the Loki behavior.
  The original spelling and any intended spell are unknown.
- `.data` 0x681718: a dword 1 (and 4 bytes to the next 8-aligned type
  descriptor) between multiplayerwindow's literals and objecttype's RTTI,
  unreferenced: `netmsg` or `newgame` .data (Dreamcast has neither).
- `.data` 0x6830a4: the 4 zero bytes behind resourcemanager's "w".
- adventuremapwindow's `??_H` (0x4013d0, ahead of `Open`): an inline body
  read behind `terrain.h` constructs an array of objects with constructors
  (compiled even unreferenced, which emits the iterator; the /Od game has
  it at the same place); Dreamcast attributes its copy to
  `CustomCampaign.h:977`. This tree emits the first `??_H` in advmgr.

### Round 2 and handover (lane OX, 2026-12-11)

Method: link the current objects (`homm3 link`), then
`/tmp/nix-shell.i0TcMj/claude-1000/s/808502094157/scratchpad/OX/shifts.py OUTDIR SECTION --fresh`
(from `scripts/`, inside `nix develop .#build`) prints where the
candidate-minus-retail shift of the placed contributions changes, using
`homm3.verify.link_diff.measure()`; `walk.py OUTDIR/report.pkl LO HI` lists
one range, `objsecs.py OBJ [SECTION]` an object's section table. Scratch
units for VC6 rules are compiled with
`python3 -m homm3.core.cc_wrap --out X.obj --src X.cpp -- /nologo /c /O2 /Ob2 /Gr /GX`.

Facts added in round 2:

- VC6 /O2 emits header inline members a function calls out of line behind
  it in definition (parse) order, not call order. campaignbrief.obj's
  retail order (`SCampaign::getCampaignFileName` ahead of
  `CampaignHeaderStruct::getCampaignName`/`getCampaignDescription`, then
  `NewSMapHeader()` ..) says the original parsed customcampaign.h's
  `SCampaign` body before those getters; moving the getters out of the
  class reproduces the order but leaves `TCampaignBrief`'s constructor at
  99.82% (not committed). Retail's `~NewSMapHeader` (0x45ad00, behind
  `SGameSetupOptions()`) suggests a user-declared inline destructor.

Open, in section order:

- `.rdata` exception tables from 0x648700 (objnames): retail emits
  `TRuntimeError`'s and `TAllocationFailure`'s copy constructors ahead of
  `runtime_error`'s two constructors (0x41b7b0, 0x41b920, 0x41ba90,
  0x41bc30); this tree the reverse, and the FuncInfo records follow.
  Further rows there (bottomviewsubwindow, forcefeedback, objecttype,
  resourcemanager) are the same kind: function emission order or fold
  survivors, each followed by its EH records.
- `.bss`: 197 misplaced symbols, 176 bytes of total size. Most objects
  differ by one slot around the `terrain.h` masks (ai_player, philai,
  campaignbrief: `kLavaMask` at -4, i.e. one 4-byte object fewer ahead of
  the masks than retail), which is a missing or differently named
  uninitialized global per object; `homm3 verify bss-order` orders one
  object. Not worked yet.
- `.data` 0x65f1e8 (cspriteframe guard), 0x681718 (dword 1 of netmsg or
  newgame), 0x6830a4 (resourcemanager's 4 zero bytes): as above.
- adventuremapwindow's `??_H`: as above; this tree reads `terrain.h` late
  in that source (after game.h), so the header holding the original inline
  and `terrain.h`'s place in the include order are both open.

### Round 3 (lane OX2, 2026-12-11)

Scratch: `/tmp/nix-shell.i0TcMj/claude-1000/s/808502094157/scratchpad/OX2/`
(from `scripts/`, inside `nix develop .#build`): `bssall.py OUT` dumps every
candidate `.bss` symbol with its retail address (`homm3.verify.bss_order`'s
slots), `gaps.py`/`between.py OUT` list retail gaps inside and between
objects, `dcmod.py MODULE..` Dreamcast's named data per module (by segment
contribution), `dcmissing.py` Dreamcast data names an object lacks,
`odrefs.py LO HI` the /Od SoD 3.1 game's references to an address range
(its mask initializers name each mask cell), `crefs.py IMAGE MAP VA..`
references in an image, `sc4.py FUNC name:T:lo-hi` local-static scope
numbers whose walk key falls in an interval. Link numbers: `.bss`
`bss-misplaced` 197 -> 185, `bss-size` 176 -> 80 (bytes short); `.text`
same-offset bytes 78,658 -> 87,360, `.rdata` 120,085 -> 120,184,
`code-order` 214 -> 210, `data-order` 13 -> 12, `data-spacing` 24 -> 22.

Facts:

- VC6 keeps the cell of an unreferenced static with no symbol
  ([data layout](../vc6/data-layout.md)). A retail cell no instruction
  reads, between walked neighbours, is a static or global of that object.
  The /Od SoD 3.1 game (which keeps every function) has the same unread
  cells where checked (game: 263..466, 529..771 and 16 zero bytes ahead of
  `gbGameOver`; advmgr: between `kRoughMask` and `kSwampMask`; campaignbrief:
  one in 263..466), so they are declared, never used, in the SoD source too.
- binkmanager's three unread statics are members of namespace
  `BinkManager` (namespace buckets 112, 168, 254); singleselectionwindow
  holds Dreamcast's `textEntryWidget* tew[16]` (64 unread bytes, bucket
  394); button's `click_sample` and latch are explicit zeros, the sample
  defined first. All three objects' `.bss` now equal retail's.
- objnames read a precompiled header. The loader's generated
  functions (atexit thunk, throw copy constructors) ahead of the
  `<stdexcept>` inlines match `/YX` emission order. The `.bss` sequence
  (buffer, guard, rows) also equals reverse insertion order. An earlier
  reading inferred `/Yu` from that coincidence. Lane OY found that
  `/YX` reuse keeps the [walk](../vc6/data-layout.md) even with
  another source's `.pch`. With `/Yu` the whole leading block
  (`textresource.h` last) gave the same order and exact code, while
  `va.h` alone changed the code order. The current build keeps `/YX`.
  Loki places the array in a private namespace. With that
  ownership and the [inferred buffer name](../vc6/anonymous-namespace-names.md#advobjecttypetraitscpp),
  the ordinary `/YX` walk also predicts the different editor order.
- `recruit` and `random_object_placer` rows of `bss-misplaced` are the
  tool's: their mask initializers are paired crosswise. Retail's first mask
  set (0x69d5a8) is random_object_placer's (initializer 0x54e296), the second
  recruit's, whose `g_recruitWindow` and `hmnuRecruitSave` lie in its walk.
- Two `.rdata` EH-record swaps are function emission order: ai_player's
  template tail has `bitset<144>::_Xran` (0x4346d0) ahead of
  `bitset<9>::_Xran` (0x434ad0), although its code calls the second first
  (0x42c0a9): something parsed ahead of ai_player's bodies instantiates the
  first; campaignbrief's `~CampaignScenarioPreview`/`~NewSMapHeader`
  (retail 0x45ad00 first, see round 2).

Open `.bss` rows (bucket windows of the missing names; all cells unread):

| object | what retail has that the tree lacks | evidence |
| --- | --- | --- |
| advmgr | one cell in 468..527 | Dreamcast's `long XInc` hashes to 471, but Dreamcast keeps XInc/YInc in `.data` and YInc (540) has no cell |
| ai_player | its `static type_AI_initializer` object named in 263..466 (the tree's `g_aiInitializer` walks to 850..944) | no native name |
| campaignbrief | `flashTime` 197, `x` 435, `q` 731, `flashLeft` and the view flag explicit zeros | Function scope in `TCampaignBrief::message_handler` also fits SoD 3.1 |
| campaignwindow | `x` 349, `q` 544 | Function scope in `TCampaignWindow::CampaignWindowHandler` also fits SoD 3.1 |
| cmbtmgr | one cell in 953..990 | none |
| forcefeedback | resolved with `initializer` (972) after the namespace (337) | provisional local name from the RTTI-proven `t_initializer` |
| game | cells in 263..466 and 529..771; 16 zero bytes defined ahead of `gbGameOver` | Dreamcast's explicit zeros `char bMapInitialized`, `Buffer* saveBuffer`, `saveBuffer2` (12 bytes, defined after `gbGameOver` there); adding them leaves `TransmitSaveGame` at 99.98 (exact at handle shifts -1..-3, -7..-11, -19..-22, +13..+22 before the unit) |
| mainmenu | `mainMenu` keyed 529..793 | Dreamcast's `mainMenu` is kb.obj's global |
| newgame | five cells: 207..242, 263..466, 529..793, 833..951, 953..990 | Dreamcast's newgame `.bss` is 0x3c, the masks and five more |
| objnames | resolved with `pAutoNameBuf` ahead of its guard | Loki's private rows and the ordinary VC6 walk (above) |
| artifact, creaturetype, spelldefs, objecttype | resolved with reconstructed names and provisional times | [anonymous namespace evidence](../vc6/anonymous-namespace-names.md) |
| herodefs, rmg_terrain | statics' keys | the anonymous namespaces' numbers (path and second) are unknown, see data layout |

### Round 4 (lane FZ, 2026-12-12)

Relinked from f9e5b4894 (4,829 of 4,830 game functions exact). Scratch:
`/tmp/nix-shell.i0TcMj/claude-1000/s/808502094157/scratchpad/FZ/`
(`relink.sh TAG` links and measures, `buildall.sh game h3maped h3ccmped`
rebuilds what a header edit touches and compares every function's CUR with a
saved report, `dcdump.py SEG OFF LEN` and `dcstat.py MODULE` read Dreamcast's
data bytes and its typed `S_LDATA32` records, `dctype.py INDEX` a type
index, `tsym.py OBJ $T..` the function that owns a FuncInfo, `odscan.py` and
`odcallers.py` the /Od SoD 3.1 image's data references and callers,
`rmgvar.py`/`rmgsplit.sh` the masks around `tryAddObject`).

| measure | before | after |
| --- | ---: | ---: |
| `.data` same bytes (of 212,992) | 173,448 | 210,462 |
| `.data` contributions off retail's offset | from 0x681718 on | none |
| `.rdata` same bytes (of 139,221) | 120,070 | 121,218 |
| `initializers` / `code-unplaced` / `code-absent` | 6 / 304 / 288 | 0 / 0 / 0 |
| `data-order` / `data-spacing` / `padding` | 12 / 21 / 24 | 10 / 14 / 0 |
| `code-order` | 211 | 202 |
| `bss-misplaced` / bytes the `.data` section is short | 205 / 96 | 207 / 96 |
| `.text` same-offset bytes | 143,821 | 74,732 |

`bss-misplaced` rose by two rows of accounting: rmg's `kGrassMask` and
`kSandMask` pair again now that its initializers do, at the offsets they had.
The `.text` figure is not a measure of progress while the fold array
differs: one added COMDAT (rmg_terrain's base constructor, below) moved
unrelated survivors and with them the runs that happened to stand at shift 0
(that link had four fewer order breaks, the last one nine fewer). `.data`'s remaining 2,530 bytes
are addresses of `.text` and `.bss` objects.

Facts, each applied:

- **`.data` 0x6830a4** (four bytes behind resourcemanager's "w"): not an
  object. sacrifice_window's `.data` is `ALIGN_8`, because its local tables
  are arrays of an 8-byte class: Dreamcast types `const_creature_sources`,
  `const_source_sizes`, `const_creature_offerings` `tagPOINT[2]` and
  `slot_definitions`, `row_start` `const tagPOINT[]` (`S_LDATA32` types
  0x2718, 0x2715, 0x2713). The tree had `long[][2]`
  ([data layout](../vc6/data-layout.md): `POINT[2]` gives 0xc0400040,
  `long[2][2]` 0xc0300040).
- **`.data` 0x68d25c** (dword 1 ahead of winmgr's first literal):
  `heroWindowManager::ScreenShot`'s `currScreenShot` starts at 1 (Dreamcast
  `.data` 3:0x1fc74; the zero the old note read is `lastKoordCount` in front
  of it). The body is dropped by `/OPT:REF`, its static stays; winmgr's
  `.bss` is retail's 76 bytes with it.
- **`.data` 0x681718** (dword 1 behind multiplayerwindow's literals): the
  whole main `.data` of newgame.obj, in Dreamcast too (3:0x15a94, one unnamed
  dword 1). Nothing reads it in retail; an unreferenced `static int x = 1;`
  keeps its cell and its symbol (scratch unit). Declared as
  `NGKPcursorFlashOn`, which Heroes II also sets to 1.
- **rmg's masks, earlier reconstruction.** See [the current order](#placing-objects-in-the-generator). The /Od-form rewrites shortened rmg.cpp's own stream
  ahead of `tryAddObject`, and one mask stood ahead of it (nine behind).
  What decides the split now is which standard headers precede `rmg.h`:
  measured, masks ahead of `tryAddObject`: all of them and the three helper
  headers 1 (with or without `rmg_request.h`, which no longer decides
  anything and is gone from that place); the helper headers behind `rmg.h`
  3; only `includes.h` and `<math.h>` ahead 4 (applied: retail's four,
  function, six); `<math.h>` behind as well, none in the window. Moving
  `keycolor.h` or dropping `includes.h` there costs `writeMapHeader` its
  bytes (handle state); the applied order keeps all 264 game and the
  editor's 339 of 340.
- **rmg_terrain's vtables.** The out-of-line pure base destructor
  (SoD 0x6ba600, Mac 0x254b98) precedes the first normal terrain
  constructor. Its vptr store puts the base table at 0x642c80 ahead
  of the derived one at 0x642c98. The base constructor belongs in the
  class. SoD emits it at 0x6ba7f0 behind its caller at 0x6ba630.
  Complete expands it. Both derived destructors reduce to the same
  seven bytes as the base destructor. The retained copy at 0x5b3850
  is the normal terrain destructor (icf-survivors.tsv).

- **singleselectionwindow's destructor** is defined where retail and
  Dreamcast have it (0x583b40; Dreamcast line 4012, ahead of the function
  at 4075), not at the end of the file behind a declaration that carried its
  claim: `CNewPlayerUpdateProc`'s deleting destructor follows it (0x583ec0)
  and its FuncInfo precedes `BeginNewGame`'s. All 233 functions keep their
  bytes.

Found, not applied:

- **`SavedGameHeader::Load` is game.cpp's, behind `Save`.** Retail emits
  the constructor, `Reset`, `Save` and `Load` consecutively (0x4bc0e0,
  0x4bc350, 0x4bc5d0, 0x4bc750) behind `game::LoadRumours`, which names none
  of them, and ahead of `game::Load` (0x4bcda0), `Load`'s first caller: four
  ordinary definitions in Dreamcast's `Game.h` order (lines 1301..1344). The
  tree defines three of them there and `Load` inline at the end of `game.h`,
  so its body follows `game::Load` and `~SavedGameHeader`'s FuncInfo trails
  `game::Load`'s (one `code-order`, one `data-order` row). Moved, game.obj
  keeps every function, but the 65 readers of `game.h` lose the body's
  handles and `hero::GiveArtifact` (99.91) and `CEnterNameEdit::OnKillFocus`
  (99.87) leave their windows. Patch:
  `/tmp/nix-shell.i0TcMj/claude-1000/s/808502094157/scratchpad/FZ/savedheader_load.patch`.
- **Order rows that are fold survivors, not definitions**: misc's `Random`
  (identical to `SRandom`; retail keeps `Random`'s copy at 0x50b230, the
  link `SRandom`'s), singleselectionwindow's `CNewPlayerUpdateProc`
  destructor (0x583ef0, identical to a vector destructor its manager calls
  earlier), viewarmywindow's `QuickView`, button's `GetRealWidth`,
  hiscore's `Main`, seerhut's four `questType` bodies (rows whose retail
  address lies in another object's range).
- **rmg_river / rmg_road: the pure destructors are ordinary definitions.**
  Retail's road vtables are `TRoadOp` (0x6411f0) then `TRoadPlacementOp`
  (0x64120c), the tree's the reverse (the last `data-order` vtable row).
  One source shape gives every native order: each file opens with
  `TRiverOp::~TRiverOp() {}` / `TRoadOp::~TRoadOp() {}` (a pure virtual
  destructor needs an out-of-class body; it emits the base vtable first) and
  defines `~T..PlacementOp` behind the constructor. The two 7-byte bodies of
  each file are identical and fold: the game keeps river's head copy
  (0x55eda0) and road's copy behind the deleting destructor (0x55f460), the
  map editor keeps the copy behind the constructor in both (0x4b3ccb,
  0x4b42c0). The tree's shape (river's derived destructor first, road's
  last, the base's `inline` in `lineplacement.h`) needs two different sources
  and cannot put road's survivor between its deleting destructor and its
  guard. Measured: both objects exact (9/9, 9/9; editor 13/13, 8/8), both
  vtable pairs in retail's order. `rmg.h` reads `lineplacement.h`, and
  without the two inline definitions
  `type_random_map_generator::writeMapHeader` (game) falls to 99.99 (two
  loads swap, its handle state). Applied in round 6 below.
- **adventuremapwindow's `??_H` (0x4013d0).** Dreamcast attributes its copy
  to `CustomCampaign.h:977` and emits it between `hero::GetExperienceIncrement`
  (Hero.h:976) and `game::GetHero`; the /Od SoD 3.1 game has `??_H` between
  the masks and `Open` (0x41acb0) with no caller in that object. The /Od
  callers of `??_H` name the class: `??0LegacyCampaignSave@@QAE@XZ`
  (0x4f6670, 48 bytes: sixteen `hero` constructors over the 0x462-byte
  records at +0x207f), the pre-v28 campaign record, which was Dreamcast's
  `SCampaign` in `CustomCampaign.h`. A constructor written in that class,
  in a header adventuremapwindow.cpp reads behind `terrain.h`, is compiled
  where it is parsed and emits the iterator there. In this tree the record
  is in `customcampaign_legacy.h`, read by customcampaign.cpp alone, and
  `terrain.h` is read behind `game.h` (which reads `customcampaign.h`). Not
  applied: the record's four structs are about 130 declaration handles in
  every reader of `customcampaign.h`, and `TCampaignBrief`, `army::do_attack`,
  `create_artifact_widgets` and `CEnterNameEdit`'s handlers sit in handle
  windows. The same object's template tail says which headers stood ahead of
  `terrain.h`: `vector<int>::insert` (Dreamcast's `button::set_hotkey`) and a
  string built from a `const char*` come before `bitset<10>::_Xran`.
- **The exception-table rows are function emission order**, named by their
  functions (`tsym.py`): ai_player `bitset<144>::_Xran` / `bitset<9>::_Xran`;
  campaignbrief `~NewSMapHeader` ahead of `~CampaignScenarioPreview`, and
  `std::_Construct` of `pair<const int, type_map_hero_info>` ahead of
  `CampaignScenarioPreview`'s; customcampaign `readLengthPrefixedString`
  ahead of `ScenarioStruct::loadMapHeader`; game `bitset<4>::_Xran`,
  `bitset<70>::_Xran`, `bitset<156>::_Xran`, `bitset<5>::_Xran` in that
  order (the tree: 156, 70, 5, 4, so a header inline that tests a
  `bitset<4>` was parsed first in the original) and `~SavedGameHeader`
  ahead of `game::Load`; singleselectionwindow `~TSingleSelectionWindow`
  ahead of `BeginNewGame` and `generateRandomMap` behind `GetHeaders`;
  objecttype's four rows are its template tail. The objnames row is the
  ai_player one: link-diff labels a record by the nearest symbol ahead.
- **`.bss`.** `spellbookwindow` / `unnamed_59b2c0` (12 rows) are the tool's,
  as `recruit` / `random_object_placer`: the first mask set at 0x6a349c is
  the unnamed object's, and spellbookwindow's own layout follows it exactly.
  newgame's five unread cells are unread in the /Od SoD 3.1 game too (its
  mask cells 0x82ae1c..0x82ae54 leave the same five gaps, behind Rock, Snow,
  Swamp, Water and Grass; no instruction of that image names them), so they
  are declared and never used. tradpost: retail has `g_marketHero` between
  `g_availableGoods` and `kRockMask` (bucket 31..205), `g_leftDenominated`
  between Rock and Dirt (207..242), `g_marketWindow` behind the window
  origin and ahead of Rough (..466) and one unread cell between Water and
  Grass (833..951); Dreamcast's tradpost.obj has the same 0x7c bytes and no
  names. The cells and names that remain have no native spelling: closing
  `.bss` needs names chosen by bucket, a decision for the whole image.

### Heroes II's names (2026-12-23)

Heroes II's CodeView names fit the walk wherever they could be tested:
nine market variables, `casWin`, `castleSlotsUse`, `bInTeleportGetDest`,
`iVWXPixelOffset` and `iVWYPixelOffset`. The candidates were chosen by use
before their buckets were computed. In the market the four names between
Snow and Rough come out as 334, 377, 408 and 409, in retail's order. The
image stays identical. All adopted names are in
[original-names-heroes2.tsv](original-names-heroes2.tsv).

`tpWindow` (981) and `OVScrollKnob` (44) do not fit the objects that took
over their jobs. `bMouseWasVis` (986) would fit cmbtmgr's unread word and
`gbNewGameDialogOver` (408) newgame's second one. Neither is adopted: the
first has nothing else to support it, and Heroes II initializes the second.

### Round 5: function emission order (lane OL1, 2026-12-12)

Relinked from origin 16c4b7caf plus the batch it was rebased on. Scratch:
`/tmp/nix-shell.i0TcMj/claude-1000/s/808502094157/scratchpad/OL1/`
(`relink.sh TAG`; `objorder.py REPORT OBJ` lists an object's placed
contributions in candidate order with retail addresses, `rrange.py REPORT LO
HI` retail order with the candidate object, `odrange.py LO HI` the /Od SoD
3.1 functions of a range with their pairings, `refs.py OBJ RE` the sections
whose relocations name a symbol, `ppgrep.py FILE.i RE` a preprocessed
source's matches with their header lines, `rcallers.py EXE VA..` call
sites). `code-order` 202 -> 190, `data-order` (the exception records) 10 ->
8, `code-absent` 0, every game function's bytes as before.

Applied (each object exact):

- `ai_player`: the alliance alignment tests index the bitset (`[]`), as the
  /Od SoD 3.1 `get_value` (0x466370) does; `bitset<9>::_Xran` then follows
  `bitset<144>`'s (rule in [emission order](../vc6/emission-order.md),
  "Indirection rounds"). Its exception record row is gone.
- `campaignbrief`: `ScenarioStruct` and `CampaignHeaderStruct` are defined in
  `customcampaign.h` behind `SCampaign` (the /Od getter run and retail's
  0x45a3e0 order). Every game unit keeps its bytes.
- `customcampaign`: `MapTextStruct::read` stands ahead of the scenario
  constructor (/Od 0x4ef5e0, Mac 0x93ea0), which puts
  `readLengthPrefixedString` at retail's 0x485d90; its record row is gone.
- `philai`: `MoveHero` between `move_hero` and the selector (Mac, Dreamcast);
  `value_of_bank` and `value_of_move_source` at their /Od SoD places;
  `valueOfTownVisitBonuses` file-static.
- `smackmgr`: `drawSmackerFrame` in the namespace block ahead of
  `restartSmacker` (Mac).
- `combatwindow`, `swapmgr`, `multiplayerwindow`: the chat edits' members are
  inline bodies at their Dreamcast lines (see emission order); in
  `combatwindow` the edit's constructor is defined behind them, which puts
  its implicit destructor (0x472890) between `UpdateScreen` and the window's
  deleting destructor.
- `ai_tactical`: the enemy caster's constructor behind the public one
  (Dreamcast, Mac).

- `campaignbrief` (resolved). SoD 3.1 /Od emits the campaign accessors
  at 0x4a5df0..0x4a5fa0 before `NewSMapHeader` at 0x4a5ff0. Reading the
  campaign declarations between `CMapHeaderData` and `NewSMapHeader`
  puts the three string getters at 0x45a3e0 onwards. With the campaign
  records independent of the window, the implicit constructor of
  `CampaignScenarioPreview` gives both SoD's constructor order at
  0x4a6550 and Complete's `~NewSMapHeader` at 0x45ad00 between
  `SGameSetupOptions()` and `??_GTCampaignBrief`.

  Two native builds put the five stores in `CampaignScenarioInfo()`
  between `CampaignHeaderStruct::startScenario` and the progress reader
  (Mac 0x097e20, 0x097e50, 0x097e70 and SoD 0x4f47d0, 0x4f4820, 0x4f4880).
  Its body belongs with those methods in `customcampaign.cpp`. Complete
  expands it in `SelectCampaign`. The precise header boundaries are
  inferred. The progress record and ordinal are independent of the window.
  `SCampaign` first needs its nested records, the campaign loader uses
  the start options and map types, and only the briefing implementation
  needs the selection window's `saveHeader` and `BackupGameHeaders`.
  This preserves the region loop in the briefing constructor and all
  3,322 compared functions across the 65 consumers.
- `singleselectionwindow` (resolved). `type_map_creation_bar::advance`
  follows `setTotal` at 0x577320 (Mac 0x16dba8 after 0x16db84). Both
  are defined outside the class in the selection window's implementation.

- `scenarioinfo` (resolved): SoD 3.1 retains the entire row class behind
  the dialog constructor. The row constructor and setter at 0x658230 and
  0x658310 precede `Draw`, `Main`, `zBufferDraw` and the deleting wrapper
  at 0x658a10, which calls 0x658a60. The dialog's wrapper at 0x658af0
  calls 0x658b40. Defining the row methods together in class in this
  order puts `Draw` at 0x5693a0 and the two pairs of destructors at
  0x569740..0x569800. Moving `Draw` alone left both wrappers ahead of
  the row destructor.

Open, with what is known:

- `customcampaign`'s template tail: `basic_streambuf::_Init` ahead of
  `vector<bool>::insert` (0x48bea0, 0x48bf00) and `bitset<145>::_Tidy`
  behind `vector<hero>::_Ucopy` (0x48d480): class instantiation order, not
  settled.
- `game`'s `bitset<4>` row (resolved below): see emission order, "Indirection rounds".
- `netmsg` (resolved below): retail has the deleting wrapper ahead of
  `~t_net_file` (0x512ad0, 0x512b00).
- Most other in-object rows of the list name a fold survivor on one side
  (deleting destructors, 16-byte bodies, template members of equal shape):
  lane OL3's.

### Round 6: `.bss` names chosen by bucket (lane OL2, 2026-12-12)

The decision (user, 2026-12-12): a cell with no native spelling anywhere
takes a name in the project's style for that kind of object, descriptive
where its use is known and neutral where nothing reads it, chosen among the
natural candidates whose walk key lands in retail's window. Native names,
scope numbers and storage class come first. Each such name carries a
"Name chosen for its .bss bucket; no native spelling" comment. Scratch:
`/tmp/nix-shell.i0TcMj/claude-1000/s/808502094157/scratchpad/OL2/`
(`bk.py` buckets, `fit.py PREFIX LO-HI..` candidates, `sc.py FUNC NAME:T`
local-static keys by scope number, `odbss.py LO HI` the /Od SoD 3.1 cells
around a retail range, `guardshift.py` guard windows, `dump.sh TAG` the
per-object state after `relink.sh TAG`).

| measure (game) | 16c4b7caf | after |
| --- | ---: | ---: |
| `bss-misplaced` | 207 | 118 |
| `bss-size` | 96 | 0 |
| `section-sizes` | 1,248 | 1,152 |

Every function stays exact (4,830 game; the map editor's rmg, rmg_river and
rmg_road keep their bytes).

| object | cell(s) | window | name | evidence |
| --- | --- | --- | --- | --- |
| newgame | five unread dwords behind Rock, Snow, Swamp, Water, Grass | 207..242, 263..466, 529..793, 833..951, 953..990 | `NGKPcursorIndex` (239), `g_newGameUnreadType` (437), `cNGKPCore` (689), `NGKPBkg` (875), `cNGKPDisplay` (972) | Heroes II's names, except the second; /Od SoD 3.1 has the gaps |
| campaignwindow | Dreamcast's `x`, `q` | 263..466, 529..793 | reconstructed at function scope, keys 349 and 544 | The [Windows member name](#campaign-handler-statics-in-the-incremental-link) also accounts for the two SoD gaps |
| mainmenu | the open-menu pointer | 529..793 | `MainMenu` (717) | the HD Edition's name; Dreamcast's `mainMenu` (295) is kb.obj's |
| cmbtmgr | unread dword Grass..Sand; one behind the walk | 953..990; explicit zero | `g_combatUnreadTime` (975); `g_combatUnreadZero = 0` | Dreamcast has the first, unnamed |
| advmgr | unread dwords Rough..Swamp, Subterranean..USMsg | 468..527, 795..826 | `g_advManagerUnreadFlag` (478), `g_advManagerUnreadOffset` (808) | Dreamcast's `long XInc` (471) would reach the first but is 127 in its `.data` |
| game | two walked, four zeros ahead of `gbGameOver` | 263..466, 529..771; zeros | `g_gameUnreadValue` (325), Dreamcast's `saveBuffer2` (540); zeros Dreamcast's `bMapInitialized`, `saveBuffer`, then `g_gameUnreadZeroFirst`/`Second` | now beside `gArtifactSpritePrefix` as in Dreamcast, with `TransmitSaveGame` exact after recovering the shared quest base and Complete widget IDs |
| tradpost | hero, left-denomination flag, pane selector; one unread | 88..205, 207..242, 438..466; 833..951 | `g_dealHero` (99), `bLeftDenominated` (235), `g_tradePane` (453); `maxUnitsToTrade` (905) | the role names of 70519fb75 broke the fit of 91647dd9f's |
| townmgr | two walked pairs, three zeros behind `townCheat` | 529..673, 851..951; zeros | `g_townUnreadX`/`Y` (567, 552), `g_townUnreadStart`/`End` (949, 869), `g_townUnreadZeroFirst..Third` | tradpost's `.bss` starts at its Lava mask (0x6aaa6c), Dreamcast's 0x7c bytes |
| ai_player | the `type_AI_initializer` object | 263..466 | `AI_initializer` (300) | The four bytes after the visibility table align `AI_player` to eight bytes. The two arrays are contiguous with 165 visibility values on Dreamcast and Android. |
| rmg_river, rmg_road | the `TLineTilesetTraits` objects | 263..466, 529..793 | `g_rmgRiverLineTileTraits` (374), `g_rmgRoadLineTileTraits` (558) | Loki keeps them private |
| rmg | per-map and per-zone count tables | 263..466, 529..793 | `g_rmgMapCountLimits` (294), `g_rmgZoneCountLimits` (580) | the role names were the other way round |
| seerhuttext | the quest-guard column table | ..265 | `g_questGuardColumns` (183) | the old name also cost 4 bytes of alignment |

Open, all of them counter, scope or anonymous-namespace questions, none a
name a bucket can choose:

- **Guard counters of drawing, philai, mousemgr** (measured 2026-12-12 with
  a probe guard behind each include, `probe/run.sh` in the scratch folder;
  a guard alone is `$S1`). Every class static these units see equals
  Dreamcast's LF_STMEMBER lists (`dcstatics.py`: combatManager 22, town 5,
  TPalette16 3, Bitmap16Bit 3, TCheatCode 2, heroWindowManager 2,
  CSpriteFrame 2, widget 1, advManager 1, mouseManager 1), so the
  differences lie in the header set, template instantiations or
  namespace objects with dynamic initializers, not in a class static.
  - drawing (resolved below): `UpdateMouseGrid`'s guard was `$S101` after a3842f895 made
    `combatManager::wallCell` a class static (one draw per reader of
    `cmbtmgr.h`); retail walks it between Swamp and Subterranean, which
    `$S100` (653) reaches (also 97, 104, 88..94, ...). Draws per include:
    `drawing.h` 27 (`cmbtmgr.h` 24 = 22 statics + `set<SpellID>`'s two,
    `<vector>` 1, `winmgr.h` 2), `bitmap16.h` 3, `bitmap816.h` 3,
    `combatwindow.h` 12 (`<string>`), `creaturetype.h` 5, `csprite.h` 2,
    `game.h` 18, `terrain.h` 30; one of them is one too many.
  - mousemgr: `CheckUpdate`'s guard (`$S23`) must be `$S9` (or 59..81):
    `<bitset>` (13 draws, its `<string>`) ahead of the body is too many, and
    without it `mousemgr.h` still draws 9 (`csprite.h`'s 8 statics and
    `iHotSpot`), one more than retail's 8.
  - **philai** (resolved). Dreamcast places `iLastFrameRateTimer` at
    function scope in `CheckDoMain(int, int)`. In Complete the guard at
    0x69cca4 falls between Snow and `giCurPlayer` (keys 263..334). In
    SoD 3.1 the guard at 0x82b0b8 falls between `giCurPlayer` and
    `gpCurPlayer` (336..416). Assuming the counter survived the change
    from cdecl to fastcall, only `$S103` among the candidate counters
    explains both orders. Its key changes from 389 to 285 and the
    timer's from 494 to 349. All 17 Complete offsets agree.

    The three AI evaluations and the Conflux screen construct the same
    `t_magic_university` (Chinese SoD 0x6eca20, Mac 0x1cfbcc). Reading
    `townmgr.h` for it imports the town controls and yields `$S105`.
    The shared declaration in `townmgr_globals.h` lets philai.cpp use
    the fixed skill list with `$S103`. The header boundary is inferred.

    In game.cpp this change alone reverses the `iToWho` and `retryCount`
    loads at 0x4cb55d. The five setup difficulty ordinals selected at
    0x586060 and 0x5865b0 index the five starting-resource rows at
    0x678170 and 0x6781fc. Naming them together in `EGameDifficulty`
    also identifies Hard in the production and daily town tests
    (Mac 0xcafb8, 0xcb068 and 0xde8b4). This restores the load order.
    Omitting Normal also matches, so the complete set follows the
    selection window. The enum spelling and location are inferred.

    The timers and `mapExtra` live in global.obj. Every `CheckEndGame`
    caller reads the header declaring `gbGameOver`, and the only writer
    of `giLimitPlayer` parses `gcCommandLine`.
- **rmg** (resolved). The two vectors in the anonymous namespace start
  at 0x69cdc0 and 0x69ce00. The four offsets in `routeRiverBedTowardExit`
  start at 0x69ce28 and their guard is at 0x69d59c. Complete and the
  map editor give the same order with the [provisional names and compile times](../vc6/anonymous-namespace-names.md#random_mapcpp),
  scope `?CF@` and counter 65.
- **campaignbrief**. The mode flag and `flashLeft` immediately follow
  `kSandMask` in Complete (0x694de8, 0x694dec) and SoD 3.1 (0x821874,
  0x821878, referenced at 0x4a1f63 and 0x4a6aba). This places the flag
  in VC6's explicit-zero group. Initializing it to `false` also puts
  the two following tree statics at 0x694df0 and 0x694df4.
  The [campaign handlers](#campaign-handler-statics-in-the-incremental-link)
  keep Dreamcast's function scope. The Windows member names put all
  five uninitialized cells in their respective gaps in both builds.
- **herodefs and cspriteframe**. The [hero tables](../vc6/anonymous-namespace-names.md#herodefscpp)
  and [sprite masks and guards](../vc6/runtime-link.md) now follow
  their retail order. The shared VC6 header choice, the backing name
  of the skill table and the compiler clocks are provisional.
  The [compile-time reconstruction](../vc6/anonymous-namespace-names.md#objecttype-in-the-game)
  covers objecttype, creaturetype, spelldefs, artifact and objnames.
  In artifact, the byte at 0x6938d4 goes directly after the masks. This
  recovers eight bytes of alignment in the following objects.
- **rmg_terrain**. The [six editor builds](../vc6/anonymous-namespace-names.md#reflections-and-the-diagonal-probes)
  constrain the three private methods of `TTerrainPlacementOp::_TImpl`.
  The reconstructed game second puts the inner probe's guard and
  offsets at 0x6a3d64 and 0x6a3d68. The traits occupy 0x6a3d88 through
  0x6a5253. The outer probe's array starts at 0x6a5260. Its guard at
  0x6a52a0 and the selector guard at 0x6a52a1 share a word. The four
  flips start at 0x6a52b8, between the grass and sand masks.
- **forcefeedback** has a proven compile second. Its guard has key 171,
  the namespace has 337, and the empty `t_initializer` belongs after
  the map and origin and before the four explicit zeros. Calling the
  local `initializer` gives 972. The name is provisional. The object at
  0x696d78 takes one byte and leaves three before the window handle.
  **Open (lane P15, 2026-12-14).** Those keys were the ones of
  `initImmMouse`. Under `force_feedback::initialize(HINSTANCE, HWND)`
  the guard `$S23` keys 902 and the local 624, so the guard follows the
  namespace (337) and `bss-misplaced` counts it (retail 0x696d58, ahead of
  the map at 0x696d60). The game profile's forced headers number every
  compiler name of the unit ten higher (`$S33`, key 210), the same ten the
  sprite and hero tables need (runtime-link), and put the guard first; no
  code section moves. SoD 3.1 does not separate the two: with its own
  namespace (`?%D:\Source_Code\Game\ForceFeedback.cpp3179019771`, from
  its `t_initialize_failure` descriptor) and cdecl names the namespace
  keys 142 and the local 997, and both `$S23` (573) and `$S33` (585) put
  the guard between them, where SoD has it (0x823e68, behind the map at
  0x823e50 and the origin, ahead of the local at 0x823e69).
  The [four static handles](header-boundaries.md#the-forcefeedback-initializer)
  now give `$S27`, the same buckets as `$S33` in both builds. This uses the
  ordinary game prefix. The twenty release descriptors constrain the
  counter but leave both forms possible.
- **cspriteframe**: guard and static scope numbers (lane OV4's sweep).
- **recruit / random_object_placer, spellbookwindow / unnamed_59b2c0**
  (20 rows): see the [initializer pairing correction](#pairing-initializers-in-crt-order)
  below. Three spellbook rows survive.
- **zlib's `errno`** (0x6ab15c). Retail's cell is a contribution between
  Victor's last `.bss` and libcpmt's first, so a library member pulled
  between them owns it: a zlib member (an explicit zero; a C tentative
  definition would be COMMON, behind every contribution). The four
  references (gzio) read it as data because zlib is `/ML`: VC6's
  `<errno.h>` declares `extern int errno` without `_MT`/`_DLL`, and
  zlib 1.1.3's `zutil.h` (`NO_ERRNO_H`) declares the same. No source of
  the vendored 1.1.3 defines it and no flag turns those declarations into
  a definition; LIBC.LIB's `_errno` is its `crt0dat.obj`, which would
  collide with LIBCMT's. The Rich block equals retail's (10/8168, the C
  compiler, 178 objects with the fourteen zlib members), so retail had no
  extra member either. One of the fourteen carried the definition.
  NWC's `vendor/zlib-1.1.3/gzio.c` defines the cell with an explicit zero
  (recorded in `gzio.c.patch`). The choice of gzio is an inference from its
  four uses, the absence of uses in the other members, and NWC's other
  edit of the same file. The image proves the
  library boundary but does not distinguish the member. This removes the
  four bytes between the game objects and their effect on alignment.
  The first hero mask now follows the displacement of the preceding game
  tables (+8 at 0x698a40, previously +16). The cell follows the same
  displacement behind Victor at 0x6ab164. The new section in gzio precedes
  its other data, so the three existing contributions change COFF section
  number and retain their original RVAs and sizes.


### Pairing initializers in CRT order

The game's two `__xc_a` tables each have 1,145 non-null entries. At
0x65eb68 the first ten masks belong to the random object placer, then
come its guard and recruit's masks (0x65eb94). The same sequence at
0x65edf8 and 0x65ee24 belongs to the unnamed object and the spellbook.
Each first object has only initializers left. Processing objects with
ordinary code first gave the second object the first run in each pair.

`link-diff` now visits both kinds of object in CRT order and preserves
the retail table order within a run. In both executables five table
entries have lower code addresses than their predecessors. All 1,145
entries now pair with their counterparts in the same slots. The four
objects account for three misplaced symbols instead of twenty. The
spellbook's `get_level_string` guard at 0x6a34dc precedes the subterranean
and water masks in retail and followed both in that candidate.

#### Adventure object flags and two local guards

`game` stores the per-player bits in `InfoFlags[MaxInfoFlags]` and
`advManager` takes the same `GlobalInfoFlags` in its event interface.
The Dreamcast enum ends at 32, the size of the field before
`GuardFlags`. Both declarations need the enum. The game record had
included all of `advmgr.h` for it, exposing the static
`advManager::mapLimits` even in the drawing and spellbook units.
Neither uses the manager. Keep the enum separately available to both
headers. The original header name is unknown.

VC6 then assigns `$S100` to the guard of `UpdateMouseGrid`'s
`old_hexes` and `$S81` to the guard of `get_level_string`'s
`level_strings`. Both fall between the swamp and subterranean masks
as in the game at 0x6969b0 and 0x6a34dc. The former also eliminates
the four bytes of alignment before the vector at 0x6969b8. The
campaign brief still needs the manager directly for the terrain music
and map redraw in its close path.

Removing the message declarations from `game.h` for the cursor's
native header order (7f108b463) changed both guards at once. The
drawing and spellbook units then emitted `$S91` and `$S72`, moving
seven symbols out of position. Reading `netmsg.h` after `game.h` in
those two units restores both guard numbers and their mask neighbours
while keeping the cursor's order. Both units had seen these declarations
through the game header. Their direct include is inferred. Neither
unit constructs a message to prove where those declarations came from.

### The Angelic Alliance alignment mask (2026-12-18)

Complete 0x44a460, Chinese SoD 0x489f60 and Mac 0x0578b4 return one
bitset for the five towns grouped by the artifact. The free function
`get_angelic_alliance_alignment_mask` follows the name of
`type_angelic_alliance_artifact`. Its Chinese jump hash is 3429 in a
3429–3430 interval. The old `getAllianceAlignmentSet` hashes to 3984.
The function name and local `result` are inferences. The second static
`initialized` controls the five assignments independently of the
compiler guard that constructs the bitset.

In Complete the guard at 0x69385c precedes Lava and the bitset at
0x693884 sits between Water and Grass. The Chinese build places the
bitset and guard at 0x81febc and 0x81fec0, between the split dialog
pointer at 0x81feb8 and Subterranean at 0x81fec4. Under the two calling
conventions `result` falls into both intervals. The guard hashes the
function and its own compiler number independently. With the new name
`$S71` misses both intervals, while `$S79`, `$S85` and `$S91` fit both.

The split dialog needs `armygrp.h` for the creature type and
`advmgr_popup.h` for its base. Neither the dialog nor the army group
needs the adventure manager itself. Removing that dependency costs one
number. The town manager includes `remote.h`, where the message queue
and its handlers use `CNetMsg`. Including `netmsg.h` there adds nine
numbers through the two hero assignments in the inline
`CTradeRequestMsg` constructor. This produces `$S79`. The path is
inferred and agrees with the cursor's Dreamcast order of `game.h`,
`remote.h`, `netmsg.h`. The 34 affected Complete objects together
give the same executable under unmodified LINK.

### Campaign and map declarations in Complete (2026-12-18)

The deleting destructor of `hero` at 0x45ff00 calls the ordinary one
at 0x45fc90. Reading `netmsg.h` after `game.h` in the campaign window
restores that order. The network records contain two heroes. Without
those declarations the first use of `__fltused` by hero construction
is late enough to enter the preceding vector assignment's
[checksum](../vc6/emission-order.md#a-following-symbol-can-keep-two-identical-bodies-apart-2026-12-12).
The 432 bytes and both relocations already agree. The checksum changes
from 0x4eef5698 to 0x6699f8c3 and LINK merges the secondary-skill
assignment from mapcell with the artifact assignment at 0x4601f0.

The other three include paths are inferred from the order of instantiation.

* In customcampaign, the picker in `includes.h` introduces the boolean
  vector before the campaign types. Its insertion, copy and construction
  then fall at 0x48bf00, 0x48db40 and 0x48e9d0. Reading the sound manager
  here keeps the source size call first in both comparisons at 0x487290.
* The cell reader uses `hero` directly. Reading `hero.h` before terrain
  introduces its 48-bit town mask early enough for `set` at 0x506780 to
  precede the ten-bit terrain mask's `_Tidy` at 0x506880. This lets
  `objecttype.h` follow the town and garrison pools, as the vector of
  editor templates does in SoD. The ten terrain initializers keep their
  places and the Complete code contributions stay in order.
* The selection window reads `customcampaign.h` before `game.h`.
  The hero vector copy at 0x58fef0 now precedes the hero setup tree
  copy and initialization at 0x58ff80 and 0x58ffc0.

The four units retain all their Complete function matches and all
1,696 paired Chinese SoD matches. This restores the section sizes.
The [generator declarations](header-boundaries.md#the-generators-precompiled-part) resolve
the last two order differences. The terrain map destructors follow
the generator at 0x5361a0 and 0x5361b0. Between `get_square` and
`place_obstacles`, the river and road deleting destructors occupy
0x537910 and 0x537940.

### Complete link result (2026-12-18)

The first byte-identical image used an experimental tie-breaker for
folds and 4,830 matching functions. The [stock link](#complete-link-result-2026-12-19)
subsequently reproduced both files with the same hashes. The 306
differences reported in the raw `.rdata` diagnostic were import bytes.
The file comparison accounts for the import table separately and
matches all 8,235 of its bytes.

### Round 6: recovering the function and class order (lanes FZ2, OZ2, 2026-12-12)

The facts round 4 found and left out, applied with the functions they moved
matched again. Scratch:
`/tmp/nix-shell.i0TcMj/claude-1000/s/808502094157/scratchpad/FZ2/`
(`buildall.sh TAG game h3maped h3ccmped` compares every function's CUR with
`base.<image>.json`, the reports of 842e6dbe6; `relink.sh TAG`).

| measure | 842e6dbe6 | river/road |
| --- | ---: | ---: |
| `code-order` | 202 | 200 |
| `data-order` / `data-spacing` | 10 / 14 | 9 / 13 |
| `.text` same-offset bytes | 74,732 | 76,086 |
| `.rdata` same bytes (of 139,221) | 121,218 | 121,264 |
| `.data` same bytes (of 212,992) | 210,462 | 210,483 |
| bytes `.text` is short of retail's 2,328,058 | 1,184 | 1,216 |

- **rmg_river / rmg_road.** Each file opens with its pure destructor's
  body and defines `~T..PlacementOp` behind the constructor; the `inline`
  definitions are gone from `lineplacement.h`. Both vtable pairs are in
  retail's order (the last vtable `data-order` row). The tree had four
  destructor bodies in the link where retail has two (the header's inline
  copies did not fold with the files' own); the two that went are the 32
  bytes `.text` is shorter by. Road keeps retail's copy (behind the
  deleting destructor); river keeps the copy behind the constructor where
  retail keeps the head one (0x55eda0), a fold survivor row.
  `writeMapHeader` needs +4..+11 handles (or 5 to 6 fewer) between
  `akArtifactTraits` and its first literal, anywhere in rmg.cpp's own
  stream (`homm3 vc6 states 0x549cb0 --knob handles`; ahead of
  `std::out_of_range`'s vtable the windows are those of round 4). The four
  line-type and terrain reads of `type_road_map` and `type_river_map`
  name the cell before reading it, as their setters do: the /Od SoD 3.1
  game has that local in each (0x5f8a90, 0x5f8ae0, 0x5f9040, 0x5f9090;
  frames 0x48 against the tree's 0x44) and calls `getRoadType` and
  `getLandType` through it. Four locals, +4: game rmg 264 of 264, the map
  editor's rows unchanged. The same /Od bodies call cell accessors the
  tree does not have yet (river type 0x5ff7a0 and its setter 0x6004d0, the
  river-present setter 0x6011a0, the terrain-frame setter 0x6010b0): each
  is a member of `TRmgMapItem` in `rmg.h`, a handle or two in the
  generator's nine readers, and `frames.py rmg` lists 56 more bodies of
  rmg.cpp whose frame is not the /Od one.
- **`SavedGameHeader::Load`** is game.cpp's, behind `Save` (lane OZ2).
  The 65 readers of `game.h` lose the inline body's handles (about 100 in
  singleselectionwindow), and two functions leave their windows; each is
  matched again by /Od SoD 3.1 facts of its own unit, not by `game.h`.
  `game.h` keeps `<direct.h>`: dropping it (the include only the body
  needed) puts `hero::GiveArtifact` back but moves `army::do_attack` and
  `TCampaignBrief`'s constructor out of theirs.
  - `CEnterNameEdit::OnKillFocus` needs `_Nullstr`'s `_C` (in the
    template tail) at 3..33 mod 64; the move left it at 51. The /Od
    bodies FZ2 found (`type_map_creation_bar::draw`, `BackupGameHeaders`,
    `CGameHeaderInfoMsg::write`, `CChatSlider::SetState`, `GetHeader`,
    `ExitDialog`) and two more locals (`t_map_list_update::Go`,
    `UpdateAllyEnemyFlags`) move it by two: locals take no global handles.
    The retained helpers move the handle back to 3, at the edge of the
    window. SetupAdvancedOptions, OnBeginGame and add_new_player expand
    `get_game_type_install_level` (0x6768b0) and
    `get_map_version_install_level` (0x676870). The last caller uses
    the same const `operator[]` as its siblings. GetHeaders and
    OnMapFileNameMsg expand `change_to_file_directory` (0x671410).
    OnBeginGame also expands the `t_generating_map_message` constructor
    (0x683e50). All 233 functions were exact in this trial.
  - `hero::GiveArtifact` needs `_C` at 20..63 mod 64 (it was at 4):
    `hero::save` writes the biography through `type_quest::writeText`, as
    the /Od game does (0x56bbd0), which puts it at 63, the other edge.
    `GetManaFrame` and `can_summon_boat` lose the locals /Od does not
    have (no handle effect). All 142 exact.
  - /Od forms that cost a caller, kept out and noted beside the function:
    `DeletePlayer` and `OnNewPlayerMsg` (HandleNetMsg 96.57), `GetVCText`
    (DrawBasicMapInfo 94.85), `CanChooseHero` (98.44).
  - Link (against round 5's river/road link, which stood on 842e6dbe6):
    `code-order` 196, `data-order` 9, `data-spacing` 11; the fold array
    changed with the added bodies, so `.text` same-offset bytes (147,068)
    and one fold row (forcefeedback's `t_initialize_failure` deleting
    destructor, 33 bytes `code-absent`, three padding rows) say nothing
    about the facts.
- **adventuremapwindow's `??_H`, initial measurement before 943139564.** With
  `customcampaign.h` reading `customcampaign_legacy.h` at its end,
  `LegacyCampaignSave() {}` written in the class and `terrain.h` read ahead
  of `game.h`, adventuremapwindow.obj emits `??_H` right ahead of `Open`,
  every customcampaign/campaign editor row stays exact, and the record adds
  139 handles to hero.cpp, 141 to singleselectionwindow (whose
  `OnKillFocus` stays in its window, `_C` at 16). Four game functions
  leave theirs (`homm3 vc6 states`, after the commit above):
  `hero::GiveArtifact` (`_C` at 10, needs 20..63 mod 64),
  `army::do_attack` (needs +3..+14 or +16..+48 behind `gpCombatManager`),
  `advManager::monsters_sell_out` (anything but 0, 62, 63 behind
  `akCreatureTypeTraits`) and `TCampaignBrief`'s constructor, which needs
  the handles between `gText` (kb.h) and `gpGame` to change by exactly
  -18 or -40 (mod 64). The patch:
  `/tmp/nix-shell.i0TcMj/claude-1000/s/808502094157/scratchpad/OZ2/fact3.legacycampaignsave.patch`.

## Fold survivors

Which copy `/OPT:ICF` keeps decides about half of the game's code-order
breaks and some vtable slots. The rule below was read from the pinned
LINK.EXE 6.00.8447 and checked element by element against a live link
(2026-12-03, layout lane; scratch in `build/layoutC/s10`).
`homm3 verify icf-survivors` (`scripts/homm3/verify/icf_survivors.py`)
implements it for any image.

- `/OPT:REF` turns ICF on unless `/OPT:NOICF` is given: option parsing at
  0x448e63 sets the image byte +0x134 (ICF) and +0x149 (REF), and 0x44abba
  copies REF into ICF when ICF was not named. Iterations default to 2
  (global 0x4690d4).
- **The array.** The COMDAT selection routine 0x4627e0, called once per
  section in section-header order while pass 1 reads a module (0x46137f),
  appends the section's per-section record to the array at 0x496398
  (count 0x49639c; append at 0x462ec0) when the predicate 0x433610 holds:
  executable (0x20000000), raw size > 0, not the linker's own module, not
  in `.debug`, and the COMDAT symbol not spelled `_$E...` (strncmp at
  0x433653). Only kept sections get there: the first definition of an
  external COMDAT (a duplicate returns earlier), every static COMDAT (a
  static symbol skips selection at 0x4629bf), and every associative
  section whose parent was kept (exception funclets `.text$x`; their name
  is null, so the `_$E` test does not apply). Modules come in pass-1
  order: the command-line objects, then library members in the order
  `/VERBOSE` prints `Loaded`. Short-format import members add nothing;
  long-format ones add their 6-byte `.text` thunk (DDRAW.LIB's
  `DirectDrawCreate` in the game). For the candidate game link the array
  holds 8607 entries, the same count and keys as LINK's memory at 0x4336cb
  under winedbg.
- **The sort.** The ICF pass 0x433690 calls MSVCRT's `qsort` (0x4336cb)
  with the comparator 0x4337f0, whose key is the section's raw size
  (con+8 minus con+0x14) and then its relocation count (con+0x24, copied
  from the section header at 0x463233); null entries go last. Nothing
  else (contents, checksum, name, module, index) enters the key. The sort
  is the pinned MSVCRT.DLL's `qsort` (0x7801f230), VC6's CRT `qsort.c`:
  below nine elements a shortsort that swaps the first maximum to the end;
  above, the middle element as pivot, `<= 0` / `>= 0` scans, and recursion
  on `[lo, higuy-1]` and `[loguy, hi]` (elements equal to the pivot that
  both scans passed are not sorted again). It is unstable.
- **The folds.** Runs of equal keys go to 0x433fd0: for each element in
  array order that is not folded yet (and referenced, under REF), every
  later element of the run with the same relocation signature (elem+0x14)
  that the deep comparison 0x4340e0 finds identical (bytes, relocations,
  relocation targets compared recursively) is folded into it (con flag
  0x4000, con+0x10 = survivor). So **the survivor of a fold group is its
  first copy in the sorted array**. The verbose link prints each group
  (0x434630): `Selected symbol` is the survivor, `Replaced symbol(s)`
  follow in sorted-array order.

Measured: the 30 scratch cases of `build/layoutC/s8/icf`, the scratch set
`build/layoutC/s10/q` (51 to 63 entries: the quicksort branch, duplicate
inline COMDATs, direct-call imports, members of a library), scratch links of
game objects, and the candidate game link: all 204 fold groups and the
order of their replaced copies (7613 pairs) agree.

Consequences:

- The names of the folded functions never matter; a names-only change
  elsewhere matters when it changes the array (a library member pulled or
  pulled in another order, as the four CRT spellings did).
- A survivor is a function of the whole array. Removing one entry from the
  candidate's array moves about 110 of the 204 survivors (median of 28
  trials); one key 16 bytes larger moves about 12. So no single source
  fact moves one survivor, and a survivor row is not evidence for a fact
  of its own unit. Retail's survivors come out only when the array is
  retail's: every module's kept COMDAT code sections, in retail's module
  and section order, with retail's sizes and relocation counts.
- Against retail (2026-12-03): retail's body for 103 of the 204 groups
  sits between two placed contributions of one member's module, which
  identifies retail's survivor; the candidate agrees for 43. Giving the
  28 non-exact functions whose key differs retail's key (extent rounded to
  16, delinked relocations plus `fs:[0]` fields) moves 4 survivors and
  agrees for 44; also moving the 16 COMDATs that retail selects from a
  later object agrees for 39. The rest of the difference is array
  membership that the candidate cannot see yet: code-absent and
  code-unplaced bodies, other first-emitting objects for inline and
  template COMDATs, and COMDATs no object references (these are in the
  array but not in the image). The fold rows therefore wait for the other
  rows; they are a check that the array is retail's, not a list of
  individual facts.

Retail's survivors as constraints (2026-12-07, lane OC; `homm3 verify
icf-survivors --relink --retail [--sensitivity N] [--edits FILE]`): a
group's survivor is the member whose module brackets the group's retail
address between its own linked, unfolded sections (members with the same
bracket form one set). Read back from the candidate's own image this gives
the model's survivor for all 117 groups it places. Against retail the
campaign editor's model meets 72 of 123 placed groups, and deleting one
entry that the image proves present gives 62 to 82 (median 73): the
candidate is at the level of a random array. The survivors are chaotic in
the array (a deletion near its start changes most groups, one at its end
few), so a wrong group does not point at its equal-key run or at the
object that differs, and greedy single edits only sample that noise (the
best of 680 deletions of unreferenced COMDATs reached 70 of 123 with the
older heuristic, the null's tail). Retail's 11 Victor keys put into the
model change no survivor. The fold rows close only with the whole array.

A fold row (2026-12-03): retail's 0x41bed0, in
objnames' run (the fourth object), is the scalar deleting destructor that
calls `~runtime_error` (0x4b6be0). It is `??_Gruntime_error`, which
objnames, objecttype and forcefeedback all define (each constructs a
`runtime_error`), folded with forcefeedback's identical
`??_Gt_create_failure`: retail keeps objnames' copy, the candidate
forcefeedback's (code-order row `0x41bed0 forcefeedback.obj
??_Gruntime_error follows ??0t_enclosure`). So objnames need not construct
or destroy `t_create_failure`; the claim in `forcefeedback.cpp` names the
fold group, and the row follows from the whole array (above).

### Fold survivors as a link step (lane OL3, 2026-12-12)

The initial source search stopped at the following observations.
The [offline solver](icf-array.md#searching-order-and-emission-together)
now checks whole families against the mapped address order. The stated
survivors remain a diagnostic reference for that search.

- The model still reproduces LINK (all 201 groups of the verbose relink),
  and against retail it is at the level of a random array: 64 of the 138
  groups `--retail` places (null over 30 random deletions: 50 to 72). The
  body of each group read from retail's own references (below) settles 180
  groups; the candidate keeps retail's copy in 83.
- The array is not a function of what the image shows. Of the candidate's
  8,896 entries, 2,586 are COMDATs no linked code references (unreferenced
  members, their funclets, the library members' unused inlines): they take
  part in the sort and leave no byte, and the same holds for retail's. One
  such entry more or less moves about half of the survivors
  ([above](#fold-survivors)). This makes a survivor count unreliable
  for ranking object orders or first-instantiating objects.
- The sort is retail's: MSVCRT's middle-pivot quicksort meets 83 of the
  180, the later median-of-three variant 80, a stable sort 87 and a
  reversed stable sort 74; none is a better runtime.

The following historical experiment forced one member per group. The
stock link no longer uses the comparator modification or the input
marking; the editors' separate forced link does
([editor link](editor-link.md#the-forced-link-2026-12-19)), with a mark
of 0xFFFF instead of 1.
See the [current link result](#complete-link-result-2026-12-19).

- **LINK.** `link-icf.exe` is the pinned LINK.EXE with its ICF comparator
  (0x4337f0, 144 bytes) rewritten: the same null rules, size key
  (con+8 minus con+0x14) and relocation key (word con+0x24, zero in the
  linker's own module), then the section's COFF line-number count (word
  con+0x26, which 0x46323a copies from NumberOfLinenumbers), the larger
  first. Equal keys are what qsort leaves unordered, so the fold loop
  (0x433fd0, first copy of a run absorbs the later identical ones) keeps
  the marked copy. The count has no other use without `/DEBUG` (0x44ed80
  and 0x44e406 read it for line information only). The copy loads the
  pinned MSVCRT like `link-native-crt.exe`; the link selects it only when
  the image has a table.
- **Inputs.** `config/retail/icf-survivors.tsv` names one copy per group
  (retail address, module as `/VERBOSE` prints it, COMDAT symbol, LINK's
  key, checked against the section). The link copies each object or
  library holding a row into `build/exe/icf-marked/` with that section's
  NumberOfLinenumbers set to 1; a default library (LIBCMT, LIBCPMT) is
  found there first through a leading `/LIBPATH`. Nothing else changes.
- **Checked:** with an empty table the patched LINK writes the stock image
  byte for byte; marking 193 sections of unique keys in 76 objects (no
  order can change) writes it byte for byte too, map included; the model's
  tie-break (`sort_array`: larger count first) agrees with the verbose
  relink for all 201 groups and all replaced copies.
- **The table.** `homm3 verify icf-survivors --relink --write-table FILE`
  reads retail's body of each group where retail's own references to its
  members land (each relocation of a placed section that names a member,
  read in retail's bytes at the section's link-diff address; the address
  most members agree on) and takes the member whose module brackets it
  between the module's own placed sections, else the nearest. `--check-table
  FILE` then says, per row, whether the linked body sits between the
  contributions retail has around it. The committed rows were reviewed
  that way: of two generated tables (the bracket of the old `--retail`
  rule and the nearest-member rule) each group keeps the row whose body
  had retail's neighbours (`--check-table`: 143 rows both, 36 one, 22 none; the 22 sit in
  template tails whose order differs anyway), and `ArrayUnwindFilter` /
  `FrameUnwindFilter` (a `".text"` static the verbose names cannot pair) is
  frame.obj's copy, as in the campaign editor.

Measured (game, from 16c4b7caf + a3842f895): `code-order` 202 -> 121,
`data` (vtable slots) 16 -> 4, `code-absent` 0 -> 33 (below); the 180 settled groups all keep retail's copy. `.text`'s
same-offset figure barely moves (75,585 -> 75,521) because the section is
still 1,152 bytes short ahead of every survivor (`section-sizes`, the
`??_H` iterator at 0x4013d0 and the template tails), as FZ warned.

**The partition differs too.** The deep comparison 0x4340e0 compares the
two sections' flags (con+4) and their COMDAT selection (con+0x3c, the
section symbol's aux byte, 0x4628a7): an out-of-line member (selection 1,
`NODUPLICATES`) never folds with an inline one (selection 2, `ANY`), even
with equal bytes. Retail's references show bodies that our groups merge
or split, each a definition retail wrote inline where the tree has it out
of line or the reverse. The `code-absent` 33 bytes are another split:
retail keeps a second copy of the `runtime_error`-style deleting destructor
at 0x4b66d0 (forcefeedback's range) besides objnames' 0x41bed0, and our
single group can keep only one; which of its members differ is not yet
read.

| retail body | what our partition does | so retail had |
| --- | --- | --- |
| 0x5bc7e0 (`ret 8`, `textWidget::zBufferDraw` and the other out-of-line `zBufferDraw`s) | folds `type_quest::notifyHeroDefeated`, `notifyMonsterDefeated` (every quest vtable's slots 9, 10) into the inline `_Destroy` group at 0x404140 | both out of line; the tree's are in-class in `quest.h` |
| 0x404140 (`ret 8`, the inline `_Destroy`s) | folds `CSpriteWidget::zBufferDraw`, `CBitmapWidget::zBufferDraw` into 0x5bc7e0 | both in-class (Dreamcast's bodies are at singleselectionpopups.cpp:67 and :99, among the class declarations, so the classes stood in that source); the tree defines them out of line |
| 0x485d80 (`ret 4`, `t_start_bonus::setTown`) | two groups end there: setTown's (selection 1) and the inline `imbue` group, which holds `t_crossover_options::apply`, `setTown`, `t_start_hero_options::apply`, `setTown` and `type_quest::complete_quest`; retail's `imbue` is alone at 0x454270 | the five out of line |
| 0x4ec560 (`xor eax,eax; ret 4`, `inputManager::Main`) | two groups end there: Main's and the inline one of `type_quest::AI_cost` and both options' `getIconIndex(int)`; that group's `CNetMsgHandlerPause::HandleNetMsg` is alone at 0x555180 in retail | the three out of line; `HandleNetMsg` inline (Dreamcast: remote.h:659) |
| 0x5ff8d0 (`CHeroWindowEx::GetRolloverWidget`) | `t_start_building_bonus::getIconIndex` sits in the inline `showmanyc`/`sync` group (0x454060) | out of line |
| 0x5b3a40 apart from the `usesBitmapIcon` group (0x484d50) | `TRockTraits::hasSpecialTiles` (rmg_terrain, shared with the map editor) folds into it | in-class |
| 0x5324b0 and 0x532860 | `type_road_map::getTileTerrainType` and `type_river_map::getTileTerrainType` (rmg, shared) fold | one of the two in-class |
| 0x557900 (`mov eax,[ecx+8]; ret`, between remote's `~CNetMsgHandler` and `SetAbortPopupMsg`) | `CNetMsgHandler::GetAbortPopupMsg` and `t_start_spell_bonus`/`t_start_artifact_bonus::getIconIndex` fold into the inline `vector<widget*>::end` group (hero's 0x4e64f0) | the three out of line; `GetAbortPopupMsg` in remote.cpp at that place (SoD 3.1 /Od 0x63c4a0 and Mac 0x2155ec lie there too). Applied by lane OL4: our body now links between the same two functions |

Mac and SoD 3.1 place every out-of-line body of this table (lane OL4):
Mac has a gap of the right size and shape at each definition place
(`li r3,0; blr` or `lwz r3,8(r3); blr`, 8 bytes; `blr`, 4 bytes) and the
/Od object the body itself: `AI_cost` between `~type_quest` and
`hasExpired` (Mac 0x164104), `complete_quest`, `notifyHeroDefeated`,
`notifyMonsterDefeated` behind `hasExpired` (0x16416c..0x164177); the
spell and artifact bonuses' `getIconIndex` behind `getIconResourceName`
(0x09202c, 0x092838), the building bonus's behind `apply` (0x092788);
both options' `getIconIndex(int)` behind `getIconResourceName` (0x09391c,
0x093ce8); the crossover options' `setTown`, `apply` behind `read`
(0x093bd0, /Od order) and the hero options' `apply`, `setTown` behind
`getStartingHeroId` (0x093e98).

Measured and not applied (2026-12-12, on 16e9d56cc; every function keeps
its bytes, the dips are handle state; `quest.h` is read through `seerhut.h`
and `game.h`):

| set | game functions that leave CUR 100 |
| --- | --- |
| `remote` (`GetAbortPopupMsg`) | none (applied) |
| `customcampaign` (the nine above) | `army::do_attack` 99.96, `TCampaignBrief::TCampaignBrief` 99.82, `game::TransmitSaveGame` 99.98 |
| `customcampaign` + `remote` | `do_attack` 99.96, `TransmitSaveGame` 99.98 |
| `quest` (the four) + `remote` | `TCampaignBrief` 99.82 |
| `quest` + `customcampaign` | `TCampaignBrief` 99.82 |
| all three | `TCampaignBrief` 99.82, `hero::GiveArtifact` 99.91 |

Patches with the Mac claims and the /Od order:
`/tmp/nix-shell.i0TcMj/claude-1000/s/808502094157/scratchpad/OL4/customcampaign_ol4.patch`
and `quest_ol4.patch` there. When they land, their groups merge as in
retail and the table's two rows at 0x485d80 (and 0x4ec560) become one,
plus a row for the group left behind (`imbue` at 0x454270).

### Counting missing and extra copies in the game (2026-12-12)

At a1fc46a0e the game's linked `.text` was 1,136 bytes short. All of
that difference can be located with the placed contributions. Deduplicate
the pairs of (retail address, linked address) first. Count the aligned
extent once for every additional retail address at one linked address
(1,872 bytes missing), and subtract the converse (784 bytes extra).
There is a single uncovered span, 0x4b66d0..0x4b6700, the 33-byte deleting
destructor and 15 bytes of alignment. Thus 1,872 + 48 - 784 = 1,136.
The two directions matter even where a changed fold increases the net gap.

* One group accounts for 1,584 of the 1,872 bytes. Retail calls the same
  528-byte vector insertion at 0x404200 (int), 0x423130 (army pointers),
  0x473600 (string and campaign-header pointers) and 0x54d120 (the
  remaining types). All four call 0x616ed2 at +0x58 and 0x60ab30 at +0xd2.
  Their other bytes agree. Our contributing sections have the same
  selection and checksum, 2 and 0x0e5a56c7.
* For the first copy, reading window.h and button.h before mapcell.h
  gets the vector instances ahead of the terrain bitset. However the
  const `TObjectType::isRecommendedTerrain` in objecttype.h, reached
  via game.h and advmgr_objects.h, calls `test` directly. C1 writes
  `bitset<10>::_Xran` a round early. Using the const subscript as in the
  cell queries puts the 176-byte string assign and int insertion ahead
  of `_Xran` as in retail. The insertion still folds, with the same
  checksum. The header experiment remains unapplied.
* The popup classes above now stand in their source file. Both
  zBufferDraw slots belong to the inline group. The two Main bodies
  and CAdvancedOption's now share one copy, removing 32 extra bytes
  and two order breaks (105 to 103). LINK currently keeps scenarioinfo's
  copy. Retail keeps the one in singleselectionpopups at 0x575a10.
  [The section checksums](../vc6/emission-order.md#a-following-symbol-can-keep-two-identical-bodies-apart-2026-12-12)
  explain why the two ordinary definitions previously stayed separate.

### What the link left on 2026-12-14 (lane P15)

At 59c57af3a the candidate first did not link: the survivor table still
named the road painter's `_getCellInfo` with its public spelling. With
the private one (`EBEX`) `link-diff` gives code-absent 1,389 and
data-absent 437, and every byte of both belongs to a function below 100
or to the generator's mask split:

| Bytes | Retail | Cause |
| ---: | --- | --- |
| 380 | 0x535bb0..0x535d2f | four `rmg` masks emitted ahead of `tryAddObject` ([measured below](#shared-resource-and-generator-definitions)); the candidate's copies are the 384 unplaced bytes |
| 858 code, 429 data | 0x62b8d0..0x62bc2a, 0x64d1a8, 0x64d1d4 | `game::Load` (97.93%): its 78 unwind funclets, FuncInfo and 612-byte unwind map |
| 55 code, 8 data | 0x6382d0..0x638306, 0x659cb8 | `type_triangle_map::type_triangle_map` (83.35%): five funclets and its FuncInfo |
| 56 | 0x5b3e40 | `getTransType`, which `getTransitions` (87.59%) now expands at all eight calls |
| 40 | 0x5b8cd0 | the tree set's `_Distance`, which `changeTerrain` (81.30%) now expands |

The handler stubs (0x62bc2a, 0x638307) are pushed by 0x4bcda5 and
0x5fd015. `link-diff` places the funclets of a function whose bytes
differ through its exception structure; these two no longer have
retail's number of funclets. The same dips account for code-exact 1,024
(`GetRandomMonster`, `TransmitSaveGame`, the quest creature generator,
`getTransitions`, `changeTerrain`, the Voronoi constructor), the two
data-spacing rows of the game and Voronoi FuncInfo runs and the
section sizes (+240 in `.text`). They close with the state work recorded
in [od-structure](od-structure.md#complete-state-dips-from-sod-forms).

Of the 14 code-order breaks, three are the generator's masks and the
two later precompiled bodies, seven are `vector<hero>` members and the
hero destructors in campaignwindow (3), customcampaign (3) and
singleselectionwindow (1), and four are template members: `events`'
vector erase (0x54c6f0) behind `rmg`'s packed vector erase (0x54cfd0),
the byte vector destructor whose retail copy is 0x46a650 behind the
terrain painter's destructor, and two Voronoi half-edge vector members
(`_Ucopy`, retail copy 0x574ce0, behind `insert`; `_Ufill` behind the
unit's initializer at 0x5fdf50).

### The hero pools' uncalled helper (lane P19, 2026-12-14)
Seven of P15's fourteen breaks were `vector<hero>` members and `hero`'s
implicit members: campaignwindow's `~vector<hero>`, `~hero` and
`??_Ghero` (0x45fc50, 0x45fc90, 0x45ff00), customcampaign's `size`,
`capacity` and `_Ufill` (0x48b470, 0x48ce20, 0x48d970) and
singleselectionwindow's copy constructor (0x58fef0). Each object was
already the first contributor in link order; the bodies stood too late
inside it. Their class came behind every other vector of the unit in each
round of the closing batch, because only the template bodies of
`vector<vector<hero> >` instantiated `vector<hero>`.
SoD 3.1 shows the same without inlining. Its campaignwindow writes
`vector<vector<hero> >::size` in the first round, behind the pool
assignment (0x4adae0), and `~vector<hero>`, `_Destroy`, `deallocate`,
`destroy` and `std::_Destroy<hero>` as one run behind the deleting
destructor (0x4aeb20..0x4aec60): the destructor was written before the
deleting destructors' round and became needed only there. No
campaignwindow body references it, so a header inline that no build emits
did: a pool count and a default-constructed hero vector, no copy or
assignment of one (either moves `hero`'s copy constructor and `??_Ghero`
ahead in Complete) and nothing on the artifact pools (a temporary artifact
vector moves `~vector<type_artifact>` ahead in SoD).
`SCampaign::addCrossoverHeroPool` in `customcampaign.h` is that helper; its
name and statements are inferred
([emission order](../vc6/emission-order.md#an-uncalled-header-inline-writes-its-references-in-the-first-round-2026-12-14-lane-p19)).
Game code-order goes from 15 to 9; SoD's campaignwindow successors from
103 to 120 of 120 and customcampaign's from 524 to 536 of 572, no other
unit's successors, spans or jump counts move and the SoD exact count stays
12,610. Three Complete functions take state dips and three come back
([od-structure](od-structure.md#complete-state-dips-from-sod-forms)).
singleselectionwindow's copy constructor is left. Retail emits it behind
`vector<THeroID>`'s copy constructor and ahead of the hero-info tree's copy
constructor and `_Init` (0x58fe80, 0x58fef0, 0x58ff80, 0x58ffc0); ours
emits the tree's two first. No body of the helper moves it. The tree's
class is instantiated by `CMapHeaderData`, which `game.h` defines ahead of
`customcampaign.h`, so in one round its members precede the hero vector's;
retail writes the hero vector's copy constructor a round earlier or the
tree's a round later, through `NewSMapHeader`'s implicit copy constructor
(0x58fa60, which calls 0x58ff80) and the player slot's.
The other breaks after the helper:
| Retail | Break | Cause |
| --- | --- | --- |
| 0x536070, 0x536170, 0x5371c0 | rmg precompiled-header windows | lane P16 |
| 0x54c6f0 (survivor rmg.obj `erase<TRmgVector>`) | behind `erase<bool>` (0x54cfd0) | rmg.obj's round order: retail has `TRmgVector`, the placement rule, connection and point vectors ahead of `vector<int>` and `vector<bool>`; ours instantiates `vector<bool>` (`ScenarioStruct::m_prerequisites`, customcampaign.h) and `vector<int>` (button.h and others) through `includes.h` before rmg.h. The generator's includes are P16's |
| 0x46a650 (survivor cmbtmgr.obj `~vector<bool>`) | rmg_terrain's `~vector<unsigned char>` kept instead | the two bodies are identical, but rmg_terrain's copy is followed by the dirt mask's initializer `_$E15`, whose new names enter its checksum (0xe47c473a against cmbtmgr's 0x0db1c165), so LINK does not fold them ([following symbol](../vc6/emission-order.md#a-following-symbol-can-keep-two-identical-bodies-apart-2026-12-12)) |
| 0x574ce0 (survivor seerhut.obj `_Ucopy<TCreatureType>`) | rmg_voronoi's `_Ucopy<TRmgHalfEdge*>` kept instead | the same: followed by `_$E16` (checksum 0x6af5833c against 0xf08f8da2) |
| 0x5fdf20 | rmg_voronoi's `_Ufill` behind `_$E16` | retail emits `_Ufill` before the masks' initializers; SoD 3.1 also writes `allocate`, `construct`, `swap` and `copy` ahead of `_$E16` (0x727170..0x727260) where ours writes them behind. Where the initializers fall among template instances is the same open question as the four rmg masks ahead of `tryAddObject` |
| 0x619f9c | LIBCMT `thread.obj` behind `access.obj` | new since P15's link; library member order |
### The editors' links on 2026-12-14 (lane P19)
The map editor's delink had failed in its last step ("unclaimed semantic
compiler functions" for the two map destructors claimed at GameMap.cpp's
0x424921 and 0x426cfb) because the worktree's editor objects predated the
claims. Building them (`homm3 --image h3maped build --fast`, which then
stops in its own normalize step against the old targets) and delinking
again is all it needs; `placements --write` changes only two evidence
strings.
| `link-diff` | h3maped before | h3maped after | h3ccmped |
| --- | ---: | ---: | ---: |
| code-order | 360 | 323 | 69 |
| data-order | 145 | 129 | 21 |
| data-spacing | 174 | 170 | 30 |
| placement-conflicts | 16 | 5 | 0 |
| bss-misplaced | 844 | 844 | 10 |
| section-sizes | 248 | 248 | 64 |
| bss-size | 32 | 32 | 32 |
| padding | 50 | 50 | 47 |
| code-unplaced | 0 | 0 | 32 |
| data-unplaced | 4 | 4 | 0 |
| imports | 0 | 0 | 15 |
All 6,274 and 1,610 functions are exact; code-absent and data are 0.
"After" is the stream constructors declared first in GUIGameObject's two
specialized-object templates (GUIGameObject's breaks 100 -> 55). What is
left, by cause:
- **Per-class closing batches.** Most of GUIGameObject's 55 are the
  batches behind each class (`??_E`, `??_G`, the destructor, `clone`,
  virtual-base thunks), whose class order follows the front end's heap
  addresses ([emission order](../vc6/emission-order.md#mechanism)).
  Quest.obj's 11, its visitor `accept` bodies, also stand behind their classes'
  destructors and deleting destructors; not investigated further.
- **Template rounds in the model sources.** GameMap (64), BlackBox and
  BlackBoxPropsContentsPage (12 and 18) and EditQuestDlg (9) put bitset,
  tree and vector members in other rounds than retail; each needs the
  reference or declaration that writes them, unit by unit.
- **`.bss`.** The 844 misplaced statics are in 18 objects, mostly the
  terrain masks and function-local guards of objects that read
  `stdafx.h` precompiled or not (walk against insertion order,
  [editor link](editor-link.md#what-bss-says-about-the-precompiled-header-2026-12-06));
  GameMap alone has 25 of its 27 away.
- **The campaign editor's code-unplaced 32 and padding 47 (ceiling 38)**
  are new since the 2026-12-14 bank. MemoryDC's copy of
  `TGDIObjectSelector<CBitmap>::TError::TError()` is kept, at 0x429430,
  for retail's body at 0x429420, which ScenarioPropsProloguePage claims as
  a compiler-generated `TError` constructor, so `link-diff` does not pair
  them; `link-diff` also warns that 91 objects are newer than the image's
  address identities. Recheck after the image's targets are refreshed
  before treating it as a code change.
### Which definitions share code in Complete

The retail vtables identify shared addresses even where the bodies have
no callers. The other builds distinguish two ways VC6 emitted them.

* The experience, skill, artifact, creature and resource quests share their
  type getters with the ordinary event record getters at 0x49a680,
  0x49a9b0, 0x49acf0, 0x49af30 and 0x49b180. Both Mac and SoD 3.1
  place each getter between that quest's description and satisfaction
  methods in seerhut.cpp. All nine definitions now follow this order.
* `ScenarioStruct::getRegionDescription` and `type_quest::getCompletionText`
  share the string copy from +0x28 at 0x45bad0. Mac and SoD place each
  getter beside its first caller. Both are now defined in class. The
  high score and multiplayer edits likewise share the three focus methods
  at 0x510850, 0x510870 and 0x510890. Defining the multiplayer dialog
  methods in class in Dreamcast line order also puts its deleting
  destructor immediately after `UpdateOK`.

These changes remove 480 bytes of duplicate code. Compared with f04503509,
the excess falls from 624 to 144 bytes and the missing copies from 1,760
to 1,744. The 48-byte gap at 0x4b66d0 remains. The net shortfall of
1,648 bytes crosses the 4 KiB file alignment boundary, moving all following
sections a page earlier. The four vector insertions alone account for
1,584 bytes of missing copies.

### Four copies of the 528-byte vector insertion

The four bodies have equal code and relocation targets. VC6 sometimes
[includes new names from the following function in the checksum](../vc6/emission-order.md#a-following-symbol-can-keep-two-identical-bodies-apart-2026-12-12).
Here the next function is the terrain bitset's range check. Recomputing
the checksum over the code followed by the new, null-terminated COFF
names distinguishes the first three groups. The last uses the code alone.

| Retail address | Element type | Distinguishing names from the range check | Checksum |
| --- | --- | --- | --- |
| 0x404200 | int | string npos | 0x2483c37b |
| 0x423130 | army pointer | type_info vtable, string npos, empty string | 0x3adf9fa5 |
| 0x473600 | string and campaign header pointers | type_info vtable | 0x09c2523a |
| 0x54d120 | other four-byte elements | none | 0x0e5a56c7 |

Dreamcast places the window, widget and button code ahead of the map
cell in adventuremapwindow, and the army ahead of the hero in ai.
The map cell conversion uses the editor's object type table. Including
that table through advmgr_objects.h also brought a direct bitset test
into unrelated units a round early. The test itself is unchanged.
Dreamcast declares `button::remove_hotkey(int)`. Its inferred indexed
erase accounts for the order of `begin`, `end` and `_Destroy` in SoD 3.1.
Checking the index also puts `vector<int>::size` at 0x421190 between
the insertion and destruction helpers. An unchecked erase puts it at
0x421d80. Searching by key also fits the Chinese order. An earlier reconstruction
of `CEnterNameEdit::OnKeyPress` changed with that version. With the
recovered town declarations both implementations give the same retail
`OnKeyPress` and `OnKillFocus`. Neither result establishes what the
unused method did.

The other owners matter too. Reading the terrain masks before the local
headers in creature_bank, event_record and overview puts the range check
ahead of their insertions. Otherwise the artifact insertion joins the army
group and the shroud and text widget insertions keep extra copies.

The linked groups now agree with all four sets of retail callers. Their
addresses still depend on earlier code order. Compared with f96ecadcb
the two extra copies (144 bytes) are gone, and the separate search erase
accounts for another 64 bytes. The remaining 144 bytes missing from
`.text` are three aligned spans at 0x4b66d0, 0x5324b0 and 0x5b8060.
The file size, section offsets, import tables and resource bytes agree.

### The last three code spans

Starting at 388bfc2a5, three missing copies of 48 aligned bytes each
accounted for the remaining size difference. The existing link line and
folding rules are unchanged.

| Retail address | Evidence for the separate copy |
| --- | --- |
| 0x4b66d0 | The vtable at 0x63e60c points to its own deleting destructor. SoD 0x534750 precedes the implicit destructor at 0x5347a0. Precompiling the standard headers gives this wrapper checksum 0x3d185aa6, distinct from 0x062bff37 at 0x41bed0. See the [fold replay](icf-array.md#the-force-feedback-exception-and-the-hero-table). |
| 0x5324b0 | Mac 0x22ed88 and SoD 3.1 0x5f89a0 place the road adapter's `getDimensions` between `setTileRoadType` and `getTileRoadInfo`. The river constructor now follows the road adapter's `getTerrain`. Its new names distinguish the road and river getters (0xa084cf76 and 0xf0815961). The two `getSize` methods still fold together. |
| 0x5b8060 | SoD 3.1 places the byte vector's `_Ufill` (0x6c26b0) after the packed cell erase (0x6c2510). The painter needs `TilePoint.h` and the placement interface. Pulling in the generator's disabled-key vector through `tiles.h` had introduced the specialization too early. The following string erase now distinguishes this copy from 0x48db70. |

The editor emits the three tile setters immediately after their callers.
In SoD 3.1 they occur in the header helper run. Conversely, Mac 0x22d26c
and 0x22d308 and SoD 3.1 0x5f6c00 and 0x5f6cb0 place the cell's
`removeObject` and `getObjectType` between `clear` and the map constructor.
Both builds also place the template zone's constructor, destructor,
town selection and connection lookup together. With these definitions
and the treasure group methods in native order the game emits four
terrain masks before `tryAddObject` and six after it.

The link now accounts for the complete 0x2385fa bytes of code with no
missing or extra spans. Headers, imports, resources, section sizes and the
initializer sequence agree. Code order, static data and addresses still
differ. A span identified by its body may be linked at another address.

### Selection controls, network files and the terrain painter

The Dreamcast line records put the transfer manager and the local chat
and edit classes together in the selection source. SoD 3.1 emits the
manager constructor between the file slider and the chat slider
(0x670530) and delays the destructor to the window teardown. In-class
definitions reproduce this run. SoD emits each of the six map comparison
operators after its own `_Unguarded_insert` (0x689e10 through 0x68b030).
Complete expands the size comparison everywhere and retains the other
five there. Reading `gamecontext.h` ahead of `game.h` places the four-bit
mask members before the map tree in this unit and before the spell mask
in the game unit. See [indirection rounds](../vc6/emission-order.md#the-closing-batch-template-instances-2026-12-07-lane-fo-b).

Dreamcast attributes the hot-seat dialog to the multiplayer window
source, lines 629 through 844. In SoD 3.1 the getter at 0x5c3c10 is
followed by a deleting wrapper at 0x5c3c30. Its call at 0x5c3c3f goes
through 0x40a61e to the dialog destructor at 0x5c3950. Defining the
methods in the local class gives the same order in Complete (0x512530,
0x512540). An ordinary constructor wrote the wrapper ahead of the
destructor and the three handlers.

The first ordinary definition of `t_net_file` needs its vtable. SoD 3.1
(0x5c4600, 0x5c4700, 0x5c4770) and Mac (0x223168, 0x2231cc, 0x2231f8)
put both constructors ahead of the destructor. Complete expands both
constructors and keeps the deleting wrapper at 0x512ad0.

Both the editor (0x4bd0b4 and 0x4bd0d1) and the game (0x5b76d0 and
0x5b76f0) emit the owning `auto_ptr` destructor followed by the painter
destructor. Mac also emits the latter on use (0x259be4). Reading the
placement interface first and defining the painter destructor inline
beside its owner recovers that order. Reading the painter ahead of
`terrain.h` changed the packed vector destructor and `_Ufill` checksums
and left two extra copies. The painter can stay private to the source
with its anonymous-namespace argument types.

Removing the painter from the generator's includes initially changed
four bytes of `writeMapHeader` at 0x54a134. The generator was missing
a zone operation. SoD 3.1 calls 0x618e90 at 0x618d3a with the entrance
by value. It copies the three coordinates to +0x30 and sets the flag
at +0x3c. Mac 0x2490c8..0x249108 retains the second copy. SoD also
calls the template accessor at 0x602fc0 from town placement, guard
valuation, mine placement and header writing (0x618a74, 0x618edf,
0x619eaf, 0x61fb58). The last two test the flag through 0x618a20.
Restoring these calls preserves the game and editor generator bodies
with the placement interface alone.

The placement interface and its tile declaration precede the terrain
masks. Reading the tile after the masks inserts two mask initializers
between the packed cell and byte vector destructors. That puts
`_kDirtMask` into the packed cell destructor's
[checksum](../vc6/emission-order.md#a-following-symbol-can-keep-two-identical-bodies-apart-2026-12-12)
and leaves an extra 48 bytes at 0x5b7900. Reading the tile with the
interface keeps the destructors together. The include order is inferred.

### Campaign handler statics in the incremental link

**Reconstructed.** SoD 3.1's incremental link reserves space after
each large contribution. To locate the unused cells, link isolated
`.bss` contributions of the observed sizes and alignments with VC6
LINK 6.00.8447, `/DEBUG /INCREMENTAL:YES`. Use a public symbol at the
start of each contribution to read its offset in the map. The two
four-byte entries represent the tree statics. The three loaders each
have an eight-byte buffer followed by a one-byte guard in this build.
The music loader reads its guard at 0x4abedb and passes its buffer to
the constructor at 0x4abf0a.

| Contribution | Size | Alignment | Map offset | SoD address |
| --- | ---: | ---: | --- | --- |
| Briefing | 68 | 4 | +0x00 | 0x821838 |
| Tree statics | 4 each | 4 | +0x54, +0x58 | 0x82188c, 0x821890 |
| Map, movie, music loaders | 9 each | 8 | +0x60, +0x70, +0x80 | 0x821898, 0x8218a8, 0x8218b8 |
| Campaign window | 52 | 4 | +0x8c | 0x8218c4 |
| Castle | 64 | 4 | +0xcc | 0x821904 |

Anchoring the map at the music buffer predicts the two tree addresses
and Castle's first mask independently. The 16 bytes at 0x82187c and
12 at 0x8218f8 are incremental link space. This puts one unused dword
before Lava in **each** handler's object, at 0x821838 and 0x8218c4.
The other dwords are at 0x82184c between Snow and Rough in the briefing
and 0x8218e4 between Swamp and Subterranean in the window.

**Proven.** SoD saves four switch selectors in `CampaignWindowHandler`
at 0x4ad54f, 0x4ad560, 0x4ad5dc and 0x4ad63d. The index stored at
0x4ad583 is the selected campaign after subtracting 108. For the hover
caption the code subtracts 108, subtracts the first campaign, then adds
101. With those switches and the byte exit flag, the handler matches
all 194 instructions under `homm3 odbuild score`. The briefing handler
similarly matches 571 of 571. The comparison masks address fields.

**Reconstructed.** Dreamcast records both `int` statics before the first
`S_BLOCK32` in each file-local handler. With the file-local Windows
names, moving both window declarations into the hover block gives
keys 324 and 558 in Complete, but 406 and 45 in SoD. Neither SoD key
fits. For the briefing, no common scope through 73 accounts for the
gap before Lava in SoD and either gap in Complete.

The [SoD jump table](od-structure.md#campaign-callbacks) independently
places `TCampaignWindow::CampaignWindowHandler` and
`TCampaignBrief::message_handler` in the intervals for private static
members. The enclosing name enters VC6's key for each local static.
With both declarations back at function scope (`?1?`), the Complete
fastcall names and the SoD cdecl names give the following predictions.
The SoD debug objects retain the names of the unused cells.

| Handler | Local | Complete key | Complete address | SoD key | SoD address |
| --- | --- | ---: | --- | ---: | --- |
| Window | `x` | 349 | 0x694e3c | 707 | 0x8218e4 |
| Window | `q` | 544 | 0x694e48 | 28 | 0x8218c4 |
| Briefing | `flashTime` | 197 | 0x694db0 | 799 | 0x821860 |
| Briefing | `x` | 435 | 0x694dc0 | 425 | 0x82184c |
| Briefing | `q` | 731 | 0x694dd0 | 11 | 0x821838 |

The timer is read at known addresses. For the unused variables the
observations are holes between known neighbors. The inferred names
predict which cell occupies each hole. No linker intervention is needed
to explain these five offsets.

The [RTM compiler overlay](../vc6/rtm-generation.md) with both
`C1XX.DLL` and `C2.DLL` at 12.00.8168 gives the same local names
and offsets in both objects as SP3. LINK 6.00.8168 gives the same
map offsets above. Check the front end separately when reproducing
this comparison. The compiler stamp reflects the back end alone.

### Campaign hero pools across releases

**Proven.** The optimized Windows games below emit the same six bodies
in the same relative positions. The first is the ordinary destructor of
`vector<hero>`. Relative to it, the hero destructor is at +0x40, the
inner vector's `_Construct` at +0x90, its deleting destructor at +0x210,
the hero deleting destructor at +0x2b0 and inner vector assignment at
+0x2e0. The call from the hero deleting destructor identifies the hero
destructor independently of the identical instruction sequences in other
deleting destructors.

| [Windows image](retail-versions.md) | First destructor | Briefing timer |
| --- | --- | --- |
| RoE 1.4 US | 0x45f470 | 0x666d90 |
| AB 2.2 US | 0x45fac0 | 0x691cd0 |
| SoD 3.0 US | 0x45fdd0 | 0x695e00 |
| SoD 3.2 US | 0x45f830 | 0x694e00 |
| Complete 4.0 US | 0x45fc50 | 0x694db0 |
| CD Projekt SoD 2002 | 0x45fcb0 | 0x697e28 |
| Buka 2003 | 0x45f8e0 | 0x698230 |

In all seven images the timer follows the Lava mask by four bytes.
`bSetupFlash`, the mode flag and `flashLeft` are at timer +0x30,
+0x38 and +0x3c. This order persists across changes to the build
directory, language and compile time. Counting the absolute addresses
in each code section gives the same sequence from Lava to `flashLeft`
in four-byte steps. The only zero counts are at timer +0x10 and +0x20.

```text
Lava timer Rock Dirt Snow  - Rough Swamp slot  - Sub Water Grass setup Sand mode left
   1     4    1    1    1  0     1     1    2  0   1     1     1     3    1    8    6
```

**Reconstructed.** In Complete, `~SCampaign` at 0x45f1ae and outer
vector assignment at 0x45f730 call the ordinary inner destructor
directly. The unoptimized SoD 3.1 deleting destructor calls it at
0x4aeadf, with the callee following at 0x4aeb20. The different first
callers allow the reversal under VC6's
[template emission rules](../vc6/emission-order.md).

The source that queues the destructor early remains open. A header
helper that adds or resizes both pools reproduced the order in a
scratch compile. SoD constructs the temporary directly in
`completeCurrentMap` at 0x4f4dc7 before the push at 0x4f4de6, and
directly in `load` at 0x4f5bb4 and 0x4f5f26. Both helper forms also
changed caller code. Keep the operations in their observed callers.

The SoD 3.1 exception handlers give a separate check on the lifetimes.
All five cleanups call the ordinary destructor at 0x4aeb20 through
0x404827. Match the address loaded into ECX at the constructor call
(0x409b92 to 0x4f7780) with the address loaded again at cleanup.

| Caller | Constructor call | Local | Cleanup call |
| --- | --- | --- | --- |
| `placeCrossoverHeroes` | 0x4f14c1 | EBP − 0x30 | 0x7964c3 |
| `completeCurrentMap` | 0x4f4dc7 | EBP − 0x48 | 0x796873 |
| `pruneCrossoverHeroes` | 0x4f5466 | EBP − 0xcc | 0x7968a6 |
| `load` (legacy) | 0x4f5bb4 | EBP − 0x6700 | 0x7968c6 |
| `load` | 0x4f5f26 | EBP − 0x6be4 | 0x7968f6 |

These cleanup calls lie near the end of the code section, well after the
campaign functions. None points to an additional temporary in a shared
header. An unused inline definition would escape this check.

**Control from Heroes Chronicles.** The GOG chapter builds separate
the current pool operation from the old save conversion. In Complete
the unwind map at `FuncInfo` 0x64be20 for `SCampaign::load` points
states 0 and 4 at 0x62aa20 and 0x62aa43. Both destroy the hero vector
at EBP − 0x28. Warlords reads the first byte at 0x486105 immediately
after clearing the scores and hero pools. It skips the entire legacy
record path and keeps just state 1 for the temporary at EBP − 0x2c.
At 0x486361 it inserts the new hero pools, then destroys the temporary
before growing the artifact pools at 0x4863ed.

| Chapter | Load | Cleanup | Hero vector destructor | Size | Capacity |
| --- | --- | --- | --- | --- | --- |
| Warlords | 0x4860b0 | 0x5ddc68 | 0x486cb0 | 0x486fb0 | 0x4889a0 |
| World Tree | 0x485a30 | 0x5ddcf8 | 0x4865e0 | 0x4868e0 | 0x488250 |
| Fiery Moon | 0x485490 | 0x5ddd88 | 0x486060 | 0x486360 | 0x487d40 |
| Beastmaster | 0x4857d0 | 0x5de268 | 0x4863d0 | 0x4866d0 | 0x488090 |

With the earlier campaign window contribution gone, each chapter
retains the destructor, assignment (+0x40) and size (+0x300) together
in the campaign template group. Placement still calls the source size
first in both comparisons (Warlords 0x4833d2 and 0x483422). The same
order holds without the legacy load. Look for its cause in the shared
campaign declarations before attributing it to the old save format.

The SoD 3.1 template order narrows the search further. In
`customcampaign.obj` the two outer vector classes precede the following
groups. The addresses are for the unoptimized build.

| First body | Element or specialization | Identifying call |
| --- | --- | --- |
| 0x4f7460 | `CampaignScenarioInfo` | constructor at 0x4f4ad7, campaign +0x5c |
| 0x4f7600 | `THeroID` | resize of the assigned heroes |
| 0x4f7780 | `hero` | constructor at 0x4f14c1 |
| 0x4f79f0, 0x4f7bb0, 0x4f7d40 | the three starting option vectors | 0x4f295a, 0x4f29da, 0x4f2a5a |
| 0x4f7f60 | `bitset<145>` | 0x4ef8d3, scenario +0x7c |
| 0x4f7ff0 | `ScenarioStruct*` | 0x4f2e67, header +0x3c |
| 0x4f8140 | `HeroPlaceholderData` | copy at 0x4f14db |
| 0x4f83a0 | `type_artifact` | resize at 0x4f60e5 |

The two inner vectors are far apart. An early use of the hero vector
must still explain the late appearance of the artifact vector.
The mutable hero subscript at 0x4f78f0 multiplies its argument by
0x492 and returns with `ret 4`. Placement and pruning both pass zero
to it (0x4f1663 and 0x4f562e), then call `begin` for the erase.

**Reconstructed.** The option classes precede the scenario and header
records. The hero declaration needs the adventure object enum and
pointers to map cells. Reading all of `mapcell.h` there also brought
in `NewfullMap` and its placeholder vector ahead of both outer pools.
Deferring the hero definition moved the 48-bit mask too late.
SoD calls its constructor at 0x4f66db for the legacy hero's field at
+0x121. The constructor at 0x4f7010 precedes the outer pools.
Dreamcast attributes code to terrain, hero and campaign headers in
that order in this unit. With a forward declaration of the cell,
VC6 emits the 48-bit mask, the outer pools, the progress and ID
vectors, the three option vectors, the 145-bit mask, the scenario
pointers and the placeholders in the observed order. The inner hero
vector still comes late. The game unit itself needs the full map
before the town spell mask, as the insertion at 0x4d1920 precedes
`_Xran` at 0x4d1c80.

The two deleting destructors distinguish an early use of the hero
vector alone from one involving both pools. In the SoD build the
artifact vector's deleting wrapper at 0x4aec80 is followed by the
hero deleting wrapper at 0x4aecd0. The ordinary artifact vector
destructor waits until 0x4af080, after its copy constructor at
0x4aeff0. The paired resize probe above put that destructor directly
after its own wrapper under `/Od /ZI`. A diagnostic that resized only
the hero pools recovered both sequences. No native caller supports
adding such a helper to the header.

**Diagnostic.** Naming `vector<hero>::iterator` as the return type of
`findCrossoverHero` instantiates the class early enough for all three
ordering constraints in `customcampaign.obj`. It leaves the destructor
late in `campaignwindow.obj`. SoD's lookup returns an element address
or null, which gives no reason to prefer the iterator spelling.

This probe changes 16 bytes in `placeCrossoverHeroes`. The two
comparisons in vector assignment at 0x4873f2 and 0x487442 both call
the source's `size` first in Complete. In two identity-checked C2
replays, demand and cost tie at 8 and 6. The [operand ranks](../vc6/regalloc.md)
explain both reversals. In the exact body the source key 0x9e55 beats
the destination's 0x4d63 (`size`) and 0x4d53 (`capacity`). In the early
instantiation the source key wraps to 0x49fd and loses to 0xf90b and
0xf8fb. The inline decisions agree. An earlier declaration therefore
has to satisfy both the template order and the call order.

The [callee handles](../vc6/regalloc.md#6o-callee-handles-can-reverse-two-calls-in-a-comparison)
explain why these constraints can agree. In the hero-only resize
diagnostic, reading the two media headers before terrain in
`customcampaign.cpp` puts the source key at 0x56c3, ahead of 0x05d1
and 0x05c1. Reading sound before terrain in the briefing and selection
windows, and campaign before game in the selection window, also keeps
their function bytes. The four objects then preserve the bodies and
satisfy all seven relative order checks. This gives no independent
evidence for a new resize operation or for those particular includes.

There is a further restriction on a header body that uses a working
copy of a pool. Outer vector assignment already references inner
assignment at +0x50 and +0xee. VC6's `VECTOR` defines assignment just
after the destructor. Referencing both in the first round brings
assignment forward too, contradicting its position at 0x45ff30.

**Isolated diagnostic link at 7362cede9.** Substituting just these four
objects with `homm3 link --objs-dir` and the existing fold table removed
6,656 differing bytes in `.text` and one in `.data` (0x65e28c, the
initializer at 0x460830). No matching byte changed. The raw comparison
with GOG went from 7,131 to 474 differences. With the reviewed
[post-link edits](../../config/retail/post-link-edits.tsv) accounted
for, there were no shifted ranges. All 13 differing bytes were low
address bytes in `.text`, each in a reference to the briefing unit's
`.bss`. The table lists the addresses of the fields in the executable.

| Target | Address fields |
| --- | --- |
| Seven terrain masks | 0x457610, 0x457746, 0x4577a6, 0x457806, 0x457866, 0x457926, 0x457986 |
| `playerSlot` | 0x45803f, 0x458095 |
| `flashTime` | 0x45b242, 0x45b254, 0x45b267, 0x45b284 |

The paired comparison reports 11 because the map supplies an anchor
for `playerSlot`, so both accesses already refer to the correct symbol.
The same-offset comparison includes all 13. The ordinary build retains
the original pool operations and the seven order differences.

#### Which campaign pool lookups came from the header

The Dreamcast `game::Save` has a local `tempHeroPool` at SP + 0x58.
Its construction, first push and destruction are at game.cpp lines
3356, 3374 and 3439. In the RoE-based HD Android game the four direct calls
to the hero vector's insertion overflow helper (0x150d1c) all pass the
same local at SP + 0x58 inside `game::Save`. Neither supplies evidence
for an extra temporary in the shared Windows campaign header.

SoD 3.1 distinguishes two operations that look alike in optimized Mac
code. The campaign methods index their own vectors. Only outside users
call the pool accessors. Both passes of `DoPreLoadCustomization` take
the const subscripts, including on the outer vector at 0x4f00c4 and
0x4f0130. The mutable hero accessor at 0x4f1920 follows its first user,
placement. Artifact transfer calls that accessor and the const artifact
accessor at 0x4f1bd0. The latter passes the copy source by reference.

The icon lookup calls the const score accessor at 0x4eee49 and the const
hero pool accessor at 0x4eee5b. Their bodies are emitted in the opposite
order, pool at 0x4eeea0 then score at 0x4eeed0. Defining both in that
order in the class reproduces the sequence. The global campaign lookup
at 0x4ef252 calls the mutable score accessor at 0x4a5e40. This rules out
the earlier shared `getCrossoverSlot` taking a const reference.

| SoD 3.1 body | Address | Bytes equal at `/Od /ZI` after masking relocation fields |
| --- | --- | ---: |
| `getFirstCrossoverHero` | 0x4eee20 | 102 / 102 |
| `getCrossoverPoolIndex` | 0x4ef220 | 67 / 67 |
| `DoPreLoadCustomization` | 0x4f0090 | 233 / 233 |
| `findCrossoverHero` | 0x4f1020 | 136 / 136 |

**Provisional include order.** Dreamcast's recorded headers in
`sacrifice_window` begin with terrain, widget and slider. Including
terrain and game before the window's header gives that order and
preserves `create_artifact_widgets` after removing the conjectured
method. Terrain alone before the window leaves it at 99.59%. The records
do not establish the precise position of `game.h`.

Of the 6,686 decorated release bodies across the 65 readers, only the
discarded 96-byte `getFirstCrossoverHero` changes. Its size and relocation count stay
the same. All 8,876 stock sort keys keep their positions and all three
links (stock, project comparator and exact diagnostic) keep their hashes.
The early instantiation of the inner hero vector remains open.

### Exact diagnostic link and stock VC6 control

**Diagnostic, game objects at cfcd16dd9.** The seven code moves below
come from the [hero pool order](#campaign-hero-pools-across-releases).
The last three put the timer and the two unread cells into the gaps
between the observed references. With the [existing fold table](../../config/retail/icf-survivors.tsv)
these moves reproduce every byte of the comparison image. This is a
sufficiency result. The ordinary build has no layout probe. The [later reconstruction](#complete-link-result-2026-12-19)
reproduces the game with the stock sort and the ordinary inputs.
The [campaign predicate](#campaign-lookup-and-placeholder-predicate)
below changes the stock counts while preserving the exact probe.

| Input to LINK | ICF | Headers | .text | .rdata | .data | .rsrc | Total different bytes |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Compiled objects | Stock | 1 | 2,030,924 | 4,360 | 1,919 | 0 | 2,037,204 |
| All ten moves | Stock | 1 | 2,031,203 | 4,443 | 1,971 | 0 | 2,037,618 |
| Compiled objects | Stated | 0 | 6,669 | 0 | 1 | 0 | 6,670 |
| Early hero vector diagnostic | Stated | 0 | 13 | 0 | 0 | 0 | 13 |
| Seven code moves and timer | Stated | 0 | 6 | 0 | 0 | 0 | 6 |
| All ten moves | Stated | 0 | 0 | 0 | 0 | 0 | 0 |

Counts use the same file offsets against GOG with the reviewed
[post-link edits](../../config/retail/post-link-edits.tsv) reversed.
The last candidate has SHA-256
`be59a0885795071b482ed02400a699497781d9ee684865ccde193d4f1447fc27`.
It differs from [US Platinum](../todos/import-table-post-link-edits.md#european-collectors-edition-comparison-2026-09-30)
in just the three arithmetic operands and three audio setting bytes.
It differs from GOG in 461 bytes. The separate `--post-link` step
reproduces all 2,732,032 bytes of GOG, SHA-256
`057c9d88e7206f6669a4615de2c6e02ab6c4e2d570a9e2badf07fe0bd6247274`.

Save these rows in ignored `build/order.txt`. Each row inserts one
item immediately before or after a unique symbol prefix. They run in
order. Omit a row to remove that intervention.

```text
campaignwindow text ??1?$vector@Vhero@@ before ?_Construct@std@@YIXPAV?$vector@Vhero@@
campaignwindow text ??1hero@@ before ?_Construct@std@@YIXPAV?$vector@Vhero@@
campaignwindow text ??_Ghero@@ before ??4?$vector@Vhero@@
customcampaign text ?size@?$vector@Vhero@@ before ?clear@?$vector@PAUScenarioStruct@
customcampaign text ?_Tidy@?$bitset@$0JB@@ after ?_Ucopy@?$vector@Vhero@@
customcampaign text ?_Ufill@?$vector@Vhero@@ before ?_Xran@?$bitset@$0JB@@
singleselectionwindow text ??0?$vector@Vhero@@ before ??0?$_Tree@HU?$pair@$$CBHUtype_map_hero_info@
campaignbrief bss4 _?flashTime@ before _kRockMask
campaignbrief bss4 @0x28 after _kSnowMask
campaignbrief bss4 @0x2c after ?playerSlot@@
```

`text` permutes COMDAT section headers on a copy, renumbering COFF
symbols and associative section references. `bss4` assumes the ordinary
`.bss` consists of four-byte cells. This historical probe used the old
file-local name and 15 visible symbols. The last three lines are obsolete
with the [reconstructed members](#campaign-handler-statics-in-the-incremental-link). No instruction, relocation
record or initialized data changes. LINK assigns every address.

The commands below refer to that revision. On the current branch both
link paths use the original comparator, so the first two commands no
longer run the old marked comparison.

```sh
homm3 link --probe-layout build/order.txt -- /VERBOSE
homm3 link --probe-layout build/order.txt --post-link
homm3 link --stock-icf -- /VERBOSE
homm3 link --stock-icf --probe-layout build/order.txt -- /VERBOSE
homm3 verify icf-survivors --log build/exe/stock/HEROES3.candidate.link.log \
    --compare-table config/retail/icf-survivors.tsv
homm3 verify icf-survivors --log build/exe/probe-stock/HEROES3.candidate.link.log \
    --compare-table config/retail/icf-survivors.tsv \
    --reference-map build/exe/probe/HEROES3.candidate.map
```

The three link directories are `build/exe/probe`, `stock` and
`probe-stock`. Compare each log to the table by COFF identity. Stock
uses the pinned LINK 6.00.8447 byte for byte with zero marks, the same
MSVCRT, clock, libraries and `/OPT:REF`. Both stock logs and the marked
log give 485 modules, 8,892 array entries and 211 groups. The sort model
predicts every selection and the order of every replaced copy.

Both stock links select 74 of the 211 table members. Of the three
changes, the erase at 0x434680 moves from the map cell to the table's
AI player copy. The destructor at 0x4b9230 moves from `Sign` to
`type_map_hero_identity`. At 0x485340 the deleting destructor changes
from the building to the artifact bonus. The table names the spell
bonus. The executable permits more than one representative here.

The early hero vector diagnostic with the same briefing layout gives
the same visible order under the stated folds. Its stock sort input
differs from the seven code moves at 21 positions in `customcampaign`,
with the same members and keys. Stock changes the winners at 0x434c70,
0x4fca60 and 0x60cdb0, leaving 73 table selections. Even the choice
between two library stream functions depends on the campaign object.

#### Which fold choices matter

**Proven for the probe inputs.** Compare `probe-stock` with `probe`.
The maps give 7,052 distinct code addresses. All aliases in a fold
share one address, so the table's symbol locates the group in either
map. The other 6,841 bodies keep the same names, modules and relative
order. Of the 137 changes of representative, 120 cross at least one of
these fixed bodies. Each needs a different winner to restore that order.
Between fixed bodies, the longest subsequence still in order bounds the
number of groups that can stay. The one inversion is the erase at
0x4d0e10 ahead of the insertion at 0x4d0ba0. This gives a lower bound
of 121 winner changes. It assumes the same input sections and groups.

**Witness.** Keep stock's selections for the following 16 groups and
the table's selection for every other group except 0x54d120.

```text
0x41bed0 0x43cb10 0x485340 0x485370 0x485a30 0x48ebf0 0x496cd0 0x4cf730
0x4cfa40 0x534c80 0x54d330 0x56edf0 0x58f160 0x5c1460 0x60d4e1 0x614c50
```

In `rmg.obj` the point list's `_Buynode` is section 746. Choose the
528-byte `type_object*` insertion (757) for 0x54d120. It precedes the
592-byte `TRmgVector` insertion (763) that stock keeps at 0x54d330.
LINK then writes the exact candidate above with 17 choices different
from the table and exactly 121 different from stock. With the table's
zone pointer insertion (766) instead, just those two bodies trade
places, changing 4,597 bytes including their callers. The table's
original pair (766 and 769) also gives the exact image.

**Marks and choices count different things.** In a separate experiment
reproducing all 211 table identities, marking only the 137 stock
disagreements displaced another 23 choices. Adding every newly displaced
choice after each sort gave 160, 175, 178 and finally 179 marks. Dropping
each mark in ascending table address order whenever all choices held,
repeating to a fixed point, left 145 and then 141. The live link with
141 marks gave all 211 table members and both exact hashes. Of those
141, removing a single mark changes its own winner in 123 cases. The
other 18 affect only other groups via the unstable sort. The subset is
specific to these inputs and this removal order. Keep the full table
as evidence and re-evaluate stock choices after source changes.

#### Campaign lookup and placeholder predicate

**Reconstructed.** In SoD 3.1 the default constructor thunk for
`type_artifact` at 0x4f0ff0 precedes the pool search at 0x4f1020 and
`placeStartingHero` at 0x4f10d0. Mac gives the same order at 0x9513c,
0x9514c and 0x95254, with the artifact offer at 0x951b0. Moving the
search before the offer changes the release sort input at indices
2041 through 2043 (counting from zero). The sort model predicts no
change to the winners from this move alone.

Chinese SoD identifies two private comparison classes. Each class
spelling fits eight independent sort-template jumps. The call operators
take const references and have no trailing const. The respective jump
buckets are 6775 and 7036. The private `hero_power(const hero&)` fits
bucket 418 at 0x4ec530, inside 417 through 419. DC and Android have the
older pointer interface paired with a qsort callback. Recalibrating
without the nineteen rows leaves every proposed signature in range.

The two campaign sort predicates have different placements in SoD.
`f_compare_heroes` is an ordinary definition at 0x4ec5a0.
`f_compare_placeholders` at 0x4ff2d0 follows the placeholder
`_Unguarded_insert` at 0x4ff230 and precedes the hero insertion sort
at 0x4ff360. Defining the latter predicate in its class reproduces that
sequence under `/Od /ZI`. The release compile drops one 32-byte
unreferenced body with no relocations. All 374 other decorated
function bodies retain their bytes. The ordinary candidate remains
`67466db0e50737d47ab66001da0cbd42eef48f364f0454c09f97aaeddd54608f`.

**Measured after both changes.** There are 8,891 entries. Both stock
links change 20 choices. With compiled objects stock selects 77 of 211
table members and differs in 2,038,057 bytes from the comparison image.
With the ten moves stock selects 75 and differs in 2,029,681 bytes.
The exact probe and shipped hashes above still hold.

On these inputs 121 groups cross a fixed body. The same insert and
erase pair are reversed, so at least 122 choices have to change.
The following trial reaches that bound and the exact candidate hash.
Use the earlier `type_object*` insertion at 0x54d120 as above, stock
choices for these 14 groups, and the table for the rest.

```text
0x41bed0 0x43cb10 0x485340 0x485370 0x485a30 0x496cd0 0x534c80
0x54d330 0x557fc0 0x56edf0 0x58f160 0x5c1460 0x60d4e1 0x614c50
```

The native placement evidence supports the change even though the
minimum went up by one. The number of stock selections in common with
the table alone cannot rank source hypotheses.

#### Source order hidden by identical bodies

The four links above vary two independent inputs. The project comparator
holds the fold choices fixed while the layout probe moves sections in
copies of the objects. The exact diagnostic uses both. Stock LINK with
the probe alone measures the remaining effect of folding.

**Reconstructed.** A shared address can identify a method's bytes
without locating its definition. The source claims keep their original
Mac pairs. The fold table identifies the copy in the right position.

* SoD places the crossover pool lookup at 0x4eee20, `usesBitmapIcon` at
  0x4eef00 and `getCount` at 0x4eef20. Mac has the same sequence at
  0x93878, 0x938c4 and 0x938cc. Only the starting-hero copy of
  `usesBitmapIcon` lies between `canUseCrossoverPool` and the starting-hero
  count, where both vtables point in Complete (0x485a30).
* The empty `t_start_bonus::setTown` is at 0x4ec6d0 in SoD and 0x91f94
  in Mac, just before the spell bonus reader. The shared `ret 4` at
  0x485d80 follows `getStartingHeroId`. **Provisional.** Either of the
  starting-hero methods `apply` and `setTown` fits. SoD places them at
  0x4ef5a0 and 0x4ef5c0, Mac at 0x93e98 and 0x93e9c. The table uses
  `setTown`. The two earlier experiments used the crossover and base
  copies at 0x485a30 and 0x485d80 respectively.
* Dreamcast lines 36, 44 and 51 put the event record destructor
  between construction and load, as do SoD and Mac. LINK discards the
  base copy. The derived copies fold at 0x49abe0. The mine, town and
  hide-hero factories precede their type getters on all three platforms
  (Dreamcast lines 247/255, 331/339 and 638/646).
* SoD puts the experience quest reader between load and save
  (0x65db70, 0x65dbc0, 0x65dc00), as does Mac. Three quest vtables
  point at 0x56edf0 between the monster quest's load and save.

**Measured.** All 758 decorated bodies across these three objects keep
their bytes. With the comparator, both the ordinary and exact candidate
hashes above hold. Stock selects 82 of 211 table members on compiled
objects (2,025,768 differing bytes) and 78 with the ten moves (1,971,046).
On the latter inputs 122 groups cross fixed bodies and one more change
is required by the 0x4d0e10 / 0x4d0ba0 inversion. This lower bound of
123 is specific to these 8,891 entries.

#### Ordinary functions discarded after the sort

**Reconstructed.** These 24 ordinary definitions participate in the
sort even though the verbose link discards every one. Each position
comes from the unoptimized SoD build and a second source reference.

| Unit | SoD 3.1 | Other evidence |
| --- | --- | --- |
| game | 0x53e720, 0x53e7e0 | Dreamcast lines 2433 and 2448 put the garrison lookup and filename utility ahead of the string reader. |
| game | 0x53f070..0x53f290, 0x53fe60 | Mac puts the market and bank methods at 0xcf178..0xcf3e0 before the saved header constructor. The application of the header at 0xcffd8 follows its reader, before shipyard setup. Dreamcast lines 2698..2754 place the vector templates between the market and bank methods. |
| game | 0x556f50, 0x558be0 | Dreamcast lines 11445 and 11869 place the rumour dispatcher after the three setters and the last-human lookup after the multiplayer test. |
| mapcell | 0x5a3d80..0x5a3f50 | Mac writes then reads each list, seers first and quest guards second, at 0x11f5cc..0x11f834. |
| mapcell | 0x5aad40..0x5ab000, 0x5aecf0 | Mac places the seer, quest guard and three dwelling readers before dwelling resolution (0x1255f0..0x125b78). The placement loop at 0x128708 follows single-object placement. |
| multiplayerwindow | 0x5be630, 0x5c0990, 0x5c0d80, 0x5c0de0 | Dreamcast lines 872, 1344, 1449 and 1461 place the temporary file cleanup after the hot-seat key handler, session refresh after the window handler, and the session check and modem host after remote initialization. |
| hero, seerhut | 0x57b030, 0x664810 | Mac puts the skill test after the indexed lookup at 0x103018 and the reward type after the extra value at 0x16a4c4. |

**Measured from 8c601306a.** Reordering preserves the bytes of all
1,362 decorated functions in the five objects. The project candidate
and exact probe hashes hold. With compiled objects stock changes 24
winners, selects 83 table members and differs in 2,032,081 bytes.
With the ten moves stock changes 25 winners, selects 81 table members
and differs in 1,958,675 bytes.

**Minimum for these probe inputs.** 118 choices cross fixed bodies.
The same insertion and erase are reversed. To reproduce the exact hash
with 119 changes, retain the earlier `type_object*` insertion at
0x54d120 and take the stock choices below in place of the table's
copies. All other table rows stay. This trial uses the comparator
and gives 92 of 211 choices in common with stock.

```text
0x41bed0 0x43cb10 0x485340 0x485370 0x496cd0 0x54d330
0x557fc0 0x58f160 0x5c1460 0x60d4e1 0x614c50
```

#### Inline definitions and ordinary calls expanded by VC6

**Reconstructed.** In an unoptimized build an inline definition can
first appear behind its caller. An ordinary definition enters the
object in source order even when the optimized build expands every
call. See [VC6 emission order](../vc6/emission-order.md#function-order-ascending-offset-in-the-il-stream-2026-12-07).
The following six definitions have early Dreamcast source lines but
machine code at the end of their files. With `inline` the local
`/Od /ZI` compile reproduces the SoD placement after each first user.

| Unit | Dreamcast lines | First user in SoD | Helper in SoD |
| --- | --- | --- | --- |
| spellbookwindow | 82, 103 | Constructor, DisplayNewSchool | 0x6967b0, 0x697370 |
| swapmgr | 120, 130, 151 | SendHeroUpdate, Main, OnReceiveFromAlly | 0x6b4e30, 0x6b5e50, 0x6b7190 |
| university_window | 50 | skill_click | 0x717480 |

Eight event handlers have the opposite evidence. SoD emits them before
their only caller, `DispatchEvent` at 0x522b60, in the order of Dreamcast
lines 1266, 1287, 1305, 1330, 1707, 2140, 2324 and 4282. The border gate
at 0x519880 sits between the guard and tent as on Mac (0xabe24).
Ordinary definitions give that sequence at `/Od`. Release VC6 expands
all eight calls and LINK discards all eight bodies.

SoD also locates the following discarded definitions. In `advmgr` the
cell adjuster's constructor follows the army help formatter and precedes
the destructor, as on Mac (0xb018, 0xbf14, 0xbf28). The Windows stream
position saver is between `ResumeStream` and `StartMP3` in SoD. The Mac
function between them at 0x219378 only tests a field at +0x30.

| Unit | SoD 3.1 | Dreamcast lines |
| --- | --- | --- |
| advmgr | 0x42a6c0 | 3054 |
| binkmanager | 0x48f650 | 123 |
| border | 0x496c30 | 323 |
| cmbtmgr | 0x4b4990 | 1498 |
| combatwindow | 0x4cb4e0 | 633 |
| events | 0x5174b0 | 629 |
| philai | 0x5e7c00, 0x5e7f00, 0x5e8240 | 1529, 1610, 1699 |
| remote | 0x635af0, 0x6368b0 | 160, 697 |
| scenarioinfo | 0x6594c0 | 661 |
| soundmgr | 0x693f00 | No paired body |
| townmgr | 0x6da160, 0x6da1f0, 0x6db520, 0x6efad0, 0x6f01d0 | 2526, 2547, 2833, 6778, 6931 |
| university_window | 0x716ee0 | 327 |

**Measured from 1fff70c43.** Release VC6 omits six functions and the
35-byte exception handler associated with `CHeroUpdateMsg`. Adding the
eight event bodies gives 8,892 sort entries. All 1,377 decorated bodies
common to the two builds keep their bytes. Both project comparator
hashes still hold. On compiled objects, the last seven moves change
just one stock choice, from the player quest destructor to the table's
monster quest destructor at 0x56e990. This adds 17 differing bytes.
With the ten diagnostic moves stock keeps exactly the preceding choices.

| Input to LINK | ICF | Table choices | Headers | .text | .rdata | .data | .rsrc | Total different bytes |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Compiled objects | Stock | 85 | 0 | 1,947,944 | 4,944 | 2,012 | 0 | 1,954,900 |
| Ten moves | Stock | 81 | 0 | 1,953,979 | 4,969 | 2,051 | 0 | 1,960,999 |
| Compiled objects | Stated | 211 | 0 | 6,669 | 0 | 1 | 0 | 6,670 |
| Ten moves | Stated | 211 | 0 | 0 | 0 | 0 | 0 | 0 |

**Minimum for these probe inputs.** The map gives a lower bound of 115
changes from 114 crossings and the insertion/erase inversion. One more
change is necessary. Between sections 746 and 777 of `rmg.obj`, three
groups must appear in order at 0x54d120, 0x54d330 and 0x54d580. Stock
keeps section 775 for the first. The second can only use 763 or 769,
and the third can only use 774. Keeping 775 and restoring the latter
two table choices moves all three bodies and changes 4,683 bytes.
Restoring section 766 as well gives the exact candidate hash with
116 changed choices. This witness keeps the stock choices below and
uses the table everywhere else.

```text
0x404140 0x43cb10 0x46bf90 0x485340 0x485370 0x48ebf0 0x4cfa40
0x4d2ac0 0x5086d0 0x58f160 0x60d4e1 0x60ddfc 0x60ff20 0x614c50
```

#### Shared resource and generator definitions

Dreamcast places the three name overloads of `CSprite::AddFrame` before
the frame pointer overload (lines 187, 194, 200, 206). SoD 3.1 keeps
this order at 0x4d7ab0, 0x4d7af0, 0x4d7b60 and 0x4d7bb0. SoD and Mac
also support four ordinary `getSize` definitions. The sprite frame
method follows `SetPixelFormat`, before `Draw` on Mac (0x8b704)
and before the PCX importer in SoD (0x4da780). The font method
follows `DrawCursor` (0xc8f84, 0x5326a0)
and both palette methods immediately precede `AdjustHSV` (SoD
0x5e0a10, 0x5e1870). Only definition order changed. The 461 bodies in
these four units across the game and both editors keep their bytes.

The generator lacks Dreamcast line records. These ordinary definitions
have the same neighbours in independent builds.

| Definition | Position | SoD 3.1 | Mac | Map editor |
| --- | --- | --- | --- | --- |
| `computeAdjacentLines` | Between `pickRandom` and `computeLineShape` | 0x59ca50 | 0x2223a0 | 0x4587f7 |
| `TObjectType` setters | Terrain, recommended terrain, slot category, passable mask, trigger mask | 0x5c7b70..0x5c7c70 | 0x223e4c..0x223f44 | Trigger mask at 0x4906fb |
| `TRmgHalfEdge::flip` | After initialization and before the orientation and segment tests | 0x7258c0 | 0x25c204 | 0x4cc68e |
| `connect` | After `locate_edge` | 0x7261f0 | 0x25caec | 0x4ccb1f |
| `type_quest_gold_def::getValue` | After its constructor | 0x5fd2e0 | 0x232a48 | |
| `make_monster(int, type_3d_point)` | Before `placeBorderGuard` | 0x612220 | 0x243498 | 0x4a5e03 |
| `resetMovementCosts` | Between `countPrimaryTownZones` and `buildRoadCostMap` | 0x61c160 | 0x24bb68 | 0x4aae2f |
| `replaceObjectWithTreasure` | Between `removeObject` and the map request constructor | 0x6228b0 | 0x250ec8 | 0x4adef7 |

**Source evidence for inline methods.** A copy emitted after a caller
can identify the first use even when the definition stayed in one
place. Loki's `TCellRef` constructor calls `TCellConstRef` at 0x8366678.
SoD's `getCell` at 0x59cb50 calls 0x59d010, which calls 0x59d050 to
store the painter and copy the point. Both builds support the base
class. Loki supplies the names and qualifiers of the cell methods.
The river and road implementations keep the order of the five cell
operations seen in SoD (0x649a90..0x649bb0 and 0x64a590..0x64a6b0).

SoD identifies four black box reward methods and three seer hut
setters at 0x602610..0x602740, followed by the zone and generator
queries and the prison release at 0x602fa0..0x6034a0. Their names are
inferred. The map request's `make_map` at 0x622ab0 is the only
caller of the player and town setters at 0x622d00 and 0x622d30.

The calls at 0x6223e3 and 0x6223f9 in `removeObject` use the same zone
count getter and setter as `addObject`. This replaces the conjectured
decrement method. With the original position and property calls and
the signed footprint walk, all 731 bytes at SoD 0x6222b0 agree under
`/Od /ZI` after masking 32 direct call operands. The optimized game
body matches all 686 bytes at 0x54bc50.

**Provisional placement.** Six inline zone methods have callers only in
`rmg.cpp`. Grouping them with the zone implementation lets VC6 emit
each copy after its first caller as in SoD. The level position overloads
follow separate callers at 0x609d80 and 0x60a6d0, the count pair follows
`addObject` at 0x6114a0 and 0x6114d0, and the boundary and entrance
counts appear at 0x60d1d0 and 0x617a20. The editor keeps the last two
at 0x4a3244 and 0x4a8bfc. The game also emits four terrain initializers
before `tryAddObject` at 0x535970, six after it and the destructor at
0x5361a0. This supports the grouping without establishing a unique file.

**Open (2026-12-14).** The masks live in the `/YX` header (`rmg.h` reads
`terrain.h`), so they merge with the source's bodies by IL offset. The
object kept four masks ahead of `tryAddObject` up to 05d02db62; a bisect
over the Complete object puts the first change at 7f10bb0ba (seven, the
round-2 SoD shapes of the generator), and the current tree emits eight. The
link gate reports the four that move ahead (Swamp, Rough, Subterranean
and Lava, 4 x 96 bytes) as 384 unplaced bytes: no initializer was added.
The source bodies ahead of `tryAddObject` now carry more IL than
retail's, about four masks' worth; which of the native forms is not yet
the original one is unknown.

**Resolved in part (lane P16, 2026-12-14).** SoD's emission order gives
the place of every precompiled body of the generator, and with it the
header order: the geometry types ahead of `terrain.h`, the tile ahead of
`terrainplacement.h` ([header boundaries](header-boundaries.md#the-generators-precompiled-part)).
With that order and `abstractfile.h` and `map_io.h` ahead of `rmg.h` the
object emits four masks, `tryAddObject`, six, as retail does. The terrain
map's destructor and `getMapItem` still stand early (909 to 970 and 5,303
to 5,761 bytes); the two builds' headers differed between them.

**Measured (lane P15, 2026-12-14, at 59c57af3a).** The captured IL
([method](../vc6/runtime-link.md#the-back-end-merges-two-streams-by-offset))
puts the ten masks at precompiled offsets 80,008 to 81,700, 188 bytes
apart, and `tryAddObject` at 81,469 of the source's own stream, so eight
masks come first. Retail's four needs the source's offset there between
the fourth and fifth masks' (80,572 and 80,760): 709 to 897 bytes less
source ahead of `tryAddObject`, or that much more precompiled code ahead
of `terrain.h`. Two more retail orders in the object follow the same
arithmetic and fail now. `TTerrainPlacementOp::TAbstractMap`'s destructor
pair (precompiled 87,327 and 87,437) must follow the generator's deleting
destructor (source 88,349; retail 0x536170, 0x5361a0, 0x5361b0): 1,023 to
1,094 bytes. `getMapItem(TRmgMapPosition)` (precompiled 102,043) must
follow `decorateMapCell` (source 103,385) and the two map adapters' deleting
destructors must precede `decorateMap` (0x5378e0..0x537970): 1,343 to
1,801 bytes. The shortfall grows along the file, so no single move fixes
all three.

At 88a4b028b all three held. Since then the source ahead of
`tryAddObject` grew 947 bytes: 479 for `getRmgGuardValue`, now defined
with `getRmgDistance` at the top of the file as Mac emits both first
(0x22ce7c, 0x22cef0), and 468 in SoD-exact bodies (`floodConnectionCosts`
+207, `isPlacementBlocked` +75, `generate` of the spell scroll +70,
`markCoastalTiles` +62, and smaller ones). Up to the generator's deleting
destructor another 375 (`tryAddObject` +229, `updateBounds` +84,
`traceOutline` +55). The precompiled part grew 133 ahead of the masks (the
`min` and `max` wrappers of `includes.h`) and lost 606 between
`terrainplacement.h` and `getMapItem` (the SoD forms of `rmg.h`'s cell
accessors). Every body involved is exact in both builds, and the earlier
fit relied on placements recorded as inferred (the zone accessors after
`~TRmgZone`). The original therefore read more precompiled code ahead of
`terrain.h` and between it and `getMapItem`, or defined bodies elsewhere
than this source does; no native evidence yet says which.

SoD 3.1 gives no help with the split. Its ten masks (0x5fe4a0..0x5fe85f)
stand ahead of `canFitObject` (0x5fe860), behind `addGuard` and its two
point helpers, and its `TAbstractMap` destructor pair between
`objectsAllowEntrances` and `addObject` (0x5ff160, 0x5ff200). Our `/Od`
object would need 2,300 to 3,500 bytes more source IL relative to the
precompiled part there, the opposite direction, and the difference keeps
growing to about 4,500 at the `getMapItem` overloads (0x601330..0x601540).
The two builds' precompiled parts differed; VC6 RTM and SP3 write the same
IL for this source.

The line walker's emission order is now recovered. The header defines
the proxy operations and dimensions and the source defines `getCell`.
This places all 47 bodies including both proxy constructors in SoD.
See [the header evidence](header-boundaries.md#line-walker).
For `TObjectType`, local VC6 emits the three
inline scalar setters after the row reader. SoD keeps them later at
0x5ca4e0..0x5ca540. These source file choices remain provisional.

**Measured from 883945d52.** All 969 remaining game bodies and 1,276
editor bodies in the affected generator units retain their bytes.
Sixteen fewer game bodies enter the unstable VC6 fold sort, leaving
8,876 entries. The model predicts all 211 stock choices. Stock agrees
with 68 of the table entries, down from 85. The two updated symbol names
in the table still select the same bodies. Both project comparator
hashes hold.

| Input to LINK | ICF | Table choices | Headers | .text | .rdata | .data | .rsrc | Total different bytes |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Compiled objects | Stock | 68 | 1 | 2,058,347 | 5,070 | 1,888 | 0 | 2,065,306 |
| Ten moves | Stock | 74 | 1 | 2,032,420 | 4,951 | 1,858 | 0 | 2,039,230 |
| Compiled objects | Stated | 211 | 0 | 6,669 | 0 | 1 | 0 | 6,670 |
| Ten moves | Stated | 211 | 0 | 0 | 0 | 0 | 0 | 0 |

**Minimum for these probe inputs.** Across 6,841 fixed map anchors,
120 stock survivors cross a fixed body. Stock also puts 0x485370
before 0x485340. Changing 121 choices attains the bound and reproduces
the exact candidate hash. The witness retains the 74 agreeing choices
and these 16 other stock survivors, using the table elsewhere.

```text
0x404140 0x43cb10 0x46bf90 0x48dc80 0x48ebe0 0x48ebf0 0x496cd0 0x4cf730
0x4cfa40 0x4d0e10 0x557fc0 0x559140 0x5c1460 0x60d4e1 0x60ddfc 0x60ff20
```

#### A stock fold that changed outside the edited units

The useful constraint is on the **positions after sorting**. For a
group with a unique retail location, its copy at that location has
to precede every other live member of the group in the sorted array.
If several copies would land at the same place, any one can win.
The comparator sees only the sizes and relocation counts. The fold
test still checks the code and relocation targets. LINK uses the sort
to choose a survivor and lays it out at its own contribution position.

The two `GetRealWidth` bodies in `border.obj` have key (16, 0). Both
read the same field. Complete puts the shared body at 0x4504a0, in
`bitmapBorder`'s run. These are zero-based indices from replaying
both stock links on the compiled objects, before any diagnostic moves.
Each replay agrees with all 211 verbose fold groups, including the
order of the replaced members.

| Input | First pivot | Second pivot | `bitmapBorder` input → sorted | `bitmapBorder16` input → sorted |
| --- | --- | --- | --- | --- |
| 883945d52, 8,892 entries | 4446 (16, 0) | 4526 (18, 3) | 1153 → 229 | 1167 → 245 |
| eed909038, 8,876 entries | 4438 (16, 0) | 4518 (160, 5) | 1153 → 334 | 1167 → 326 |

The first 1,793 keys are identical. Both first pivots are
`TPalette16::getSize`. The next partition starts at index 160 in
both runs, but it picks a different middle entry in `philai.obj`.
The winner reverses without a change to either width method. The
second run has 2,290 distinct keys and 390 sections with key (16, 0).
Only two of those 390 belong to this particular fold.

An input hypothesis can therefore be checked against a specific
source declaration, its compiler output and the order of its neighbours.
The minimum intervention count describes the given objects with the
diagnostic moves applied. Its change between two builds cannot measure
how many source facts remain to be recovered.

[Solving the input array offline](icf-array.md) derives the possible
survivors from the map, bounds the necessary input moves and checks
which first partitions can produce the small library folds. It also
compares the order from Dreamcast, SoD, Mac and Loki.

### The campaign's four-byte vector fill

The temporary at the end of `initializeCrossoverHero` (0x486590) holds a
by-value argument. SoD 3.1 passes the hero ID at 0x4f0bee with the
campaign as receiver. At 0x4f0fc0 the callee takes the address of that
parameter and calls `push_back` on the vector at +0x6c. Mac 0x9510c also
copies the ID before calling 0x9c91c. Passing the field directly to
`vector<THeroID>::push_back` loses that copy. The former `vector<int>`
produced the same temporary through a conversion.

The element type also survives in the Windows template calls. SoD's
resize at 0x4f7600 uses the map header hero ID vector's `size` at
0x4a7980. Its `_Ufill` at 0x4fb9b0 calls the same element constructor
at 0x4a8960. It follows the nested vector fills and precedes the hero
fill at 0x4fba10. Restoring the method and element type puts that
specialization in `customcampaign.obj` between the fills at 0x48d910
and 0x48d970. The integer and pointer specializations share its body
at 0x48d940.

### Hero records in the game map header

The slot's hero list and the map's custom heroes are different records.
The first stores a hero ID and name. The second stores a portrait, name
and eight-player mask, with the hero ID supplied by the map key. In
SoD 3.1 the list's resize, subscript and clear at 0x559770..0x559840
precede the eight-bit constructor at 0x559880. The same order repeats
in the next round at 0x55bd90..0x55c1f0. The editor's `TGameMapHeader`
nests its custom hero record just after the player slot. That scope is
an inference for the game. Defining the constructor in the record puts
it right after `NewSMapHeader::Read` at 0x4c4cc0 and before the pair
destructor at 0x4c4df0. The old out-of-line definition reversed them.
The scope changes the decorated name of the existing map destructor
survivor at 0x45b140. Its address, owner and fold group stay the same.

The separate 156-bit availability mask is read through the mutable
subscript. SoD calls 0x559bc0 at 0x54ac08 and converts the returned
reference to bool at 0x54ac0f. The conversion calls `test` at 0x559c98.
Calling `test` directly scheduled the range check too early. In the
game source the campaign pools are visible before the map records.
The header needs `advmgr.h` for the two `GlobalInfoFlags` accessors
on `game`. Reading it ahead of the map and campaign records changed
the two loads of `this` in the briefing constructor.

### Map cell and town masks

SoD 3.1 calls the const subscript of the 48-bit mask (0x57ff10) at
0x5ae3f5, 0x5ae52e, 0x5ae65d and 0x5aeba5. Dreamcast also records the
object and its type as const references in `calc_cell_extra`. Reading
the masks this way lets the subscript request `test` in the next round
of template instantiation, at 0x5067e0 behind `set`.

The object type vector in game.obj and the 48-bit mask in hero.obj
both precede the town's 70-bit spell mask. The map cells need the
resource type and the army records. Reading the whole town declaration
for the enum reversed both pairs. The placement of `EGameResource`
beside the resource count used for creature costs is inferred.
The campaign's building table and the hero class town weights still
read the town header. In herodefs.obj that keeps the three local
initialization guards numbered 27, 29 and 31.

Dreamcast attributes code to terrain.h first in both hero and command.
The hero's artifact mask precedes the widget vector at 0x4e64c0.
In command the tree, hero, combat manager and network headers follow
the terrain masks in that order. This also restores the two local
loads at offsets 0x293 and 0x2be of `GetCommand`.

### The SoD 3.1 /Od set as the hidden array (lane OL4, 2026-12-12)

The unoptimized Chinese SoD 3.1 link keeps every COMDAT its objects
emitted ([od-structure](od-structure.md)), so it shows the membership
retail's unreferenced entries hide. Compared object by object with our
`/Od /ZI` objects (`homm3 odbuild ours`, `structure`):

- **Inline first emitters agree.** Of the 1,962 inline COMDATs of the
  game objects in our ICF array, every one the pairing places lies in the
  /Od object our /Od build first emits it from, except twin-paired `std`
  bodies and `GetAbortPopupMsg` (above); the 302 unpaired are compiler
  deleting destructors and anonymous-namespace names.
- **Dead code is restored.** 829 of the array's unreferenced ordinary
  functions have their /Od body; the /Od functions nothing of ours took
  and nothing calls are static-initializer pieces and a handful of others.
- **What differs is invisible to retail:** 165 unreferenced functions of
  the array lie elsewhere in their /Od object (`structure.tsv`'s
  `order-fix` rows that the array holds; rmg 22, singleselectionwindow 22,
  game 9, mapcell 9, ...), 232 unreferenced functions score below 100 at
  /Od (their `/O2` size and relocation count, LINK's key, are unchecked by
  anything), 78 have no /Od pair, and the rmg family is Complete's rework.
- **Tested:** the /Od order put into the model's array (158 moves) meets
  67 of the 200 stated survivors, the tree's array 73, half the moves at
  random 60 to 83, one random deletion 61 to 85: chance level, as one entry
  more or less already reshuffles half the survivors.

So the /Od set explains membership but not the array: retail's sort needs
every entry's key and place, and several hundred entries have neither a
retail byte nor an exact /Od body. No row of the table can go on its own
(each survivor is a function of the whole array); the table stays until
the whole array is retail's. Survivor rows change only where a source fact
changes the partition, as the applied `GetAbortPopupMsg` did not (its
group's two retail bodies come from the bonuses' `getIconIndex`, still
in-class).


### The image-name registry and terrain masks

SoD 3.1 emits `TUniqueSet<string>::numItems` at 0x5c9360 next to its
map constructor. It emits `add` and `get` together at 0x5ce440 and
0x5ce560 after the in-class rounds. Their definitions outside the
class in `UniqueSet.h` keep the registry's tree teardown early and
delay the insertion and lookup members. In Complete, the map's
`insert` at 0x517b70 follows the image-info construction helper.
The tree's `insert` at 0x51af50 follows the stream facets. Their
exception handlers and tables move with them.

The terrain slot predicate (SoD 0x5c67ff, 0x5c6811) and the generator's
prototype selection (0x61a0ae, 0x61a0b5) call the same recommended-mask
getter and const subscript. The subscript at 0x5af7c0 calls `test`.
The const query in the header also needs that extra level. Calling
`test` directly there makes VC6 emit it a round early, even in the
registry object where the query itself is unused. The retained
`bitset<10>::test` belongs at 0x5166e0 after the stream buffer
constructor.

### Palette slots in ObjectType.cpp

The initializers at 0x514280..0x5145e0 and the pointers at 0x640288
identify the same fifteen objects in slot order. Loki preserves
`apObjectSlotTraits` and the plural `eSlotHeroes`. Applying the terrain
rules' naming pattern to the enumeration gives `kSlotDirtTraits` through
`kSlotTreasuresTraits`. The identifiers are inferred as a family.

The VC6 [namespace walk](../vc6/data-layout.md) then predicts the
permutation below in both images, starting at 0x69cac8 in the game and
0x5a22e8 in the map editor. No name needs an individual exception.

| Members in address order | Namespace buckets |
| --- | --- |
| Rough, Lava, Subterranean, AllTerrain, Heroes | 12, 23, 24, 28, 31 |
| Monsters, Snow, Treasures, Artifacts, Grass | 42, 87, 89, 124, 171 |
| Towns, Water, Swamp, Dirt, Sand | 225, 231, 235, 244, 251 |

**Reconstructed.** In the game the whole namespace comes between the
dirt and snow masks, the registry guard between swamp and subterranean,
and the registry itself after sand. The
[compile second](../vc6/anonymous-namespace-names.md#objecttype-in-the-game)
inferred from the palette and registry is 01:27:51 UTC on September 1,
2000 for `Game\ObjectType.cpp`. The two entries for folded methods keep
their selections and follow the resulting change in decorated names.

**Provisional.** `getImageName` returns the empty string by const
reference and never modifies it. The editor uses function-local
`static const string` values such as `kSectionStart` and `kSectionEnd`
in GameMap.cpp. With that convention, `kEmptyName` has bucket 408,
between snow (262) and the editor's registry (415). The previous
`emptyImageName` had 417 and reversed the two objects in the editor.
The same declaration puts the string at 0x69cb48 in the game and
0x5a22a8 in the editor, whose compile second is independently known.
The bytes constrain the name without uniquely determining it.

### The map string reader and the adventure window

The shared reader at 0x485d90 takes a length, resizes a string and
copies into its mutable iterator. SoD 3.1 emits it at 0x4ef6b0 directly
after the first caller, the campaign subtitles reader. An inline body
belongs with the other map input routines used by the hero, quest,
campaign and map readers. The header name `map_io.h` is inferred.

The adventure window uses the hero type but never reads a map string.
With the reader in `hero.h`, VC6 sees the mutable iterator there too
and emits Dinkumware's `_Split` right after `_Grow`. With only the
map readers seeing it, the window emits `max_size` at 0x404bc0,
`_Copy` at 0x404bd0 and `_Split` at 0x404ce0. The reader itself and
the calls through it keep their original code.

SoD 3.1 also distinguishes the two views of the campaign. The crossover
icon lookup calls 0x4eeed0 and 0x4eeea0 for the score and the hero pool,
then indexes the pool at 0x4f78b0. All three use the const subscripts.
Placement calls 0x4f1920 for the mutable pool and uses 0x4f78f0 for
its heroes. The two overloads of each accessor keep those distinctions.
As in the Dreamcast line tables, `terrain.h` precedes the map and hero
declarations in the game and event units. The hero unit uses the text
resource interface directly and has no calls to the executive.

### Fold groups after recovering the shared methods

The verbose game link at 75a268e8a has 211 groups. The table still uses
the [ICF comparator](#fold-survivors-as-a-link-step-lane-ol3-2026-12-12).
This records which identical copy survived. It does not reconstruct the
unreferenced input to stock LINK's sort.

The four bodies at 0x48db70, 0x4e64f0, 0x5324b0 and 0x58fe80 now have
one definition each. In particular `SCampaign` no longer requires a
second copy constructor for `vector<int>` beside the hero ID one.
Two pairs of former groups merged. The remaining bodies are
the [shared `ret 4`](#source-order-hidden-by-identical-bodies) at
0x485d80 after `getStartingHeroId`, and
`inputManager::Main` at 0x4ec560 between `Close` and `Flush`.

The following rows use the retail references to each group and the
distinct contributions on either side. The earlier guesses for 0x47a670
and 0x48d940 assigned them to the resource manager and event records.
The spell set and the [campaign vector](#the-campaigns-four-byte-vector-fill)
identify the two owners.

| Retail body | Evidence for the copy |
| --- | --- |
| 0x45b140, 0x45bad0 | The map destructor lies between the briefing destructor and `DoModal`. The region getter lies between the loss condition constructor and `get_campaign_name`. |
| 0x473600 | The combat window's string pointer insertion follows `_Freeze` and precedes its final initializer. See [the four insertions](#four-copies-of-the-528-byte-vector-insertion). |
| 0x47a670 | The spell set's `begin` closes the command object after `HandleCombatPlayerDrop`. |
| 0x48d940 | The campaign's hero ID fill lies between the nested vector and hero fills. |
| 0x49a680, 0x49a9b0, 0x49acf0, 0x49af30, 0x49b180 | Each event type getter follows its record's factory and precedes its load or replay method. The quest vtables point to those same bodies. |
| 0x510850, 0x510870, 0x510890 | The edit focus methods lie between `CMPEdit::OnKeyPress` and the input dialog destructor. |
| 0x557900, 0x5ff8d0 | The message handler getter precedes its setter. The hero window getter lies between `WindowHandler` and `SetHelpText`. |
| 0x55eda0, 0x55f460 | The river destructor precedes `getTilesetTraits`. The road placement destructor follows its deleting wrapper. |
| 0x575a10 | All three vtables point between the bonus dialog's `CreateWin` and `CBitmapWidget::Draw`. The sprite widget's draw method precedes both. |

No new row depends on a nearest-module estimate. The library exception
at 0x61ce27 still needs its separate evidence because the verbose name
is `".text"`.

### Three shared vector operations in the generator

The calls establish the order independently of template names. For
example, `mark_multiheaded_enemy` calls 0x54cdb0 at 0x41fea8,
`TAdventureMapWindow` calls 0x54d120 at 0x401634, and
`HandleGiftRequestMsg` calls 0x54d330 at 0x406b48. The paired code
contains 23, 1,752 and 54 direct transfers to those groups respectively.

* The 64-byte erase at 0x54cdb0 follows the point erase (0x54cd70)
  and precedes byte insertion (0x54cdf0). The properties reference
  erase precedes both. The zone and treasure definition pointer erases
  are in the interval.
* The two insertions follow the point list's `_Buynode` (0x54d0f0)
  and precede the map position fill (0x54d580). The 528-byte group
  comes before the 592-byte group. With the template zone pointer
  representative already recorded for the former, only the point
  insertion follows it. The vector insertion precedes it.

These are constraints on equivalent groups. The image does not identify
the original specialization within a group. For the two changed rows
the first eligible members in the VC6 sort without survivor marks are
the zone pointer erase and the point insertion (rmg.obj sections 718
and 769 at 3358167b4). All three groups and their four neighbours now
have the same addresses in the two images.

### The move predicate and two folded bodies

Dreamcast places `func_moves_before::operator()` just before
`get_move_order` in the source, but at the end of ai.obj in the code.
SoD 3.1 emits it at 0x450f00 among the sort helpers. Defining it in the
class lets VC6 emit it between `_Sort_0` and `_Sort`, as at 0x4235c0.
The 82 function bodies in the object are unchanged.

The order within two objects distinguishes copies previously identified
only by module in the [fold table](#fold-survivors-as-a-link-step-lane-ol3-2026-12-12).

- In ai.obj the two `size` bodies straddle `vector<army*>::insert`
  (one element). The long vector's copy precedes it. Retail places
  0x423110 between that insertion at 0x422f50 and the count overload at
  0x423130, where VC6 emits the army vector's copy.
- In adventuremapwindow.obj the two `_Doraise` implementations at
  0x404640 and 0x4046e0 have distinct copy constructor targets. Between
  them VC6 emits the ordinary logic_error destructor, its deleting
  wrapper, then the ordinary out_of_range destructor. Retail has the
  wrapper at 0x404660 followed by the shared destructor at 0x404690.
  The empty derived destructor in VC6's `<stdexcept>` leaves the same
  logic_error vtable store as the base destructor.

## Count-sensitive functions

Functions whose current score moved although their own tokens did not: a
header gained or lost a declaration or a body and the count reached them
([C15](../vc6/behavior-catalog.md), [handle period](../vc6/handle-period.md)).
Kept together for the final verification; a current-score dip of this kind
does not hold back a change that retail proves.
The offset windows of every row still sensitive, measured 2026-12-05, are in
[handle offsets](../vc6/handle-offsets.md).

| function | image | before | after | moved by |
| --- | --- | --- | --- | --- |
| `advManager::DoCombat` (0x4ad470) | game | 100 | 99.62 | the duplicate `extern` removals of `cmbtmgr.h` (2026-12-02); 1,335 bytes of link-diff's code-exact |
| `CEnterNameEdit::OnKillFocus` (0x57cee0) | game | 100 | 99.87 | 51df9ebc5, `rmg.h`: `TRmgMapItem`'s destructor and three constructors written out; two locals swap stack slots, 4 bytes of code-exact |
| `CEnterNameEdit::OnKillFocus` (0x57cee0) | game | 99.87 | 100 | match/g2, `rmg.h`: the `TRmgMapPosition` constructor and `type_object::getPlacedGroupPosition` made header inlines (with bb6dce42d's position operators) |
| `CEnterNameEdit::OnKeyPress` (0x57cdc0) | game | 100 | 99.89 | measured on match/g2, `rmg.h`: `getPlacedGroupPosition` and bb6dce42d's position operators as header inlines, together (either alone leaves it exact); back to 100 once the `TRmgMapPosition` constructor is inline too, the committed state |
| `CEnterNameEdit::OnKillFocus` (0x57cee0) | game | 100 | 99.87 | layout/libraries, `smackmgr.h`: the sound archive record and its nine `extern` declarations moved to `resourcemanager_archive.h` (ResourceManager owns them; `resourcemanager.cpp` no longer reads a game header). The one section of the three images whose bytes moved: every other object of the 74 game sources that read `smackmgr.h` is unchanged, and so are both editors' `resourcemanager` objects |
| `TScenarioPropsSheet::TScenarioPropsSheet` (0x42d940) | h3ccmped | 99.98 | 100 | layout/libraries, `csprite.h`: `enum hero_seqid` moved in from `herotraits.h` (a Libraries source spells its members). Two adjacent loads at +0x126 swap into retail's order (`8b 44 24 50 8a 54 24 18`). The same edit reorders the EH funclet sections of the map editor's `GUIGameObject` object (the same 2,113 sections, 469 of 469 functions still exact); every other object of the three images is unchanged |
| `game::TransmitSaveGame` (0x4cafd0) | game | 100 | 99.98 | match/game2, `winmgr.h`: the full-screen `UpdateScreen()` forwarding overload became the rectangle function's default arguments (one member fewer); the function calls neither and two loads ahead of a `PollSound` call swap. It read 99.98 in the ledger before 5bca504bb as well |

| `oldmain` (0x4ee3e0, not exact) | game | 89.13 | 89.05 | the slot-traits destructor's body in `objecttype.h` (2026-12-03) |
| `game::TransmitSaveGame` (0x004cafd0, not exact) | game | 99.98 | 100 | the same change, in the other direction |
| `executive::CallManager` (0x4b0c70) | game | 100 | 99.96 | lane D2's removal of 89 alignment pads (one declaration handle each; [handle period](../vc6/handle-period.md)), 2026-12-04; exec reaches only `advmgr.h`, `border.h`, `mapcell.h`, `winmgr.h`'s eleven and every subset tried moves it |
| `hero::GiveArtifact` (0x4e3070) | game | 100 | 99.91 | the same pad removals |
| `initialize_game_data` (0x4eb730) | game | 100 | 97.04 | the same pad removals: `armygrp.h`'s `m_paddingAfterHordeGrowth` alone (-1 handle before `town.h:496`; handle-period.md §5) |
| `game::TransmitSaveGame` (0x004cafd0, not exact) | game | 99.98 | 100 | the same pad removals |
| `hero::GiveArtifact` (0x4e3070) | game | 99.91 | 100 | the seven `m_tailPadding` members and `TWallTraits`' pad removed after them |
| `TGameMap::_TImpl::_placeTypedObject` (10 instantiations), `basic_istream::get`, `getline` | h3maped | 100 | 99.92-99.95 | the same pad removals: `artifact.h` or `herotraits.h` alone moves them |
| `makeArtifactComponentMask`, `makeArtifactSlotMask` (artifact) | h3maped | 100 | 99.85-99.89 | the same pad removals (`artifact.h`) |
| `TMapView::OnEditFindNext`, `OnEditFindPrev` (not exact) | h3maped | 99.97 | 99.93 | the same pad removals (`artifact.h`) |
| `game::TransmitSaveGame` (0x004cafd0, not exact) | game | 99.98 | 100 | lane RF's enum merges (2026-12-04): `advmgr.h`'s `EHelpWidgetIDs`, `systemoptionswindow.h`'s and `newgame.h`'s command copies removed |
| `oldmain` (0x4ee3e0, not exact) | game | 89.05 | 89.05 | the same merges: bytes move, score unchanged |
| `initialize_game_data` (0x4eb730) | game | 97.04 | 100 | lane RF: `armygrp.h`'s new `kNumRoECreatureTypes` enumerator (2026-12-04) |
| `game::TransmitSaveGame` (0x004cafd0, not exact) | game | 100 | 99.98 | the same enumerator |
| `oldmain` (0x4ee3e0, not exact) | game | 89.05 | 89.05 | the same enumerator: bytes move, score unchanged |
| `army::do_attack(army*, int)` (0x441610) | game | 99.96 | 100 | lane RF: `soundmgr.h`'s Miles status copies removed and `text.h`'s two includes (one or both) |
| `army::do_attack(army*, int)` (0x441610) | game | 100 | 99.96 | lane RF: `dxplay.h`'s send-error aliases removed (2026-12-04) |
| `vector<THeroID>::capacity` (0x423e40) | h3ccmped | 100 | 0 (not emitted) | lane E2, bb99815b4 (2026-12-04): campaign `readBitset` at its 86 tuples; the map header reader (0x422b70) now expands `capacity` in `reserve`, where retail keeps the call. Returns when that reader's root fits (its comment has the replay window) |
| `oldmain` (0x4ee3e0, not exact) | game | 89.05 | 89.05 | the same removal: bytes move, score unchanged |
| `oldmain` (0x4ee3e0, not exact) | game | 89.05 | 89.13 | lane DA (2026-12-04), `winmgr.h`: Dreamcast's `UpdateScreen(const SLimitData&)` overload restored in the class (one member more); `oldmain` calls neither form. The only one of 3,279 functions in the 84 includers that moves |
| `type_random_map_generator::writeMapHeader` (0x549cb0, not exact) | game | 99.99 | 100 | measured by lane RM2 (2026-12-04), not committed: any two unreferenced `static inline` helpers ahead of it in `rmg.cpp`; `compile-m` gives 100 for 58 of its 158 states (declaration offsets), 99.99 for the tree's |
| `type_random_map_generator::repairWaterZoneBorders` (0x53fcb0, not exact) | game | 99.95 | 99.99 | not reachable by a count: `compile-m` gives retail's bytes for phase 0 at every declaration offset and 99.95 for phase 1 at every offset ([phase flag](../vc6/phase-flag.md), the `AI_enter_town` case); the remaining 0.01 is the folded `insert` twin's name |
| `CEnterNameEdit::OnKillFocus` (0x57cee0) | game | 100 | 99.87 | lane RM3 (2026-12-04), `rmg.h`: `TRmgMapPosition::getPoint` and `TRmgZone::addEntrance` (two members more), which make `createMonolithConnection` exact in both images; the same two-slot swap as 51df9ebc5's row. The only one of the game's nine `rmg.h` readers' functions that loses; the map editor's six show none |
| `TMapDoc::TMapDoc()` (0x45efe4) | h3maped | 100 | 96.29 | 25b471bf8 (2026-12-03), `editor/GameMap.h` reads `artifact_type.h` and drops its own artifact counts (bisected: a4644cb41 100). 100 again with +3..7, 12 or 15 handles behind the precompiled header ([handle offsets](../vc6/handle-offsets.md)) |
| `type_random_map_generator::writeMapHeader` (0x549cb0, not exact) | game | 99.99 | 100 | the same two members: one of the 58 exact declaration offsets `compile-m` listed for it |
| `type_random_map_generator::writeMapHeader` (0x549cb0, not exact) | game | 100 | 99.99 | lane RM3 (2026-12-04), `rmg.h`: `getRmgSquaredDistance` written as one expression (its two difference locals gone), which makes the map editor's `TRmgHalfEdge::isPointOnSegment` exact; back to the offset it had before the two members |
| `CEnterNameEdit::OnKeyPress` (0x57cdc0) | game | 100 | 99.89 | lane RM4 (2026-12-04), `rmg.h`: the by-value inline `getRmgPerpendicular` (one free function more) with `TRmgVector::operator*` as one expression (its result local gone), which make the map editor's `computeRmgCircumcenter` exact; the dip 505's row measured for another pair of header inlines. `OnKillFocus` stays at 99.87 and `writeMapHeader` at 99.99; the only function of the ten game units reading `rmg.h` that loses; the map editor's seven show none |
| `type_random_map_generator::writeMapHeader` (0x549cb0, not exact) | game | 99.99 | 100 | lane RM5 (2026-12-05), `rmg.h`: `TRmgZone::incrementObjectCount` (one member more), which `addObject` calls for the zone's count; `OnKillFocus` and `OnKeyPress` stay; no other function of the ten game and seven map-editor `rmg.h` readers moves |
| `type_random_map_generator::writeMapHeader` (0x549cb0, not exact) | game | 100 | 99.99 | lane RM5 (2026-12-05), `rmg.cpp`: `fillTreasureGroup` with one object pointer for both phases and its anchor declared up front (two locals fewer, one moved); h3maped stays 99.99 |
| `army::do_attack(army*, int)` (0x441610) | game | 99.98 | 99.94 | lane EL, 33c72cd05 (2026-12-05), `campaignbrief.h`: `TCampaignBrief::ECompleteDifficultyId` (nine enumerators, read by 65 game units); `campaignbrief` itself compiles identically |
| `hero::GiveArtifact` (0x4e3070) | game | 99.94 | 99.85 | the same enumerators |
| `type_sacrifice_window::create_artifact_widgets` | game | 99.59 | 100 | the same enumerators |
| `CEnterNameEdit::OnKillFocus` (0x57cee0) | game | 99.87 | 100 | the same enumerators (`OnKeyPress`, `OnEnter` change bytes too); `TAdventureMapWindow::ProcessHover` stays at 99.97 |
| `army::do_attack`, `hero::GiveArtifact`, `oldmain`, `TAdventureMapWindow::ProcessHover`, `CEnterNameEdit`'s handlers, `create_artifact_widgets` | game | - | - | lane EL (2026-12-05), `window.h`: Dreamcast's `heroWindow::TStatus` `NO_STATUS`/`CORRUPT` on the base before 33c72cd05: `NO_STATUS` alone moved the code of adventuremapwindow, singleselectionwindow and sacrifice_window, both also army, hero and kb. After 33c72cd05 the same two enumerators move no code in any of the 92 game, 2 map-editor and 1 campaign-editor readers (only switch-label numbers) |

The same change was expected to move `advManager::ReceiveHeroTownData`
(100 to 99.98 when a predecessor tried it); on this tree it stays exact.
The 75 game units that read `objecttype.h` or `forcefeedback.h` were built
and show no other row; the editors' readers of `objecttype.h` (117 and 8
units) have not been measured.

Lane RF's `armygrp.h` enumerator (`kNumRoECreatureTypes`) also reorders
sections inside otherwise identical editor objects (every section's bytes
and relocations equal, emission order changed: 45 of h3maped's 123
includers, 8 of h3ccmped's 23, e.g. `TMainFrame`'s RTTI rows). The
section-by-section identity gate does not see order; the editors' link
layout may.

Rows that print on every game build and belong to other work:
`town::initialize_spells`, `town::BuildBuilding`, `writeMapHeader` (98.03
to 98.05, comes and goes).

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

## Uninitialized data in the link

Recovered 2026-12-06 on LINK 6.00.8447 with scratch links (C and C++
objects, a library of three members, COMMON symbols of every size from 1
to 129 bytes) and replayed over the game's candidate link: `homm3 verify
bss-order --link` puts 269 of the 271 uninitialized contributions and
COMMON symbols where the rules below say. The two others sit behind a
contribution the map cannot place because it has no public symbol
(campaignmovie.obj's 9-byte `.bss` of two local statics; a 12-byte LIBCMT
one). The order inside each object is the front end's (see
[data layout](../vc6/data-layout.md), "Uninitialized data: the front end's
symbol tables").

- **Contributions.** `.bss` follows `.data` in the same output section.
  Every object's uninitialized sections are concatenated in link order, an
  object's own in its section-table order: its main `.bss` first, then the
  COMDAT `.bss` sections LINK selected from it (the statics of inline and
  template functions, a zero string literal `""`), each started on its
  section's alignment (`IMAGE_SCN_ALIGN_*`; 4, or 8 for a game object that
  holds an 8-aligned object). A COMDAT goes with the first object that
  brings it.
- **COMMON symbols** follow every contribution: C tentative definitions
  (zlib, the runtime) and VC6's template static data members and statics
  of inline functions that it emits as communal
  (`?_Stz@?$fpos@H@std@@0HA`, `?imageCache@?1??_getAImageInfo@...`,
  `??_B?1???id@...` guard bytes). Each takes its largest declaration's size
  and is aligned to that size rounded up to a power of two, at most 32
  (1, 2, 4, 8, 16, 32: a 3-byte one on 4, a 100-byte one on 32). They are
  allocated group by group: first the objects named on the command line,
  then each library in the order LINK first pulled a member of it; inside a
  group in reverse order of the symbol that first made each name COMMON (an
  object's own COMMON symbols are in its symbol table in the reverse of the
  front end's order, so one C object's come out in source walk order). A
  COMMON symbol /OPT:REF drops takes no room.
- Measured: objects a.c (`_fltused`, `p`, `x` referenced), b.c (`y`),
  c.c (`z`, `x[3]`) give `x`, `z`, `y`, `p`; with x.lib's members m, n, k
  pulled after a.obj and b.obj, `b1 b2 m2 a1 a2 _fltused | k1 k2 n1 n2 m1`.

What follows for the images: an object's `.bss` start moves only with the
sizes of the contributions before it, so retail's object boundaries come
from the walk order inside each object plus the sizes; and a symbol retail
holds inside another object's run was defined in that object.
`homm3 verify link-diff` counts `bss-misplaced`, the placed symbols whose
retail address is not their section's retail base plus their offset.

### Private town screen state

Dreamcast's 0x434-byte townmgr region contains public names for
`multiWin`, `castleOpen` and `blacksmithArtifactType`. Android exports
these three and `townCheat`, which Dreamcast initialized separately.
The six objects below have no Dreamcast public record. The Android
code addresses them directly relative to the program counter, while
the exported variables use the global offset table. Their Windows
references are confined to townmgr.cpp.

| Object | Complete | Dreamcast | Android 1.1.6 |
| --- | --- | --- | --- |
| Selected recruit | 0x6aa628 | 0x1efad8 | 0x38981c |
| Adventure map hiring flag | 0x6aaa48 | 0x1efef0 | 0x389a64 |
| Best creature armies | 0x6aa660 | 0x1efb10 | 0x389890 |
| Best army slot per player | 0x6aa634 | 0x1efae4 | 0x3897e4 |
| Best hero ID per player | 0x6aa9b8 | 0x1efe68 | 0x389824 |
| Building description buffer | 0x6aa820 | 0x1efcd0 | 0x389a6c |

Dreamcast `SetupThievesGuild` loads the slot array address at 0x180eca
and 0x180f88. The rollover and click handlers load it at 0x16e394 and
0x16e598, next to the corresponding armies at 0x16e39a and 0x16e5a0.
These are SH4 instruction offsets. The table gives data addresses.

File-static definitions preserve the six COFF offsets and recover the
shared `current_hero` receiver for the two artifact counts. The names
remain inferred. This evidence establishes neither the original private
spellings nor a meaning for the unreferenced words.

`townManager::SetupTown` (Complete 0x5c6870) is also the only reader of
four panorama tables. The eight Dreamcast factions match the corresponding
Complete rows. Android 1.1.6 `SetupTown` (0x217114) forms all four addresses
relative to the program counter. None appears in the dynamic symbol table.

| Table | Complete | Dreamcast | Android | Android PC-relative ADD |
| --- | --- | --- | --- | --- |
| Building draw order | 0x642eb4 | 0x1b4064 | 0x2796dc | 0x21728e, 0x21766a |
| Background prefix | 0x643040 | 0x1b41c4 | 0x2805b0 | 0x217294 |
| Building sprite names | 0x643064 | 0x1b41e4 | 0x27ffac | 0x2172a4 |
| Town music | 0x6436bc | 0x1b4788 | 0x28052c | 0x2174aa |

The `const` definitions in townmgr.cpp have internal linkage. Their names
describe their uses in the building loop, background load and music call.

### Recovering the town screen declarations from two Windows layouts

The town manager's initialization code identifies the eight guild armies
and the blacksmith table independently. Each army constructor loop uses a
56-byte stride. Its immediate successor writes one eight-byte record for
each town type. The older builds expose the sequence of definitions
because their terrain masks run from Rock to Dirt in memory, the order
produced by VC6 when it reads a precompiled header.

| Image | Army initializer | First army | First blacksmith record | Terrain mask order |
| --- | --- | --- | --- | --- |
| Chinese RoE 1.1 disc | 0x558d80 | 0x60d5f0 | 0x60d3f8 | Reverse |
| US AB 2.0 | 0x5b0c60 | 0x68e1f8 | 0x68dff8 | Reverse |
| Chinese AB 2.0 disc | 0x5b3530 | 0x68ef18 | 0x68f2b0 | By name |
| Chinese SoD 3.1 | 0x6d6290 | 0x83b5f8 | 0x83b990 | By name |
| Complete 4.0 | 0x5c2e00 | 0x6aa660 | 0x6aa9f8 | By name |

This is the recovered source order, reading the two reverse runs from
higher to lower addresses. A slash in the last column separates the
Android data address from an instruction that forms it relative to the
program counter. The four externally visible globals use exported symbols there.

| Object | Chinese RoE 1.1 | US AB 2.0 | Complete | Android 1.1.6 |
| --- | --- | --- | --- | --- |
| `multiWin` (unread) | 0x60d7f0 | 0x68e3f8 | 0x6aa630 | 0x389820 |
| `castleOpen` | 0x60d7ec | 0x68e3f4 | 0x6aa9d8 | 0x389a50 |
| Recruit window | 0x60d7e8 | 0x68e3f0 | 0x6aaa54 | 0x389804 / 0x208f3c |
| Tavern window | 0x60d7e4 | 0x68e3ec | 0x6aa9ec | 0x389a54 / 0x206e18 |
| Adventure map hiring flag | 0x60d7e0 | 0x68e3e8 | 0x6aaa48 | 0x389a64 / 0x209aec |
| Selected recruit | 0x60d7dc | 0x68e3e4 | 0x6aa628 | 0x38981c / 0x20e094 |
| Thieves' guild window | 0x60d7d8 | 0x68e3e0 | 0x6aa62c | 0x389a5c / 0x21202c |
| Blacksmith window | 0x60d7d4 | 0x68e3dc | 0x6aa620 | 0x389bfc / 0x20c8fc |
| Shipyard window | 0x60d7d0 | 0x68e3d8 | 0x6aa9b0 | 0x389808 / 0x20cf8e |
| Best hero IDs | 0x60d7b0 | 0x68e3b8 | 0x6aa9b8 | 0x389824 / 0x208434 |
| Best creature armies | 0x60d5f0 | 0x68e1f8 | 0x6aa660 | 0x389890 / 0x2084d0 |
| Best stack indices | 0x60d5d0 | 0x68e1d8 | 0x6aa634 | 0x3897e4 / 0x2084ca |
| Active town slot | 0x60d5cc | 0x68e1d4 | 0x6aaa50 | 0x389814 / 0x207230 |
| Outlined town object | 0x60d5c8 | 0x68e1d0 | 0x6aa9e8 | 0x389844 / 0x206a36 |
| Building description | 0x60d438 | 0x68e040 | 0x6aa820 | 0x389a6c / 0x20657e |
| `blacksmithArtifactType` | 0x60d3f8 | 0x68dff8 | 0x6aa9f8 | 0x389850 |

The reverse runs start with 16 bytes immediately before the blacksmith
table. No address in that interval occurs in `.text`, `.rdata` or `.data`.
In Chinese AB the gaps fall at 0x68f298 and 0x68f2f8, eight bytes each.
Chinese SoD has the same gaps at 0x83b978 and 0x83b9d8. Complete has
them at 0x6aa9e0 and 0x6aaa40. Dreamcast has no references to the
corresponding 0x1efe90 and 0x1efee8 pairs. Neither the number of objects
nor their original types and spellings can be inferred from this spacing.

Explicit zeroes are separate. `townCheat` is at 0x60d81c, 0x68e424,
0x68f314 and 0x6aaa5c in the two reverse builds, Chinese AB and Complete.
Each has 12 unused bytes immediately after it before the first trading
post variable. The Dreamcast boolean `inTownMenu` at 0x1d3e94 precedes
`townCheat` at 0x1d3e98 and serves the console's `TTownMenu`. It supplies
no name for those trailing Windows cells.

A VC6 SP3 control compiled the ordinary townmgr source with
`/Ycprefs.h` then `/Yuprefs.h`. Moving the definitions into the sequence
above reproduces every offset of US AB, including the unread intervals
and the extra town's blacksmith record. Moving the extern declarations
of `castleOpen` and `blacksmithArtifactType` into their other consumers
individually leaves the old order unchanged. The header locations remain
open. Complete and Chinese SoD keep their original code, data and
relocation targets with the restored definitions. The original private
spellings are still unknown.

### Town screen storage on Mac and Android

The Mac PEF separates the small private variables from the larger objects.
Both groups follow the RoE and US AB order above when read from higher
addresses to lower ones. The first nine rows use direct `r2` displacements
from section 1 offset 0x8000. The remaining rows load a pointer through
the table of contents. Data offsets are in section 1 and instruction
offsets are in section 0.

| Object | Storage | TOC pointer | Instruction |
| --- | --- | --- | --- |
| Recruit window | 0x5a38 | direct | `Recruit` 0x1e0fa4, `DoPortalOfSummoning` 0x1cf860 |
| Tavern window | 0x5a34 | direct | `DoTavern` 0x1d5d30 |
| Adventure map hiring flag | 0x5a30 | direct | `DoMapTavern` 0x1d6194 |
| Selected recruit | 0x5a2c | direct | `DoMapTavern` 0x1d61a8 |
| Thieves' guild window | 0x5a28 | direct | `TTavernWindow::WindowHandler` 0x1d5938 |
| Blacksmith window | 0x5a24 | direct | `DoBlacksmith` 0x1ce39c |
| Shipyard window | 0x5a20 | direct | `DoShipyard` 0x1cf5d8 |
| Active town slot | 0x5a1c | direct | `UpdateTownLocator` 0x1bd5e4 |
| Outlined town object | 0x5a18 | direct | `CycleOutline` 0x1d3d18 |
| `castleOpen` | 0x553338 | 0xc4c | `DoTavern` 0x1d5ce4 |
| Best hero IDs | 0x553318 | 0x332c | `TThievesGuildWindow::SetRolloverText` 0x1c2bc0 |
| Best creature armies | 0x553158 | 0x3328 | `TThievesGuildWindow::SetRolloverText` 0x1c2c10 |
| Best stack indices | 0x553138 | 0x3324 | `TThievesGuildWindow::SetRolloverText` 0x1c2c08 |
| Building description | 0x552fa8 | 0x3288 | `GetBuildingInfo` 0x1cf8fc |
| `blacksmithArtifactType` | 0x552f60 | 0xdfc | `AI_enter_town` 0x13fb4c |

The nine direct slots abut the ten terrain masks at 0x5a3c..0x5a60.
The 72-byte blacksmith table, 400-byte description, three guild arrays
and `castleOpen` occupy every byte up to `townCheat` at 0x55333c.
`SetupExtraStuff` loads its pointer through 0x620 at 0x1b97e0 and tests
the byte at 0x1b9804. These two runs establish relative order within
each group. The Windows builds establish how the groups interleave.

Android also accounts for the entire range 0x3897d8..0x389bff. Its
initializer at 0x7e3f4 stores the ten terrain masks, constructs eight
armies at 0x389890 and initializes the eight blacksmith records. The
thirteen private objects, four exports and ten masks fill the range
with three bytes of alignment after `townCheat`. Neither port supplies
a spelling for the unreferenced Windows storage.

### Hero selection and specialty storage

The Android game distinguishes two private objects from their exported
neighbors. At 0x16e6a6 `HeroView` calls `playerData::FindHero` and stores
the roster position at 0x37de54 using a PC-relative address (0x16e6ae).
The displayed hero pointer at 0x37de98 uses the same addressing at
0x16e650. The ID used to open the window, `iOrigHeroViewID`, goes through
the global offset table. Dreamcast saves the roster position at the
unnamed 0x1e5b2c. All three Complete references to 0x698a84 are in
`hero.obj`.

The exported Android array reference `akHeroSpecificAbilities` at
0x27f6b8 points to 0x28cc70. `InitializeHeroSpecificAbilitiesTable`
computes that base directly at 0x165584 to fill the entries. Complete
has the corresponding public reference at 0x679c80 and the backing
storage at 0x678420. File-static definitions leave the roster position
at +0x44 in the object's uninitialized data and the ability table at +0
in initialized data. Both private names are inferences.

The public loader `initialize_ballistics_table` in `hero.cpp` also
initializes `move_constants`. Its declaration now accompanies that
table in `hero.h`. The loader's name and linkage are native. Its
header placement is inferred. Removing the roster declaration alone
changed three blocks at the region loop in the campaign briefing
constructor (0x4590c0). With the loader declared by its owner, the
entire briefing object again has the same code and relocations.
