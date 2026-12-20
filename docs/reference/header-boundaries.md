# Header and precompiled-header boundaries of the game's units

Which headers each game unit read, in what order, and which part of them
was precompiled, as far as the two Windows builds and Dreamcast show it.
Lane P16, 2026-12-14. The mechanisms are in
[runtime-link](../vc6/runtime-link.md) (initializer table, the two IL
streams) and [data layout](../vc6/data-layout.md) (the `.bss` walk, the
counter); what the link shows per object is in
[link layout](link-layout.md). This file adds the Chinese SoD 3.1
`/Od /ZI` objects as a second witness and puts the answers per unit.

## What each kind of evidence can decide

| Evidence | Says | Does not say |
| --- | --- | --- |
| Initializer table of both builds (`.CRT$XCU`, 1,145 rows in Complete, 1,120 in SoD) | which units read `terrain.h` (ten mask rows), `<istream>` (the `ctype<wchar_t>::id` guard row) and `<iostream>`; the order of those headers against the unit's other dynamic initializers | where a header without initializers was read |
| Where the mask code stands in the object | first: `terrain.h` was read outside any precompiled part. Behind functions: it was precompiled, and the place gives the bytes of function bodies read ahead of it | which headers supplied those bytes |
| SoD emission order of a precompiled unit (`tomo.py`) | each precompiled body that waited for the source's stream to pass it lies between two source functions: a two-sided bound on its place in the header stream, so the order of the header's bodies and the bytes between them | bodies nothing refers to; they take room and leave no trace |
| Dreamcast line-table file names per module | header names, and which modules emitted code of which header (`terrain.h` is the first file of 78 modules) | headers without emitted code; the Windows include lists (the port changed some) |
| Guard numbers (`$S<n>` in the `.bss` walk) | per unit, the set of counter values under which the guard walks where retail has it | a unique value (about half of all values fit a one-symbol window) |
| Editors' objects of shared sources | what the source text itself reaches, since the editors compile the same files | what the game's project added |

Strength in the table: **proven** when both Windows builds show the fact
in their own bytes, **consistent** when one build shows it and nothing
contradicts it or when the tree's form reproduces what is measured without
being the only form that does, **unknown** when no image can show it.

## The game project

VC6 automatic precompilation (`/YX`) is on for all **145** C++ sources of
Complete, as Developer Studio's Win32 application default has it. The
editor projects have their own settings. The evidence constrains the
prefix of some files more closely than others.

| Files | Count | Settings | Boundary |
| --- | ---: | --- | --- |
| Ordinary game sources | 129 | `/FIstring /YXstring` | the common prefix, `<string>` |
| `herodefs` | 1 | the same, then `/FIiostream.h` | the common prefix, then the classic stream declarations |
| `cspriteframe`, `dxplay` | 2 | `/FIstring /FIiostream.h /YX` | their own standard headers (the sprite decoder's through `<limits>` and `<string.h>`) |
| Seven generator units, `objecttype`, `objnames`, `resourcemanager`, `campaign`, `gzfile`, `tiles` | 13 | `/YX` | each file's own leading includes |

### One `.pch`, written in project order

Developer Studio compiles a project's files one at a time in its file
order (the link order: [vc6-projects](vc6-projects.md#game-object-order))
into one `.pch` file. A file that starts with the common prefix reads the
file the previous such compile wrote. A file that does not precompiles
its own leading includes and so replaces it, and the next file of the
prefix writes it again. The build follows that order
(`homm3.build.configure.automatic_headers`): thirteen files write the
common prefix and 117 read it.

| Writes the common prefix | After |
| --- | --- |
| `adventuremapwindow` | (first file) |
| `advspells` | `objnames` |
| `campaignbrief` | `campaign` |
| `cursor` | `cspriteframe` |
| `error` | `dxplay` |
| `hero` | `gzfile` |
| `lodfile` | `rmg_support` |
| `overview` | `objecttype` |
| `recruit` | `random_object_placer` |
| `sacrifice_window` | `rmg_road` |
| `text` | `rmg_terrain` |
| `town` | `tiles` |
| `widget` | `rmg_voronoi` |

A reader's own symbols take one handle more than a writer's (the
[reused `.pch`](../vc6/runtime-link.md#the-back-end-merges-two-streams-by-offset)
rule); its bytes are otherwise the same. Measured on 2026-12-19, before
the campaign chooser joined the local files: one writer for all 131
shared files and the twelve writers of project order change the same two
functions (below) and move no linked symbol. Apart from the briefing
(below) nothing in Complete tells the two apart; the project order is
what Developer Studio did. Chinese SoD agrees: its nine case-preserving
sources (the readers) all follow a file of the prefix, and its five
case-folding ones are local files.

### What one project setting gives

With a named header (`/YX<header>`, the IDE's "Through header"), VC6
precompiles through that header in every file that reads it, and
precompiles the whole leading block of a file that never reads it, byte
for byte as bare `/YX` does (scratch sources, 2026-12-19; [runtime
link](../vc6/runtime-link.md)). So a project whose ordinary sources
begin with a common header needs one setting for all of them: the 15
local files are the ones that do not include it. The generator and
object-type sources come from the map editor, `AdvObjectTypeTraits.cpp`
and `ResourceManager.cpp` from the editors' libraries, `gzfile` and
`tiles` run no stream guard at all, `dxplay` and `cspriteframe` order
their code in SoD as their own prefix does, and `campaign` is inferred
from the briefing after it (below).

The tree cannot spell it that way. Eleven ResourceManager sources reach
the prefix in the game and not in the editors, which compile the same
files, so the prefix is forced (`/FI`) for the game. A forced header
reaches every file, and the 15 need a setting of their own. Their
`/YX` without a header name is that setting: with `/YXstring` the
local files that read `<string>` early (`dxplay`, `objnames`, the
generator) would stop there.

A header file of the prefix's own was tried (2026-12-19, before the
two fixes below: `precompiledheaders.h` reading `<string>`, forced and
named in `/YX`). It is one more file for every reader and writer, which
counts as one more handle ([behavior catalog
C15](../vc6/behavior-catalog.md)). Beside the two functions below,
`combatManager::GetCommand` (0x476490) and
`t_crossover_options::get_right_click_text` (0x485530) then leave
their retail code. With `<vector>` in it as well, `OnKeyPress` returns
and the other three stay changed. Neither variant is applied: no image
names the header or its contents, and the tree's handle-dependent
functions fit best without the extra file.

### The two functions the shared prefix moves

Reading a `.pch` another file wrote adds one handle to the reader's own
symbols. Two functions change with it:

- `TCampaignBrief::TCampaignBrief` (0x4590c0) keeps its retail registers
  with its flagged `campaignmusic.h` include only when its file writes
  the prefix file. That is the case when `campaign.cpp`, the file before
  it, precompiles its own includes, and the tree compiles it so. The
  chooser's own object is the same either way. This is the one local
  file inferred from another file's code, and it stays inferred: the
  source is absent from Dreamcast and its name is not recorded. As a
  reader the constructor resisted every include tried
  ([levers](../cleanup/levers.md#campaign-briefing-include-2026-12-19)).
- `CEnterNameEdit::OnKeyPress` (0x57cdc0) swaps two stack slots as a
  reader and as a writer. It needs 8 to 42 more handles ahead of
  `basic_string::_Nullstr`'s static than a reader has; a flagged
  `campaignmusic.h` include in its file gives 16
  ([levers](../cleanup/levers.md#name-entry-include-2026-12-19)).

With both, all 4,830 functions are exact and the unmodified link with
the post-link edits reproduces the GOG `HEROES3.EXE`. Eight objects
(`customcampaign`, `error`, `forcefeedback`, `gamecontext`,
`gzinflatebuf`, `quickherowindow`, `quicktownwindow`, `unnamed_59b2c0`)
emit some `<string>` and `<istream>` class bodies later than without a
precompiled header, as the merge by offset predicts. LINK keeps another
object's copy of each, so no linked symbol moves.

### Evidence on the common prefix

- Both original games run the stream guard for 143 of the 145
  common objects. Only `gzfile` and `tiles` lack it. The game and the
  editors disagree even for shared bitmap sources, and four of those
  include no standard header. A header of the game project explains why
  the game sees the declarations without changing those sources for
  the editors. VC6's `<string>` brings in `<new>` too.
- Of 90 objects with terrain masks, 83 emit the code first and six
  emit it late in both builds. Chinese SoD shows the seventh late
  group in the stripped random object placer. A short common prefix
  leaves `terrain.h` in the ordinary source stream for the 83.
  Precompiling every file's **entire** include block would defer it.
- Reusing an automatic header preserves mixed-case paths in Chinese
  SoD and keeps the original uninitialized data order. Explicit
  `/Yc` and `/Yu` preserve the case but reverse the mask order and
  move the artifact and hero tables in Complete. See [automatic
  reuse](../vc6/data-layout.md#automatic-header-reuse-in-chinese-sod-31).
  The Rich header counts no object beyond the 145, so no stub source
  created the file, as `/YX` needs none.
- In SoD's campaign object `std::_Fputc` precedes
  `char_traits<char>::not_eof` only with `<string>` precompiled and
  `<fstream>` read after it ([anonymous names](../vc6/anonymous-namespace-names.md)),
  so the prefix holds `<string>` and not `<fstream>`.
- The Dreamcast port's counterpart, `DC_precompiledheaders.h`, is read
  through `includes.h` and supplies what Windows headers gave the game:
  `std::_cpp_max` and `_cpp_min` (VC6's `<xutility>`), and its
  `DC_precompiledheaders.cpp` implements `ShowCursor`, `GetCursorPos`,
  `ScreenToClient`, `stricmp`, `strupr`, `_beginthread` and `getcwd`.
  That fits a Windows prefix with `<windows.h>`, C runtime headers and
  the C++ library, but the port may have gathered its shims there for
  its own reasons, and the Windows file's name is not recorded.
- `herodefs` and `cspriteframe` need ten more compiler numbers in the game
  than in the editors ([runtime link](../vc6/runtime-link.md)). The classic
  `<iostream.h>` gives exactly ten. The other readers do not admit them,
  so they are not part of the common prefix.

The common header's original name and its contents beyond `<string>`
remain unknown.

## Files with local prefixes

Seven units of the game read their terrain masks out of a precompiled
header. Two more (`objnames` and `rmg_support`, no masks) order their
bodies as precompiled units do. The map editor owns or shares these sources
(`ObjectType.cpp`, `random_map.cpp`, `random_object_placer.cpp`,
`RiverPlacement.cpp`, `RoadPlacement.cpp`, `TerrainPlacement.cpp`,
`Voronoi.cpp`, `LinePlacement.cpp`, `AdvObjectTypeTraits.cpp`). The editor
compiles the generator sources without its `stdafx.h`. Their masks lie
in walk order in its `.bss` and run ahead of the first function. Other
game libraries are covered in [the SoD order notes](od-structure.md#game-and-library-header-boundaries).

For these nine, automatic precompilation extends into the local
headers. A declaration or a source-level `#pragma hdrstop` ends it.
Other files use the common boundary described above.

| Unit | Complete | SoD 3.1 | Tree |
| --- | --- | --- | --- |
| `objecttype` | masks behind `ctype<char>`'s members, `<iostream>`'s pair behind them (0x516190) | masks behind `basic_streambuf::sbumpc` (0x5ca0b0) | `/YX`; `<algorithm>` before the masks gives both positions |
| `rmg` | four masks, `place_treasure`, six masks (0x5357e0) | ten masks ahead of `canFitObject` (0x5fe4a0) | `/YX` gives all 993 SoD contributions in order. Complete places four before `place_treasure` and six after it |
| `random_object_placer` | no function survives; masks and guard only | masks inside the template tail (0x62f800), the header's accessors behind the guard (0x630150) | `/YX` (was none); the masks come out 16 to 20 KB early |
| `rmg_support` | `getCell` at 0x4fa050 | cell constructors after the shape calculation (0x59d010) | `/YX`, `lineplacement.h` first |
| `rmg_river`, `rmg_road` | guard, then masks (0x55ef00, 0x55f470) | `lineplacement.h` bodies among the functions, guard, masks (0x649fc0, 0x64a010) | `/YX`, `lineplacement.h` first |
| `rmg_terrain` | masks behind `_TImpl::~_TImpl` (0x5b7900) | masks behind `auto_ptr<_TImpl>::get` (0x6c0f90), ahead of the point set's tree | `/YX` through `terrain.h`, with the placement interface before it and `<set>` after it. All 245 SoD contributions are at their original addresses |
| `rmg_voronoi` | masks behind the last template body, ahead of the guard (0x5fdf50) | masks between `std::copy` and `std::_Allocate` of the half-edge vector (0x727260) | `/YX` with `<utility>` for `std::swap`, exact SoD order |
| `objnames` | the loader's generated functions ahead of the header inlines | no precompiled body visible | `/YX` |

The terrain painter reads `<vector>`, `<limits>`, `terrainplacement.h`
and `terrain.h` in the precompiled part. The point set and the exception
classes follow the boundary. In SoD the unsigned maximum at 0x6bf5f0
lies between `finish` and `_wouldBeInvalidHoriz`. Three terrain masks
follow `auto_ptr<_TImpl>::get` at 0x6c0f70. Two follow the set
constructor at 0x6c10b0. The remaining five follow `end`, `empty`,
`insert`, `erase` and `find`, one apiece. In Complete the destructors
of the smart pointer and the painter implementation at 0x5b76d0
and 0x5b76f0 precede the ten consecutive masks at 0x5b7900..0x5b7c70.
The optimized object previously emitted the cache vector destructor
between masks six and seven. It now follows the tenth. The two
`TAllocationFailure` destructor bodies also move ahead of the
`runtime_error` bodies within the object. All 152 bodies and their
relocation targets are unchanged after accounting for the new
`getTransType` signature and the initializer numbers.

### The gzip file destructor

The lack of an initializer in `gzfile` hides the header boundary in
Complete. The constructor gives us another way to locate the body.
Follow its exception handler at +6 back eight bytes to the cleanup
for the base class. The cleanup loads `this` and jumps to a function
that writes the same vtable address as the constructor at +0x23.

| Release | `TGzFile` constructor | Cleanup | `TGzFile::write` | `TAbstractFile` destructor |
| --- | --- | --- | --- | --- |
| English SoD 3.0 | 0x4d6ad0 | 0x62d620 | 0x4d6c20 | 0x4d6c40 |
| English SoD 3.1 | 0x4d72d0 | 0x62d620 | 0x4d7420 | 0x4d7440 |
| English SoD 3.2 | 0x4d6eb0 | 0x62cf80 | 0x4d7000 | 0x4d7020 |
| Buka 2003 | 0x4d6ff0 | 0x62d9f0 | 0x4d7140 | 0x4d7160 |

Among 43 executables with the same constructor instructions, 16 keep
the destructor in this object. All 16 put it immediately after
`write`. They include localized copies with the same code. The other
27 keep a folded copy elsewhere. Complete keeps the copy at 0x487e00
in `customcampaign`. Chinese SoD 3.1 first emits the base destructor
at 0x4f1f60, also in `customcampaign`.

Without a precompiled header VC6 emits the base destructor immediately
after the constructor, before the deleting destructor. With `/YX` it
comes last, after `write`. Both versions have the same instructions
and relocations. The original locations establish the order, while
the compiler option is inferred. The unmodified Complete link keeps
the same executable.

### The generator's precompiled part

In `/Od` every inline body that is used is emitted. A body of the
precompiled header that was already needed comes out when the source's own
stream reaches its offset, so it stands between the two source functions
whose offsets bracket it; several released in one gap come out in
ascending offset. With our object's source offsets as the ruler
(`tomo.py rmg`), SoD 3.1's generator object gives:

| Precompiled body (SoD address) | Place in the header stream | Tree before this lane |
| --- | --- | --- |
| `type_2d_point()`, `type_3d_point()` (0x5fd6a0, 0x5fd6c0) | 71,737 to 72,787 | 89,010 and 91,977 (behind `terrainplacement.h`; the position in `rmg.h`) |
| `type_2d_vector()` (0x5fd7f0) | 73,209 to 73,308 | 88,412, ahead of the point |
| `type_2d_vector(int, int)`, `operator!=`, `operator+` (0x5fd8c0..0x5fda30) | 73,308 to 74,142 | 88,508 to 90,005 |
| `operator+(type_3d_point, type_2d_vector)` (0x5fdc00) | 74,676 to 75,112 | 92,229 |
| the ten masks (0x5fe4a0..0x5fe85f) | first one 75,543 to 77,463 | 80,264 |
| `TObjectType::hasTrigger`, `getTriggerLoc` (0x5fec00) | 79,750 to 81,888 | 84,689 |
| `TTerrainPlacementOp::TAbstractMap::TTileInfo(TTerrainType, unsigned int, bool, bool)`, then `TTerrainPlacementOp::TAbstractMap`'s destructor (0x5ff110, 0x5ff160) | 84,228 to 84,670 | destructor 87,730, tile 88,158 |
| `type_map_square::add_object` (0x5ff250) | 84,670 to 84,927 | 99,628 (the class starts 92,630) |
| the other `type_map_square` members (0x5ff420..0x6011a0) | 84,927 to about 93,500 | 92,630 to 101,337 |
| `type_object::get_link`, `getPosition`, `setPosition`, then `type_random_map`'s size and four `get_square` overloads (0x601270..0x601540) | 90,990 to 97,804 | 127,997 and 101,626 |
| `lineplacement.h`'s tiles and map destructors, then `type_black_box`'s and `type_seer_hut`'s setters (0x6024d0..0x602740) | 97,804 to 103,609 | 103,826 and 129,941 |
| `type_map_zone` and generator accessors (0x602fa0..0x6034a0) | 103,820 to 110,357 | 131,673 to 137,269 |

What follows from it, and what was done:

- **The geometry types stand ahead of `terrain.h`**, point, map position,
  vector, in that order. Applied: `rmg_point.h` defines them so (the
  position moved there from `rmg.h`) and `rmg.h` reads it first.
  The point comparisons follow the derived 3D point and precede the
  vector class. Vector inequality follows that class. The generator
  reads `<string>` before the geometry and `<algorithm>`, `<functional>`
  and `<list>` after it. The stock SoD link
  places the point constructors at 0x5fd6a0, 0x5fd6c0 and 0x5fd6f0
  before the key tent constructor at 0x5fd740. The vector constructors
  at 0x5fd7f0 and 0x5fd8c0 bracket the key tent's `create_object` at
  0x5fd810. Vector inequality at 0x5fd9d0 follows the treasure block
  constructor. These header positions are inferred. The earlier order
  with `<list>` and `<string>` together kept the two loads at 0x54a134
  in Complete's `writeMapHeader` with the old class definitions. With
  the map and edge definitions below, that order reverses the loads.
  The current order preserves them in the shared source.
- The army header needs only a forward declaration of `TAbstractFile`
  for its save and load parameters. The implementation and the derived
  gzip stream include `abstractfile.h` directly. This lets the generator
  see the stream definition through `map_io.h` after the geometry.
  Reading it through `armygrp.h` put the 3D constructors too late.
- The main generator uses the request and object headers before
  map_io.h. Its trigger test at 0x5fec00 and location at 0x5fec20
  sit between the initial fit check and the attempted placement.
  The terrain tile constructor is at 0x5ff110. The terrain map
  destructor follows at 0x5ff160. The request header declares both
  `TAbstractFile` and `type_progress_bar`. The generator header needs
  only pointers to them. The progress bar definition belongs with its
  implementation in `rmg.cpp`, after `map_io.h` and before `rmg.h`.
  The point and terrain types already come from `terrainplacement.h`.
  With these includes the stock SoD link puts `place_object` at
  0x5ff190, the map's deleting destructor at 0x5ff200, `add_object`
  at 0x5ff250 and `update_extents` at 0x5ff280, in native order.
- **The terrain tile constructor precedes the map destructor.** The
  SoD jump order locates the tile inside the map class. The earlier
  inference of a separate tile header was too strong.
- **`type_map_square` follows the terrain map directly.** The 20.6 KB of
  `mapcell.h` cannot fit here. The first object accessors lie at most
  13 KB beyond the terrain map destructor. Both trees now read that
  header in the source after `rmg.h`. Placing the generator before the
  Windows SDK also recovers the order of the two vector calls in
  Complete's `copy_backward` (0x54dbc0).
- **Cell accessors appear together.** SoD emits `add_object` at
  0x5ff250, then the cost, object, line, terrain, zone and flip getters,
  followed by setters. The line and terrain types also occur on the
  map adapters. Earlier names derived from the editor were useful for
  identifying the operations. For the generator's own class the SoD
  jump order supports names such as `get_river_type`, `get_tile_number`
  and `set_terrain`. Other names remain provisional. Grouping the
  connection queries with movement cost puts `get_object` after
  `update_perimeter` at 0x5ff740. The zone and connection flags
  precede the river flip queries at 0x5fff30.
- **The map writers follow the treasure factory interface.** Declaring
  the cell, placement rule, prototype link and base factory together
  leaves the inline tile writers and link constructor in native order.
  The generator destructor at 0x6001d0 precedes `setNearRiver`. The two
  link destructors at 0x600610 and 0x6006e0 bracket `set_should_be_blocked`.
  The rules reader at 0x600790 precedes `set_terrain` at 0x601000.
- **The tile flags at +0x28 belong on the map square.** The store
  at 0x60006b..0x600082 masks the direction into this word. A nested
  record gives the same unoptimized instructions, but the additional
  field access changes the optimized water flood and mine placement.
  With direct fields, the tile accessors use the same multiline
  bodies as the other flag tests, and the seven flag writes in
  `type_map_square::save` use the same braced form. The resulting
  header and source offsets preserve the terrain and cost methods
  above and put the vector constructor at 0x601510 between the
  coordinate lookups. The exact line layout remains inferred.
- **The four map lookups form one inline group.** The edge class comes
  before the map. The definitions of `get_square` follow the map and
  generator base declarations. SoD puts the two point overloads and
  the two coordinate overloads at 0x601330, 0x601400, 0x6014c0 and
  0x601540. The obstacle weight constructor, destructor and vector
  helpers alternate with them. The generator's position forwarder
  first appears at 0x601790. The four edge queries the boundary walk
  uses follow the zone class. This preserves `addBoundaryPoint` and
  `get_size` at 0x60c180 and 0x60c1b0 ahead of the four queries at
  0x60c1d0..0x60c26f. Keeping all edge bodies together before the map
  reversed those groups.
- **The river and road interfaces precede the reward setters.** Reading
  `lineplacement.h` after the generated object classes puts the river
  tile constructor at 0x6024d0 after `scoreObjectPlacement` at 0x6017e0.
  Its road counterpart follows at 0x602570. The four box and three seer
  reward operations then appear together at 0x602610..0x602740.
- **Zone queries follow cell decoration.** Grouping the boundary and
  entrance readers with their append operations and putting the
  primary town entrance before the template and terrain queries puts
  `addObject` at 0x602770 and `decorateMapCell` at 0x6027d0. The stock
  SoD link then emits `getCreatureTownType`, non-const `get_definition`
  and `get_terrain` at 0x602fa0, 0x602fc0 and 0x602fe0. The const
  overload at 0x609d60 still precedes the coordinate setter at
  0x609d80. Placement of members first called later is inferred.
- **The two zone counts bracket map decoration.** The total at
  0x603000 is an in-class query. Only `rmg.cpp` uses the alignment
  overload and the next five helpers. SoD puts `place_obstacles` at
  0x603030, `get_levels` at 0x603380 and those six helpers at
  0x6033a0..0x6034a0, immediately before the constructor at 0x6034d0.
  Defining them together in the source at the start of the derived
  generator's implementation reproduces that order. Defining them
  after the class in the header emits all six before `place_obstacles`.
  Complete keeps the same code either way.
- **Mac expands the six queries in earlier callers.** Eleven calls in
  eight functions, from `type_hero::destroy` at 0x231644 through
  `type_key_tent_def::get_value` at 0x232cd4, disappear both with the
  header definitions and with CodeWarrior's `-inline deferred` on
  the source definitions. For example, both produce the 104-byte
  `type_quest_creature_def::get_value` at 0x23277c. The Windows order
  favors keeping the definitions in the source. The original Mac
  compiler setting is unknown. The reward calculation at 0x2327b8,
  0x2328b4 and 0x2329fc subtracts 2,000 before doubling the result.
  VC6 combines those steps in either spelling.

The stock two-pass SoD link places all 993 generator contributions at
their original addresses. The Voronoi and random object placer units
also retain all 72 and 79 original addresses respectively. These
interleavings constrain the header layout without uniquely determining
it. In Complete, the 635 bodies
and relocation targets across the generator, Voronoi and random object
placer are unchanged. The river deleting destructor now follows
`scoreObjectPlacement` and the retained 3D lookup, ahead of the road
deleting destructor. The lookup and both destructors still precede
`addObject` and `decorateMapCell` in the object. Complete has all three
after `decorateMapCell` at 0x5378e0, 0x537910 and 0x537940.

- **How much stood ahead of the geometry.** The standard headers the
  block needs (`<vector>`, `<bitset>` with `<string>` and `<istream>`)
  are 65.9 K of bodies. SoD has the point at 71.7 to 72.4 K: 5.8 to 6.5 K
  of other bodies ahead of it. Complete's four-and-six split puts the
  first mask at 80,718 to 80,904 of its stream, which leaves 11.3 to
  11.5 K ahead of the geometry: 4.8 to 5.7 K more than SoD had. `<math.h>` is 5.0 K, `platform.h`'s `windows.h` 3.6 K,
  `includes.h`'s own helpers 1.5 K, `rmg_request.h` 1.0 K,
  `exceptions.h` 1.1 K (and one counter number), `abstractfile.h` 0.3 K,
  `map_io.h` 0.7 K (`cum.py`). These offsets depend on the source
  functions compiled alongside the header. They do not establish a
  version difference. The generator now reads the creature declarations,
  geometry and terrain masks before the map file helpers and the main
  generator declarations. Grouping the two compound additions before
  the two free additions puts the 3D addition at 0x5fdc00, between
  `type_treasure_block::destroy` at 0x5fdb40 and the unused member at
  0x5fdc50. The 3D compound assignment itself first appears at
  0x61dc30, so its placement by the 2D overload remains inferred.
  The 2D addition still falls at 0x5fe410 and all
  ten masks at 0x5fe4a0..0x5fe85f in SoD. Complete now reads the artifact, text resource, object type
  and progress bar declarations before the masks. VC6 emits
  `object_fits`, the first four masks (0x5357e0), `place_treasure`
  (0x535970), then the remaining six masks from 0x535bb0.
  Moving the Windows SDK up instead can give the same split but
  reverses the two vector calls in `copy_backward` (0x54dbc0).
  The include groups are inferred separately for these builds. SoD
  retains its contiguous run of ten and its own precompiled order.

The Voronoi unit reads the geometry header before the generator
header. VC6 supplies `std::swap` through `<utility>`. With that header,
six terrain masks precede `fill` (0x7274a0), the seventh falls before
`copy_backward` (0x727540) and `_Destroy` follows at 0x727590. The
broader `<algorithm>` put the seventh mask after `copy_backward`.
All SoD contributions now follow native order in this object.

The Complete generator has three independent constraints on declaration
order. The previous offsets below are distances in the precompiled
stream from an `/O2` capture. Positive numbers mean the body came early.

| Retail order | Previous displacement | Complete |
| --- | --- | --- |
| Four masks, `place_treasure`, six masks (0x5357e0..0x535def) | Already in range | Exact |
| Generator's `??_G`, then the terrain map's `??1` and `??_G` (0x536170..0x5361b0) | `??1` +909..+970 | Exact |
| `get_square(type_3d_point)`, the river and road maps' `??_G`, `place_obstacles` (0x5378e0..0x537970) | `get_square` +5,303..+5,761 | Exact |

Reading `town.h`, `exceptions.h` and `gzfile.h` before
`terrainplacement.h` puts the terrain destructors in order. Reading
`resourcemanager.h` and `bitset_iterator.h` between that header and
`rmg.h` places both remaining destructors. The writer creates a
`TGzFile` with compression level six. Its request and both player
tables use the count from `playercount.h`. With a separate literal
eight in the request, VC6 emits the river destructor before
`place_obstacle`. The generator and the editor retain the same
function bodies in both cases. The exception declarations
also advance the [river guard](../vc6/anonymous-namespace-names.md#the-four-river-deltas)
by one. This include order is inferred for Complete. Chinese SoD keeps
its own order and all 956 paired functions in this unit match at `/Od /ZI`.

### Generator geometry and treasure definitions

The Chinese SoD incremental jump table constrains decorated names.
A single position can fit several unrelated names. Constructors,
destructors, overloads and template specializations provide independent
constraints on the same declaration. These spellings are inferred.

Changing only `TRmgPoint`, `TRmgMapPosition` and `TRmgVector` to
`type_2d_point`, `type_3d_point` and `type_2d_vector` tested a prediction
from the symbol hashes. Two builds with Microsoft LINK.EXE 6.00.8168
went from 8,827 to 8,953 destinations in native relative order, the
predicted gain of 126 across 193 affected jumps. All 106 associated
STL jumps fit. Replay reproduced all 10,468 destinations in each
linked build. The executable comparison's run alignment counted 8,952
in the second build. The two counts use different alignments.
Neither the replay nor a list of desired jump addresses enters the link.

| Inferred declarations | SoD evidence |
| --- | --- |
| `type_map_square` and const `type_random_map::get_square` | Cell accessors and four lookup overloads, including the three-coordinate form at 0x601540 |
| `type_zone_def`, `type_map_zone` | `type_map_zone(type_zone_def*)` at 0x5f9510, destructors and vectors of pointers to both classes |
| `type_map_def` | Constructor, destructor and deleting destructor at 0x5fa050, 0x5fa0d0 and 0x603c30, plus the pointer vector |
| `type_treasure_block` | Constructor at 0x5fd900 and destructor at 0x61bff0, with `clear`, `destroy`, `mark_perimeter`, `place_treasure`, `place_object`, `update_extents` and `update_perimeter` in the same class |
| `type_treasure_def` hierarchy | 17 const `create_object` methods and seven const `get_value` methods take the generator by reference. Five overrides or base implementations fit `is_linked() const`. |

The quest artifact constructor at 0x5fb1d0 accepts a pointer to a
const definition. The getter at 0x621da0 returns a mutable pointer
from a const method. The storage and location of the qualification
conversion are inferred. Its caller reads the value. The empty
function at 0x5fdc50 still has no known caller or independent name.

Both games and the map editor use the same generator definitions.
The noise records and subdivision helper are used only in `rmg.cpp`.
Defining those records beside their implementation and removing the
header declaration of the helper restores the register choices in
Complete's creature quest factory (0x534b90, +0xcb). The other 522
compiled code sections are unchanged. The unoptimized SoD factory at
0x5fcf30 matches in both arrangements.

### Voronoi edges

The SoD jumps for the paired constructor at 0x725650 and the
protected constructor at 0x725740 fit `type_edge`. The latter
receives the existing edge. The vector holds pointers to a class.
The two constructors, the vector functions and the edge methods
together explain 39 of the 47 names containing this type. The start
and end points are sites (0x7277b0 and 0x60d7a0). The distinct
`get_voronoi_vertex`, `set_voronoi_vertex` and `voronoi_vertex_is_set`
work on the computed vertex (0x60c210, 0x7277f0 and 0x727830).
Both `get_reverse_edge` and `get_inverse_edge` fit 0x60c1f0, so that
name remains provisional.

### Placement interfaces in both builds

All six virtual methods of each of the three map adapters fit the
Chinese SoD jump order. The terrain methods at 0x5f8580..0x5f8790
are `setTileInfo`, `setTileNum`, `getDimensions`, `getTileInfo`,
`getTileTerrainType` and `getTileNum`. The two line maps have the
same dimension and terrain getters. The other four methods name the
kind of line, as in `setTileRoadInfo` and `getTileRiverType`
(0x5f88d0..0x5f8ae0 and 0x5f8c20..0x5f9090). All getters are const.
Each map declares its own `TAbstractMap::TTileInfo`. Its constructor
takes the corresponding enum, an unsigned tile number and two bools
(0x5ff110, 0x649eb0, 0x64a960).

The private terrain implementation uses `_setTileInfo`, `_getTileInfo`,
`_getTileTerrainType` and `_getTileNum` (0x6bb680, 0x6bf400, 0x6bce40
and 0x6c0b80). Both the outer painter and its implementation match
`reset(TTerrainType, unsigned int)` (0x6c0de0 and 0x6bccc0). These
are inferences from several related symbols and their native call
sites. An individual jump position can also match unrelated names.
The same declarations serve the optimized game and the map editor.

The terrain cache belongs to `TTerrainPlacementOp::_TImpl`. All 24
jumps containing `_TTileCache` fit the nested struct, including its
constructor at 0x6bcc60 and the vector constructor and destructor at
0x6c1690 and 0x6c16e0. The private getter `_getTileCache` at 0x6bce80
returns a const reference. Its loader `_loadTileCache` at 0x6bb7c0
also takes the computed index. VC6 requires access to the nested
type in the out-of-class return declaration. The implementation
class itself remains private.

The reflected neighbour table maps tile directions to tile directions.
Each search uses a constant pointer to one row. Both paths through
`_processTransitions` keep the unsigned frame returned by the picker.
Loki's `getTransType` at 0x817e078 takes two `TTerrainType` values,
as supplied by the cache getter. With these types and the header
boundary above, VC6 places the first mask wrapper 462 bytes before
the set constructor in its expression stream. The ten wrappers are
158 bytes apart. The fifth must precede `begin` and the sixth must
follow `end`, bounding that lead to 450..468 bytes. These offsets
constrain the reconstruction without identifying a unique spelling.

The two-pass SoD link with stock `LINK.EXE` recovers all ten
initializer pairs and places the first at 0x6c0f90. Splitting each
row selection across two lines changes the VC6 offsets and loses
seven pairings. Check the pairings as well as the order of the
identified bodies.

The edge and cache declarations together moved the stock link from
9,154 to 9,218 jumps in native relative order. The number of
same-offset matching bytes fell by 2,785. Relative transfers to the
jump table lost 2,799 bytes, absolute references lost 19, the table
gained 36 and the terrain region lost three. The raw code sections
of the three optimized units are unchanged in both the game and
editor. A jump's relative order can agree while its index and the
displacement at every caller still differ.

### River and road

SoD emits `TRiverOp::TAbstractMap::TTileInfo`'s constructor, the erase operation's
destructor, its `operator()` and its deleting destructor behind
`TRiverEraseOp`'s constructor and ahead of the guard (0x649eb0..0x649f70),
and `TMapLineFilter`'s constructor between `_getCellType` and
`TRiverPlacementOp`'s constructor (0x649bf0). Bodies of a header read
behind `terrain.h` follow the masks, which follow the guard, so
`lineplacement.h` stood low in the stream: the sources read their own
header first. Applied (successors 36 to 39 of 44 and 37 to 40 of 43).
The two base constructors are ordinary definitions at the start of
their own sources. SoD puts them at 0x649970 and 0x64a470, ahead of
their pure destructors. Complete expands them in the placement
constructors (0x55ee50 and 0x55f3b0), and the map editor does the
same (0x4b3c4e and 0x4b4243). With the three line units reading
`LinePlacement.h` before the standard library, the two painter objects
place all 44 and 43 contributions at their original addresses. Forcing
`<new>` before the filter moved the river object's filter constructor
from 0x649bf0 to 0x649e60 and put its vtable after the derived tables.
The ordinary headers still bring in `<new>` later in each unit. This
constrains header order without establishing an original project switch.

### Line walker

The line walker has no terrain masks, but it does expose the
precompiled boundary. In SoD `getCell` comes before `getWidth` and
`getHeight` at 0x59cb50, 0x59cba0 and 0x59cbd0. Its call constructs
a `TCellRef`, which constructs a `TCellConstRef`. Both constructors
wait until after `computeLineShape` and `getNumTilesOfLineShape`
(0x59d010 and 0x59d050 for the constructors). With the definitions
in the source they came out immediately after `getCell`. With
everything in the precompiled header even `getCell` came out late.

Reading lineplacement.h first under `/YX` reproduces both groups.
The proxy classes define their constructors and accessors.
The filter defines its dimension getters in the header. The walker
defines `getCell` after the proxies are complete. In particular `getInfo` and `setInfo` follow the default
cell constructor in SoD at 0x59d220 and 0x59d260. All 47 positions
agree. The ordering constrains which bodies waited for the compiler
to reach them, without uniquely identifying the header text.

### The generator request and its writers

The Chinese SoD 3.1 incremental jumps constrain 21 signatures together.
The input to the check is the compiled C++ decoration. The independent
observation is the position of each jump among the original executable's
other jumps. A single position can admit unrelated strings.

| Calls in Chinese SoD | Shared declaration |
| --- | --- |
| Lobby setters at 0x67cea0 and 0x67cf90 | `set_release_version(type_release_version)` and `set_water_level(type_map_water)` |
| Generator constructors at 0x5ff920 and 0x6034d0 | Both end in `type_release_version`. The latter takes `type_map_water` and `type_monster_level` immediately before the progress pointer. |
| Thirteen virtual writers from 0x5fa520 through 0x5fbe40 | `write(TAbstractFile*, type_release_version)` fits all thirteen. An integer last argument fits none. |
| Obstacle placer at 0x62deb0 and `place_random_objects` at 0x62ebc0 | Both take `t_random_object_map&`, a progress pointer and the same release enum. The entry point also takes a replacement flag. |
| Request at 0x622ab0 and 0x622d60 | Both `make_map` overloads return `type_map_generator_error`. The filename overload takes `const char*` and passes its open stream to the `TAbstractFile*` overload. |

The two position setters have a different kind of evidence. At 0x67ce70
the game writes the computer player count to +0x3c and its team count
to +0x40. At 0x67ced0 the corresponding human values go to +0x34 and
+0x38. Both functions take two integers. The parallel names
`set_computer_positions` and `set_human_positions` put their jumps in
buckets 4977 and 3189, inside 4976..4977 and 3189..3190 for both candidate
table sizes. Neither previous name fits. The matching pair and the other
five setters support these spellings, although no literal name survives.

The monster level spelling has the least independent support. Only
the long constructor names it. The setter at 0x67cf00 takes an integer
modifier. The file overload adds the average level and clamps the
result before calling the constructor. The request keeps the water
enum. The generator stores numeric levels for the random draw and
the guard calculations. Neither the fields' types nor the enumerator
spellings are encoded in these jumps.

The native interfaces also constrain the optimized object. Complete
keeps the river and road deleting destructors at 0x537910 and 0x537940,
between the point lookup and `place_obstacles`. With the recovered
signatures the river destructor initially preceded `place_obstacle`
by 13 bytes in the VC6 compiler's intermediate stream. Using direct
zero tests on the counts, experience and first character, as in the
generator's other presence checks, restores the order. The two creature
loops in `initializeObjectGenerators` use the same descending test as
the tent and dwelling loops. These expression choices are inferred.
The resulting object retains the order, sizes and relocation counts
of all 580 of its executable COMDAT contributions before duplicate
selection.

Only `TSingleSelectionWindow::make_random_map` needs the request in
the game UI. The lobby includes `rmg_request.h` with `progress_bar.h`
in its implementation. Including the request in the window header
also exposes its overloads to the briefing constructor at 0x4590c0.
That change lowers the constructor to 99.82%. The implementation
include retains an exact constructor and both selection edit handlers.

### The object placer

The type pairing an object ID with its generated object is a file-local
`t_editor_object`. With the Chinese SoD compiland's own namespace
suffix, all 23 vector and allocator decorated names fit their original
incremental-link jump positions. The previous nested type fits none.
These include the six template bodies at 0x62ee60, 0x62ef00, 0x62f1e0,
0x62fcb0, 0x62fd10 and 0x6300a0. They keep the same sizes and order in
the optimized game object.

SoD holds the placer's ten masks at 0x62f800, between
`allocator<t_editor_object>::destroy` and `vector<TObjectType*>::_Ucopy`
(the object's template tail), and `t_random_object_map`'s two accessors
behind the guard. The unit is precompiled now and the accessors are
inline in its header. The trace uses the Windows SDK and the
variable argument and stdio headers. Reading them with the standard
headers, then the geometry and request before terrain.h, places all
ten masks between those two template calls. The generator header
supplies the object type behind the masks. Reading objecttype.h
before the generator instead puts the first mask at 0x62fa40.
Reading the terrain tile before the masks splits the initializers
around the vector's copy and fill methods. All 79 contributions now
have their SoD addresses. The placement constrains the contents of
the precompiled header but leaves the precise include list open.

## The game's own sources

- **Masks.** 83 units run the ten masks as the first rows of their table
  and hold the mask code ahead of their first function in both builds.
  In every one of them the masks precede every other dynamic initializer,
  the class statics of the unit's own header included (`advmgr`,
  `cmbtmgr`, `winmgr`, `townmgr`, `remote`, `mapcell`, `global`,
  `creature_bank`, `ai_player`, `game`, `hero`). So `terrain.h` was read
  early in each of them and outside any precompiled part. Which header
  brought it is not known: Dreamcast names `terrain.h` as the first
  line-table file of 78 modules but does not say who included it, and no
  header of the tree is common to exactly these units (link layout,
  "Inferred choices in those include blocks").
- **Dreamcast against Windows.** Of the 120 units both have, 113 agree
  on `terrain.h`. Complete and SoD run masks where Dreamcast emits none
  in `path`, `quickinfowindow`, `hexcell`, `fly` and
  `combatoptionswindow`; Dreamcast emits them where neither Windows build
  runs them in `kbwin` and `wingraph`. Both Windows builds agree with
  each other in all 145 units, so these seven are the port's include
  changes or changes after RoE, not doubts about the Windows lists.
- **The stream guard.** 143 of 145 units run the `ctype<wchar_t>::id`
  guard in both builds (`gzfile` runs nothing and `tiles` only its
  table's initializer). A unit needs no `<string>` user for
  that: `border` and `mousemgr` read `<bitset>` in the tree only for the
  guard pair, and any header that reaches `<istream>` gives the same two
  bodies. For a unit without other evidence the tree's choice of
  `<string>`, `<bitset>` or a game header that reaches them is
  **consistent**, not proven.
- **A precompiled prefix without bodies** (system and C headers ahead of a
  `hdrstop`) changes no byte of these objects and no row of the table.
  Whether the 137 had one is **unknown** and stays unmodelled.

### Player drops and startup declarations

Dreamcast gives `CAdvMgrNetMsgHandler::HandleNetMsg` a
`CPlayerDropMsg *pMsg` at 0x58f0. Type 0x2cc0 puts the unsigned
`m_dpid` at +0x14. The Windows sender writes the dropped player's
DirectPlay ID both there and at +4. The adventure handler separately
looks up a game position for its popup test. It passes the ID to
`HandlePlayerDrop`. Both reads use the same packet as the command
handler. The duplicate class with a signed position was a reconstruction
error.

Dreamcast type 0x2c7b names the combat presence flags `m_leftHero`,
`m_rightTown` and `m_rightHero`. The Windows base gains a vptr, so
these three bytes start at +0x1c. Boolean storage is inferred from
the tests on both input paths and the two result flags beside them.
The hero and town objects follow separately.

`remote.cpp` defines `gsThisNetPlayerInfo`. Its users already read
`remote.h`, which can declare it using the `CNetPlayerInfo` definition
in `struct.h`. The selection window needs the handler interface in
its header and reads the packet definitions in its implementation.

The startup declarations in `kb.cpp` obscured several existing interfaces.
The three lobby loaders belong with the selection text (Dreamcast
0x12ff40, 0x12ffa4 and 0x130008, Chinese SoD 0x669ec0, 0x669f40 and
0x669fc0). The adventure loaders at Dreamcast 0x5714 and 0x57cc fill
the tables declared in `advmgr.h`. The preferences and CD routines
share `misc.h`. The three hero and skill loaders at Dreamcast
0xd5a40, 0xd5ab4 and 0xd5b28 publish read-only tables. Only their
implementation needs the writable arrays. The artifact and hero
specialty tables follow the same ownership rule.

These header choices are inferences. With only the duplicate packet
removed, VC6 moved a load in the region loop of `TCampaignBrief`
(0x4590c0) without changing the constructor's size or relocation count.
In the first trials the three loader groups restored the retail
instructions together. Each alone and the lobby paired with either
other group left the load displaced. The combined source also accounts
for the hero and skill declarations and the widget constants.

### Town table widths

Dreamcast type 0x1aa3 has fourteen entries each in `population` and
`generator_bonus`. The same two groups of seven occur in the public
creature table. The other widths have narrower uses. The 41-column
event table at 0x6888c0 is public. The horde and special cost tables
belong to `town`. All six Complete code references to the four horde
IDs at 0x642e20 are in that unit, with the same four entries at
Dreamcast 0x1b3fd8. The 0x6a82dc..0x6a8bb8 span contains nine rows of
seven integers per faction, independent of the number of factions.

The generator already clears `eTownConflux` on older maps. This first
excluded faction and `kNumTownTypes` supply the two upper bounds in
the same type. With the two protected widths declared alongside their
tables, `initialize_game_data` at 0x4eb730 and `hero::GiveArtifact` at
0x4e3070 reproduce Complete without changing either function. A single
public list of all widths changed the first mask walk to use separate
indexed stores.

### The three hoisted `terrain.h` includes

`event_record.cpp`, `overview.cpp` and `creature_bank.cpp` read
`terrain.h` above their own header since 388bfc2a5, for the order of the
`bitset<10>` and vector instances in the closing batch. No header evidence
names that position, and none contradicts it: both builds run the masks
ahead of `creature_bank`'s own table initializer and ahead of everything
else in the other two, which a `terrain.h` anywhere ahead of the first
function gives as well. Kept as **consistent**; the natural form (the
common header that read `terrain.h` near the top of 83 sources) is the
open question above, and answering it replaces all three at once.

### The precompiled includes in `objecttype.cpp`

The reserved-byte writer uses `std::fill_n`. Reading `<algorithm>` with
the leading standard headers puts the terrain masks after `sbumpc` at
0x5ca0b0 and `bitset<48>::flip` between the two istrstream destructors
at 0x5cae50 and 0x5caf00. Complete retains its masks and both
destructors before `flip`. The table loader uses `TRuntimeError`, so
`exceptions.h` stays with the other load dependencies. The resource
base comes before the stream operators. The full adventure object
header is unnecessary. Reading `RawStream.h` before `UniqueSet.h` and
keeping the count accessor with the cache report recovers the
[string operator order](od-structure.md#object-types-streams-and-the-briefing-window).

## The additional stream declarations

Eleven ResourceManager sources shared with the editors have a stream
guard in the game alone. They are `bitmap16`, `bitmap24`, `bitmap816`,
`csequence`, `csprite`, `cspriteframe`, `font`, `genericresource`,
`palette`, `resource` and `sample`. An earlier profile forced
`<string>` and `<iostream.h>` on all eleven plus `herodefs` and
`dxplay`. Only `cspriteframe` and `herodefs` still need the additional
declarations in the current reconstruction.

- **`<istream>` reach of the eleven: proven.** The game's objects run the
  guard, the editors' objects of the same files do not, and four of the
  sources include no standard header at all.
- **Ten more compiler numbers in `cspriteframe`: proven.** Its four
  guards walk where retail has them at exactly one counter value in
  -45..+90 besides the present one (`gshift.py`: 0 and -42); the editors'
  objects fix the source's own 14.
- **`herodefs`: consistent.** It fits at +10 and +16 over its own headers.
- **What the ten are: unknown.** Measured per header (`draws.py`): of the
  compiler's headers only the classic stream family takes ten (`ios.h`,
  `iostream.h`, `istream.h`, `ostream.h`, `strstrea.h`, `iomanip.h`,
  `stdiostr.h`; `fstream.h` sixteen, which is `herodefs`' other fit);
  every standard header that reaches `<istream>` takes thirteen and
  `<locale>` fourteen, the Windows, DirectX and C headers none. Of the
  game's classes only the statics Dreamcast lists could add up to ten
  (`town` 5, `TCheatCode` 2, `heroWindowManager` 2, one of `widget`,
  `advManager`, `mouseManager`); that would be a game header in the
  sprite code.
- **Not project-wide.** The other units with guards do not all admit the
  same shift: `rmg_terrain` fits only as it is, `armygrp` at 0, 6, 12
  with the [Angelic Alliance names](link-layout.md#the-angelic-alliance-alignment-mask-2026-12-18),
  `objecttype` at 0, 1, 6, 7, 13, `creaturetype` at 0..2, 6, 12,
  `spelldefs` at 0, 6, 13, 14, `philai` at 0, 3, 5, 9, 11, 17. Their own
  header sets were fitted to 0, so this does not refute a common header
  with other contents; it refutes adding the stand-in to every unit as it
  is.

The two remaining uses of `<iostream.h>` reproduce the extra numbers
without contributing code or another initializer. The specific header
is inferred. A project-wide classic stream include would put several
unrelated tables in the wrong order.

## The ForceFeedback initializer

The Immersion initializer borrows the window, takes ownership of the mouse
and project from the two `auto_ptr` objects and deletes both at shutdown.
The project creates and destroys the current effect. The four initially
null pointers are contiguous in that order. In Chinese SoD the local
initializer is at 0x823e69 and the first pointer at 0x823e6c, leaving no
room for a pointer in the instance. The constructor writes the window at
0x53411b and takes the two resources at 0x534532 and 0x534542. The effect
is stored at 0x534b95. The constructor and teardown in Complete are at
0x4b6260 and 0x4b6910. The map and origin belong to the enclosure code.

Twenty distinct release `t_initialize_failure` descriptors provide the
anonymous namespace spelling, including the compiler's number. They span
eight English Chronicles games, four German Chronicles games, English
SoD 3.0/3.1 and 3.2, Polish and Russian SoD, and four Complete builds.
Repeated copies with the same descriptor count once. The instructions
of `initialize` match at all twenty after masking addresses. Its guard
load and constructor receiver locate the guard and local. The window
move handler reads the map head at object +4 and the adjacent origin.
The existing local name `initializer` predicts the order with the guard
at bucket 210 in every image. Some distinguishing examples follow.

| Build | `initialize` | Map | Guard | Local | Namespace bucket | Local bucket |
| --- | --- | --- | --- | --- | --- | --- |
| Complete | 0x4b6890 | 0x696d60 | 0x696d58 | 0x696d78 | 337 | 624 |
| Buka 2003 | 0x4b6c70 | 0x69a500 | 0x69a4f8 | 0x69a518 | 238 | 426 |
| Polish Complete | 0x4b6270 | 0x699de8 | 0x699e01 | 0x699e00 | 195 | 201 |
| Warlords | 0x4af730 | 0x638f08 | 0x638f20 | 0x638f21 | 173 | 967 |
| Dragons | 0x4af150 | 0x638f10 | 0x638f09 | 0x638f08 | 390 | 180 |
| Chinese SoD 3.1 (`__cdecl`) | 0x534950 | 0x823e50 | 0x823e68 | 0x823e69 | 142 | 997 |

Use the [VC6 name hash](../vc6/data-layout.md) on the guard name
`?$S27@?2??initialize@force_feedback@@YI_NPAUHINSTANCE__@@PAUHWND__@@@Z@4EA`,
varying the number. The former namespace pointers gave `$S23` (902).
Two static members give `$S25` (311), too late in Buka. Three give
`$S26` (191), too early in Polish Complete. Of numbers 1 through 150,
only 1, 27 and 33 fit the twenty orders. The standard and SDK headers
already take fifteen numbers, ruling out 1. Four static members of
`t_initializer` give `$S27`. Keeping the four pointers at namespace scope
and forcing `<iostream.h>` gave `$S33`. The two guard names hash to 210
in release and 585 with Chinese SoD's calling convention. The order of
explicit zeros alone cannot distinguish the two owners. The class
ownership is inferred from the lifetime and layout. The member names
and the spelling of the local are also inferred.

The class form shares the automatic header in Complete. The
[precompiled standard headers](icf-array.md#the-force-feedback-exception-and-the-hero-table)
still distinguish the two exception wrappers. The map destructor's
checksum changes from 0x30f16d3d to 0x8432ec5b. All 146 fold keys keep
their order and unmodified LINK emits the same image.

In Chinese SoD a fresh `/YX` folds the path to lower case. `/Yustring`
preserves it but places the guard at +1 and the map at +16. With
[automatic reuse](../vc6/data-layout.md#automatic-header-reuse-in-chinese-sod-31)
of the prefix built by AdventureMapWindow, `/FIstring /YXstring`
retains both the mixed-case descriptor at 0x807a78 and the native order.
All 283 emitted bodies and calls agree after allowing for the compiler's
local numbers. The six reordered `runtime_error` copies and `_Fputc`
already belong to earlier objects.

## Headers without a native file name

Of the 214 headers under `include/Game` and `include/ResourceManager`, 60
carry the name of a Dreamcast line-table file, 70 the name of a Dreamcast
module's source, 14 that of another source of the tree, and 70 have no
native name (`headers.tsv` in the lane notes lists them). A header without
inline code leaves no line-table record, so "no native name" is the normal
state of a declarations-only header and proves nothing either way. The
ones other lanes asked about:

| Header | Why it exists | Verdict |
| --- | --- | --- |
| `adventure_info.h` | `GlobalInfoFlags` for `drawing` and the spellbook without `advmgr.h`, so their guard numbers land (81ef0b49c) | **Unknown.** Dreamcast gives the enum, not its file. The guard fit of `drawing` (0, 4..6, 8, 10..12, 14 of 136 values) and `spellbookwindow` (every second value near 0) does not need this header in particular. Fold into `advmgr.h` once the two units' real include lists are known |
| `gameversion.h`, `playercount.h`, `keycolor.h` | one enum each; `game.h` reads the first in mid-file, the other two first | **Unknown.** Enumerations take no counter number and emit nothing, so no image can show the file. Their positions in `game.h` cannot matter to any byte either; fold into `game.h` (or the header of their first user) unless a compile shows otherwise |
| `creaturetype_fwd.h` | prototypes kept apart from `GetArmyName`'s inline | **Unknown, removable.** Prototypes leave no trace; Dreamcast's `CreatureType.h` is a line-table file, so the header that declares the creature queries exists and has that name |
| mid-file includes of `game.h` (`gameversion.h` and `adventure_info.h`) | declaration order for the counter and the template order | **Unknown.** The campaign state now comes from `savegame.h`. The [lobby predicates](od-structure.md#campaign-progress-and-private-records) constrain which units read `customcampaign.h`. |
| `game.cpp`'s include order | the natural order compiles every function alike and moves 954 symbol-table lines of template instances | **Consistent.** The order of template instances is link evidence (first copies and fold survivors); keep the order until a link shows the natural one equal |
| `resourcemanager_archive.h`, `resourcemanager_sprite_headers.h` | declarations split out of `resourcemanager.h` | **Inferred.** The private archive records belong in the resource manager with their tables. Only the sound directory and its globals cross to the movie and audio loader. Dreamcast 0x289c gives the bitmap readers a local anonymous record. The original location of the shared sprite declarations is open. |
| `hsv.h` (`THueSector`) | the palette's colour conversion | **Unknown.** Dreamcast's `Palette.h` is the natural home |
| `TAdventureMapWindow` in `adventuremapwindow.h` | `advmgr.h` needs only a pointer | **Restored.** Dreamcast's `game.obj` records `AdventureMapWindow.h` for the inline animation setter. The class now lives with that setter. See [the SoD order evidence](od-structure.md#adventure-manager-and-event-handlers). |
| Victor's `savepcx` in `pcx.h` | `Bitmap8Bit::exportPCXFile` | **Restored.** The 4.11 public header declares the reader and writer. The allocation worker and cleanup callback belong to `viccore.c`. See [the VC5 comparison](../vc6/victor-library.md#the-declaration-count-store1bppbits_-and-loadpcx). |
| `#pragma hdrstop` in `resourcemanager.cpp` | SoD and both editors | **Inferred.** Archive initializers come early, stream manipulators late. See [the SoD intervals](od-structure.md#game-and-library-header-boundaries) and [the editor link](editor-link.md) |
| `adventuremapwindow.cpp`'s include prefix (`window.h`, `button.h` ahead of `mapcell.h`) | vector instances ahead of the terrain bitset | **Consistent**: SoD's first object keeps the first copy of every external template body, and its order there is the instantiation order (link layout, "Counting missing and extra copies") |

Prototypes that live only in a source or in another unit's header
(`CheckDoMain` and `AI_shut_down` in `exec.h`, `GetNumObelisks` declared
in `townmgr.cpp`, the six `philai` functions): a prototype leaves no trace
in any image, so no header is evidenced for any of them. Dreamcast proves
the defining files (`philai.cpp`, `ai_player.cpp`, `game.cpp`) and that
`ai_player.h` and `game.h` exist; the declarations belong in the header
paired with the defining source by convention. Moving them is free of
byte risk only where the reader already includes that header.

The sound archive reader and normal dialog interface both affect
`campaignbrief.cpp`. Moving the three-argument archive helper out of the
public resource API by itself changes the reload at 0x4597ed. In
`kb.h`, `TNormalDialogInfo` is the argument to `DoNormalDialog`, and
`TrueFalseDialogHandler` delegates to `EventWindowHandler`. All three
handlers and the driver have external definitions on Android (0x17ab55,
0x17afd9 and 0x17b0e5 for the three moved declarations). Declaring
the driver with the dialog API and the two callbacks with the existing
handler restores the whole briefing object. The header sites remain
inferred. The combination with the multiplayer connection prototypes
also recovered the briefing but changed `army::do_attack`.

## The bottom-view quantity stream

The two SoD 3.1 builds constrain different parts of the include order.
Chinese SoD emits `std::ends` at 0x4984c0, before the `ostrstream`
constructor at 0x4984f0. Reading `<strstream>` first reverses them.
English SoD retains the one-element `vector<widget*>::insert` at
0x454060, between the `fpos` constructor at 0x454020 and `opfx` at
0x454220. The resource message constructor at 0x450eb0 calls that
insertion twice, at 0x450fc7 and 0x45102d. Complete folds it with
other pointer insertions at 0x422f50.

Reading the window declarations before the stream puts the insertion
ahead of both the stream sentry destructor and `fpos`. Reading
`game.h` first, then `<strstream>`, then the window headers gives
both observed orders. The precise include list remains inferred.
The game header supplies the calendar the window reads from `gpGame`.

## First users

An external inline or template body lives in the first object of the link
that emits it, so its SoD object names its first user among the sources.
`homm3 odbuild structure` finds four bodies whose SoD copy lies in
another object than the tree's first user; each is a call our source
lacks or invents, not an include question:

| Body | SoD copy in | Tree's first user |
| --- | --- | --- |
| `TResourceHandle<CSprite>::operator CSprite*` (0x509ad0) | `drawing` | `army` (an invented use ahead of it) |
| `bitset<19>::operator[] const` (0x48e670) | `artifact` | `hero` (a call `artifact` lacks) |
| `bitset<70>::operator[] const` (0x57fbb0) | `hero` | `rmg` (a call `hero` lacks) |
| `combatManager::get_current_army` (0x4cdb00) | `command` | `spells` (a call `command` lacks) |

## Measured

Per unit, with the units each change touches built in the game, the map
editor and as `/Od` (no whole-image build or link in this lane; the
link figures are the coordinator's to measure at integration):

| Measure | Before | After |
| --- | --- | --- |
| Complete, `rmg` functions below 100 | 6 | 5 (`type_quest_creature_def::generate` exact again) |
| Complete, every other function of the touched units (`rmg_voronoi`, `rmg_terrain`, `rmg_river`, `rmg_road`, `rmg_support`, `objecttype`, `forcefeedback`, `townmgr`; map editor `rmg`, `rmg_voronoi`, `rmg_terrain`, `rmg_river`, `rmg_road`, `rmg_support`, `objecttype`, `random_object_placer`, `MapDoc`) | | unchanged |
| Generator's masks around `place_treasure` (retail four and six) | eight and two | four and six |
| `forcefeedback`'s guard (retail first in the object's `.bss`) | behind the namespace | first |
| SoD successors agreeing, all units | 12,156 of 12,852 | 12,170 |
| SoD spans and jump counts agreeing | 12,682 and 12,815 | the same |
| SoD end of the game's code | 0x731140 (-5,088) | the same |

Expected in the game's link from these objects, not measured here:
`code-unplaced` 384 to 0 (the four masks), `bss-misplaced` 1 to 0
(the guard), `code-order` 14 to 13 (the masks; the terrain map's
destructor and `getMapItem` stay).

## Tools

Kept in `build/lane-notes/p16-pch/` of the coordinator's tree:
`ilcap.py UNIT od|o2 DIR` (compile one unit as the build or as `odbuild`
does and keep the front end's IL), `tomo.py UNIT DIR` (bounds of each
precompiled body from SoD's or Complete's order), `sodorder.py`,
`pchmap.py`, `cum.py [--o2] TAG INCLUDE...` (bytes of bodies each include
adds, by marker functions), `draws.py HEADER...` (counter numbers a
header takes), `gshift.py` (counter shifts under which each unit's guards
walk where retail has them), `win3.py`, `rmgwin.py` (the generator's
three windows), `hbtable.py` (the table below), `laycount.py`.

## Per unit

Columns: the rows each build's initializer table runs for the unit
(`10 masks`, `guard`, `iostream`, or the first object an initializer
names) and where the mask code stands; the Dreamcast module's line-table
files; how the tree reaches `terrain.h`; the verdict on the precompiled
part.

| Unit (source) | Complete | SoD 3.1 | Dreamcast headers with code | Tree | Precompiled part | Strength |
| --- | --- | --- | --- | --- | --- | --- |
| `adventuremapwindow` (Game\adventuremapwindow.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, struct.h, TextResource.h, includes.h, Window.h, Widget.h, button.h, MapCell.h, Hero.h, CustomCampaign.h, Game.h, remote.h, SeerHut.h, DC_precompiledheaders.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `adventureoptionswindow` (Game\adventureoptionswindow.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `advmgr` (Game\advmgr.cpp) | 10 masks, `mapLimits`, ..., guard (code first) | 10 masks, `mapLimits`, ..., guard (code first) | terrain.h, struct.h, includes.h, CreatureType.h, AdvMgr.h, MouseMgr.h, Bitmap16.h, CSprite.h, MapCell.h, Hero.h, Town.h, game.h, Findpath.h, bitmap816.h, netmsg.h, remote.h, seerhut.h, townmgr.h, DC_precompiledheaders.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `objnames` (Game\AdvObjectTypeTraits.cpp) | guard | guard | no module | `/YX` | precompiled (Complete: generated functions ahead of the header inlines) | consistent |
| `advspells` (Game\advspells.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, struct.h, Hero.h, WinMgr.h, netmsg.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `ai` (Game\ai.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, ai_spellvalue.h, Army.h, hero.h, cmbtmgr.h, ai_tactical.h, FindPath.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `ai_combat` (Game\ai_combat.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, hero.h, ai_combat.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `ai_player` (Game\ai_player.cpp) | 10 masks, `g_oneUseFlags`, ..., guard (code first) | 10 masks, `AI_initializer`, ..., guard (code first) | terrain.h, struct.h, artifact.h, hero.h, ai_player.h, ai_creature_value.h, ai_spellvalue.h, findpath.h, Town.h, game.h, mousemgr.h, netmsg.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `ai_tactical` (Game\ai_tactical.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, Army.h, cmbtmgr.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `army` (Game\army.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, struct.h, includes.h, Army.h, Bitmap16.h, CSpriteFrame.h, CSprite.h, HexCell.h, CmbtMgr.h, TownMgr.h, DC_precompiledheaders.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `armygrp` (Game\armygrp.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, SpellDefs.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `artifact` (Game\Artifact.cpp) | `kCombinationArtifacts`, ..., guard | `kCombinationArtifacts`, ..., guard | TextResource.h | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `basemgr` (Game\basemgr.cpp) | guard | guard | no header code | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `binkmanager` (Game\binkmanager.cpp) | guard | guard | no header code | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `bitmap16` (ResourceManager\bitmap16.cpp) | guard | guard | Bitmap816.h | shared `/YXstring` | stream reach from the game project (guard in the game, none in the editors) | consistent |
| `bitmap24` (ResourceManager\bitmap24.cpp) | guard | guard | bitmap24.h | shared `/YXstring` | stream reach from the game project (guard in the game, none in the editors) | consistent |
| `bitmap8` (Game\bitmap8.cpp) | guard | guard | no header code | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `bitmap816` (ResourceManager\bitmap816.cpp) | guard | guard | bitmap816.h | shared `/YXstring` | stream reach from the game project (guard in the game, none in the editors) | consistent |
| `border` (Game\border.cpp) | guard | guard | Widget.h | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `bottomviewsubwindow` (Game\bottomviewsubwindow.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, Widget.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `button` (Game\button.cpp) | guard | guard | Button.h, CSprite.h | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `campaign` (Game\campaign.cpp) | guard | guard | no module | own leading includes (`/YX`) | its object is the same either way; the briefing's constructor needs the next file to write the shared prefix | inferred |
| `campaignbrief` (Game\campaignbrief.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, widget.h, game.h, SingleSelectionPopups.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `campaignmap` (Game\campaignmap.cpp) | guard | guard | AutoArrayPtr.h, ResourcePtr.h | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `campaignmovie` (Game\campaignmovie.cpp) | guard | guard | no module | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `campaignmusic` (Game\campaignmusic.cpp) | guard | guard | no module | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `campaignwindow` (Game\campaignwindow.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `castle` (Game\castle.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `cmbtmgr` (Game\cmbtmgr.cpp) | 10 masks, `CombatAreaLimits`, ..., guard (code first) | 10 masks, `CombatAreaLimits`, ..., guard (code first) | terrain.h, struct.h, includes.h, hero.h, CmbtMgr.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `combatcontrolsubwindow` (Game\combatcontrolsubwindow.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, button.h, Hero.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `combatoptionswindow` (Game\combatoptionswindow.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | no header code | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `combatresultswindow` (Game\combatresultswindow.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `combatwindow` (Game\combatwindow.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, widget.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `command` (Game\command.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, hero.h, CmbtMgr.h, netmsg.h, remote.h, WinMgr.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `creature_bank` (Game\creature_bank.cpp) | 10 masks, `g_creatureBankTypesImp`, guard (code first) | 10 masks, `g_creatureBankTypesImp`, guard (code first) | terrain.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `creaturetype` (Game\CreatureType.cpp) | guard | guard | no header code | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `csequence` (ResourceManager\csequence.cpp) | guard | guard | no header code | shared `/YXstring` | stream reach from the game project (guard in the game, none in the editors) | consistent |
| `csprite` (ResourceManager\csprite.cpp) | guard | guard | resrce.h, CSpriteFrame.h, CSprite.h | shared `/YXstring` | stream reach from the game project (guard in the game, none in the editors) | consistent |
| `cspriteframe` (ResourceManager\cspriteframe.cpp) | `kGeneralRLEOpaqueRunCode`, ..., guard | `kGeneralRLEOpaqueRunCode`, ..., guard | no header code | forced `<string>`, `<iostream.h>` | stream reach and ten compiler numbers from the game project; the header is unknown | consistent |
| `cursor` (Game\cursor.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | struct.h, terrain.h, game.h, hero.h, CSprite.h, bitmap16.h, remote.h, netmsg.h, MapCell.h, TextResource.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `customcampaign` (Game\customcampaign.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, hero.h, CustomCampaign.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `customcampaignwindow` (Game\customcampaignwindow.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | no module | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `dialogbox` (Game\dialogbox.cpp) | guard | guard | no header code | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `diff` (Game\diff.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `dimensiondoorwindow` (Game\dimensiondoorwindow.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `dpnetwin` (Game\dpnetwin.cpp) | guard | guard | no module | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `drawing` (Game\drawing.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, struct.h, Army.h, HexCell.h, CombatControlSubWindow.h, CSpriteFrame.h, CSprite.h, remote.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `dxplay` (Game\dxplay.cpp) | guard | guard | objbase.h, dxplay.h, array.h | precompile through `objbase.h` | GUID comparisons delayed until 0x50f700 and 0x50f730 | inferred |
| `error` (Game\error.cpp) | guard | guard | no module | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `event_record` (Game\event_record.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, event_record.h, game.h, netmsg.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `events` (Game\events.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, MapCell.h, Game.h, netmsg.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `exec` (Game\exec.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `findpath` (Game\findpath.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, hero.h, CmbtMgr.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `fly` (Game\fly.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | no header code | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `font` (ResourceManager\font.cpp) | guard | guard | no header code | shared `/YXstring` | stream reach from the game project (guard in the game, none in the editors) | consistent |
| `forcefeedback` (Game\ForceFeedback.cpp) | guard, `g_enclosureRects` | guard, `g_enclosureRects` | no module | shared `/YXstring` | [four static handles](#the-forcefeedback-initializer) give the observed guard order | inferred |
| `game` (Game\game.cpp) | 10 masks, `g_randomTownNamePickers`, guard (code first) | 10 masks, `g_randomTownNamePickers`, guard (code first) | terrain.h, includes.h, MapCell.h, Hero.h, Town.h, VictoryLossConditions.h, CustomCampaign.h, Game.h, AdventureMapWindow.h, netmsg.h, timer.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `gamecontext` (ResourceManager\gamecontext.cpp) | `g_installedGameContext`, ..., guard | `g_installedGameContext`, ..., guard | no module | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `gametypewindow` (Game\gametypewindow.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `genericresource` (ResourceManager\genericresource.cpp) | guard | guard | no header code | shared `/YXstring` | stream reach from the game project (guard in the game, none in the editors) | consistent |
| `global` (Game\global.cpp) | 10 masks, `GlobalTimer`, ..., guard (code first) | 10 masks, `GlobalTimer`, ..., guard (code first) | terrain.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `gzfile` (Game\gzfile.cpp) | nothing | nothing | no module | no `terrain.h` | [English SoD puts the base destructor after `write`](#the-gzip-file-destructor) | consistent with `/YX` |
| `gzinflatebuf` (Game\gzinflatebuf.cpp) | guard | guard | no module | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `hero` (Game\hero.cpp) | 10 masks, `holding_artifact`, guard (code first) | 10 masks, `holding_artifact`, guard (code first) | terrain.h, Hero.h, CustomCampaign.h, netmsg.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `herodefs` (Game\HeroDefs.cpp) | guard | guard | no header code | forced `<string>`, `<iostream.h>` | ten (or sixteen) compiler numbers from the game project | consistent |
| `hexcell` (Game\hexcell.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | no header code | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `hillfortwindow` (Game\hillfortwindow.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, HillFortWindow.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `hiscore` (Game\hiscore.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, TextWdgt.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `iconwdgt` (Game\iconwdgt.cpp) | guard | guard | resrce.h, csprite.h | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `initialize` (Game\initialize.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `inputmgr` (Game\inputmgr.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `kb` (Game\kb.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, MouseMgr.h, SoundMgr.h, CustomCampaign.h, netmsg.h, remote.h, timer.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `kbwin` (Game\kbwin.cpp) | guard | guard | terrain.h | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `levelupwindow` (Game\levelupwindow.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `lodfile` (ResourceManager\lodfile.cpp) | guard | guard | no header code | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `mainmenu` (Game\mainmenu.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `mapcell` (Game\mapcell.cpp) | 10 masks, `InvalidPlacementList`, guard (code first) | 10 masks, `InvalidPlacementList`, guard (code first) | terrain.h, MapCell.h, Hero.h, game.h, seerhut.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `misc` (Game\misc.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, includes.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `monframeinfo` (Game\monframeinfo.cpp) | guard | guard | no header code | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `mousemgr` (Game\mousemgr.cpp) | guard | guard | kfuncs.h, MouseMgr.h, WinGraph.h | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `multiplayerwindow` (Game\multiplayerwindow.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, dxplay.h, MultiPlayerWindow.h, remote.h, array.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `netmsg` (Game\netmsg.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | no module | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `newgame` (Game\newgame.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `objecttype` (Game\ObjectType.cpp) | 10 masks, iostream, iostream, `kSlotDirtTraits`, ..., guard (code behind functions) | 10 masks, iostream, iostream, `kSlotDirtTraits`, ..., guard (code behind functions) | no module | `/YX`; `terrain.h` direct | precompiled, `terrain.h` inside | proven |
| `overview` (Game\overview.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, Hero.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `palette` (ResourceManager\palette.cpp) | guard | guard | no header code | shared `/YXstring` | stream reach from the game project (guard in the game, none in the editors) | consistent |
| `path` (Game\path.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | no header code | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `philai` (Game\philai.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, hero.h, ai_player.h, ai_spellvalue.h, FindPath.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `profile` (Game\profile.cpp) | `g_profileMarkers`, guard | `g_profileMarkers`, guard | no module | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `puzzlewindow` (Game\puzzlewindow.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `questlogwindow` (Game\questlogwindow.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `quickherowindow` (Game\quickherowindow.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `quickinfowindow` (Game\quickinfowindow.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | no header code | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `quicktownwindow` (Game\quicktownwindow.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `rmg` (Game\random_map.cpp) | 10 masks, `g_rmgDirections`, ..., guard (code behind functions) | 10 masks, `g_rmgDirections`, ..., guard (code behind functions) | no module | `/YX`; `terrain.h` via rmg.h | precompiled, `terrain.h` inside | proven |
| `random_object_placer` (Editor\random_object_placer.cpp) | 10 masks, guard (code behind functions) | 10 masks, guard (code behind functions) | no module | `/YX`; `terrain.h` via rmg.h | precompiled, `terrain.h` inside (SoD: masks in the template tail); Complete keeps no function | consistent |
| `recruit` (Game\recruit.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `remote` (Game\Remote.cpp) | 10 masks, `chatMan`, ..., guard (code first) | 10 masks, `chatMan`, ..., guard (code first) | terrain.h, struct.h, netmsg.h, dxplay.h, remote.h, array.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `resource` (ResourceManager\resource.cpp) | guard | guard | no header code | shared `/YXstring` | stream reach from the game project (guard in the game, none in the editors) | consistent |
| `resourcedisplay` (Game\resourcedisplay.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `resourcemanager` (ResourceManager\resourcemanager.cpp) | `g_resourceLodArchives`, ..., guard | `g_resourceLodArchives`, ..., guard | resrce.h, Palette.h, Bitmap24.h, Bitmap16.h, CSprite.h | precompile before the archive declarations | `hex` and `setf` delayed until 0x643660 and 0x643690 | inferred |
| `rmg_river` (Game\rmg_river.cpp) | 10 masks, `g_rmgRiverPatterns`, guard (code behind functions) | 10 masks, `g_rmgRiverPatterns`, guard (code behind functions) | no module | `/YX`; `terrain.h` direct | precompiled, `terrain.h` inside | proven |
| `rmg_road` (Game\rmg_road.cpp) | 10 masks, `g_rmgRoadPatterns`, guard (code behind functions) | 10 masks, `g_rmgRoadPatterns`, guard (code behind functions) | no module | `/YX`; `terrain.h` direct | precompiled, `terrain.h` inside | proven |
| `rmg_support` (Game\LinePlacement.cpp) | guard | guard | no module | `/YX`, no `terrain.h` | the cell constructors follow the shape calculation | consistent |
| `rmg_voronoi` (Game\rmg_voronoi.cpp) | 10 masks, guard (code behind functions) | 10 masks, guard (code behind functions) | no module | `/YX`; `terrain.h` via rmg.h | precompiled, `terrain.h` inside | proven |
| `sacrifice_window` (Game\sacrifice_window.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, Widget.h, slider.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `sample` (ResourceManager\sample.cpp) | guard | guard | no header code | shared `/YXstring` | stream reach from the game project (guard in the game, none in the editors) | consistent |
| `scenarioinfo` (Game\scenarioinfo.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `search` (Game\search.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, game.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `seerhut` (Game\seerhut.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `seerhuttext` (Game\seerhuttext.cpp) | `g_seerHutTextColumns`, ..., guard | `g_seerHutTextColumns`, ..., guard | no module | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `singleselectionpopups` (Game\singleselectionpopups.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, singleselectionpopups.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `singleselectionwindow` (Game\singleselectionwindow.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, struct.h, TextWdgt.h, game.h, dxplay.h, remote.h, SingleSelectionWindow.h, Button.h, u2dvers.h, array.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `slider` (Game\slider.cpp) | guard | guard | no header code | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `smackmgr` (Game\smackmgr.cpp) | guard | guard | no header code | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `soundmgr` (Game\soundmgr.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `spellbookwindow` (Game\spellbookwindow.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, SpellbookWindow.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `spelldefs` (Game\SpellDefs.cpp) | guard | guard | no header code | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `spells` (Game\spells.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, Army.h, hero.h, CmbtMgr.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `strip` (Game\strip.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `subwindow` (Game\subwindow.cpp) | guard | guard | no header code | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `swapmgr` (Game\swapmgr.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, basemgr.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `systemoptionswindow` (Game\systemoptionswindow.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `rmg_terrain` (Game\TerrainPlacement.cpp) | 10 masks, `s_kGroundShapeMap`, ..., guard (code behind functions) | 10 masks, `s_kGroundShapeMap`, ..., guard (code behind functions) | no module | `/YX`; `terrain.h` direct | precompiled, `terrain.h` inside | proven |
| `text` (Game\text.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, TextResource.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `textntry` (Game\textntry.cpp) | guard | guard | no header code | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `textresource` (ResourceManager\textresource.cpp) | guard | guard | no header code | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `textscroller` (Game\textscroller.cpp) | guard | guard | no module | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `textwdgt` (Game\textwdgt.cpp) | guard | guard | TextWdgt.h | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `tiles` (Game\tiles.cpp) | `akAdjOffset` | `akAdjOffset` | no module | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `town` (Game\town.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, Town.h, TownMgr.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `towngatewindow` (Game\towngatewindow.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h, game.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `townmgr` (Game\townmgr.cpp) | 10 masks, `g_guildBestCreatureStacks`, ..., guard (code first) | 10 masks, `g_guildBestCreatureStacks`, ..., guard (code first) | terrain.h, town.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `tradpost` (Game\tradpost.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `u2dvers` (Game\u2dvers.cpp) | guard | guard | no header code | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `university_window` (Game\university_window.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `unnamed_59b2c0` (Game\unnamed_59b2c0.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | no module | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `victorylossconditions` (Game\victorylossconditions.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `viewarmywindow` (Game\viewarmywindow.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `viewwrld` (Game\viewwrld.cpp) | 10 masks, guard (code first) | 10 masks, guard (code first) | terrain.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
| `widget` (Game\widget.cpp) | guard | guard | no header code | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `window` (Game\window.cpp) | guard | guard | no header code | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `winfile` (Game\winfile.cpp) | guard | guard | winfile.h | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `wingraph` (Game\WINGRAPH.CPP) | `InitWin`, guard | `InitWin`, guard | terrain.h | no `terrain.h` | none visible; a prefix without bodies cannot be seen | unknown |
| `winmgr` (Game\winmgr.cpp) | 10 masks, `ScreenLimits`, ..., guard (code first) | 10 masks, `ScreenLimits`, ..., guard (code first) | terrain.h, Bitmap816.h | `terrain.h` direct | `terrain.h` read outside any precompiled part, ahead of every other initializer | proven |
