# Anonymous-namespace names

VC6 names an anonymous namespace `?%<path><number>@`. The name appears in
decorated symbols and in RTTI type descriptors, e.g.
`.?AVt_initialize_failure@t_initializer@?%C:\Dev\Heroes 3 Exp 2\Game\ForceFeedback.cpp210603558@@`.
The number is neither a checksum of the source text nor of its timestamp.

## Mechanism

Measured with the pinned VC6 SP3 `CL.EXE` under Wine and libfaketime (frozen
clock, `FAKETIME_DONT_FAKE_MONOTONIC=1`):

- Without `/FC`, the path keeps the spelling on the CL command line.
  A relative argument gives a relative path. For `/ZI` the path can
  change case after the seed is computed (see below).
- The number depends only on that spelling and on the compiler's wall clock,
  at one-second resolution. File contents and modification time do not change it.
  The same path and the same frozen second always give the same number.
- The front end seeds the CRT generator and prints two draws:

  ```
  seed   = time(NULL) ^ (crc32(path) ^ 0xffffffff)   # zlib CRC-32, no final xor
  srand(seed); r1 = rand(); r2 = rand()              # MSVC LCG 214013/2531011
  number = "%d%d" % (r2, r1)
  ```

  This was verified on five controlled compiles, two paths and three frozen
  seconds. Bit 31 of the seed does not affect the draws.
  `homm3.core.retail_source.number` is this generator; it reproduces all 32
  retail numbers below.

## Recovering retail compile times

The decimal concatenation is ambiguous only at its split point. For each split,
`r1` and `r2` determine the generator state up to bit 31. Inverting the LCG gives
the seed, and XOR with the path term gives `time(NULL)`. Only one candidate
falls in a plausible build window (`homm3.core.retail_source.seconds`;
`python3 -m homm3.core.retail_source --recover` lists an image's scopes with
their seconds between 1999 and 2003).

| Image | Unit | Compiled (UTC) |
| --- | --- | --- |
| `HEROES3.EXE` | `Game\ForceFeedback.cpp` | 2000-09-01 01:26:05 |
| `h3maped.exe`, `h3ccmped.exe` | `Libraries\ResourceManager\ResourceManager.cpp` | 2000-09-01 01:35:26 (one object, linked into both) |
| `h3maped.exe` | 24 `Editor\*.cpp` units | 2000-09-01 01:35:47 – 01:41:53 |
| `h3ccmped.exe` | 6 `CampaignEditor\*.cpp` units | 2000-09-01 01:43:22 – 01:44:09 |

The reviewed record, unit by unit, is `config/retail/source-paths.tsv` (the
game) and `config/retail/<image>/source-paths.tsv`: the retail path, the
second, the number and the address of a retail type descriptor that holds
the name. `python3 -m homm3.core.retail_source` checks a table against its
image: every row proven at its address, every scope in the image in a row.

The image holds a scope only where an object emitted a type descriptor for a
class of the namespace: RTTI under `/GR` (the editors), or a thrown type (the
game's `t_initialize_failure`). That is 1 of the game's 11 units whose source
has an anonymous namespace, 25 of the map editor's 57 and 7 of the campaign
editor's 17. For the others the retail image lacks a namespace string
from which to read the file name and recover the second directly. The
placement of statics can still constrain both inputs.

The tables are also the record of the original file names. Five differ from
ours: `Editor\Map Editor.cpp` (unit `MapEditor`), `CampaignEditor\Campaign
Editor.cpp` (`CampaignEditor`), `Editor\ObjectType.cpp` (`objecttype`),
`Editor\TerrainPlacement.cpp` (`rmg_terrain`) and
`Libraries\ResourceManager\ResourceManager.cpp` (`resourcemanager`).
`TownTypeTraits.cpp` was compiled once per editor, from `Editor\` and from
`CampaignEditor\`. The game holds two more paths as `__FILE__` strings,
`C:\Dev\Heroes 3 Exp 2\Game\Remote.cpp` (0x682bb8) and
`C:\Dev\Heroes 3 Exp 2\Game\WINGRAPH.CPP` (0x68c87c); `src/Game/remote.cpp` and
`src/Game/wingraph.cpp` pass `__FILE__`, and both units are compiled from those
spellings (compile-paths.tsv), so the strings are retail's in each build.

The Chinese SoD 3.1 `/Od` game was compiled from `D:\Source_Code\Game\`
(`D:\Source_Code\Game\Remote.cpp`, `WINGRAPH.CPP` and the type descriptor
of `t_initialize_failure` with `ForceFeedback.cpp3179019771`) during a
rebuild shortly before its link (2000-07-18 06:03:59 UTC). For the other
scopes, each known decorated name places a jump in a narrow hash interval.
Trying the compile seconds in the rebuild window against several jumps of
one class recovers both its time and the case VC6 emitted.

### Which source path survives `/ZI`

The VC6 driver passes `-FC` to C1XX with `/ZI`. Compiling an absolute
path from scratch or creating an automatic precompiled header (`/YX`)
folds the path to lower case for `__FILE__` and anonymous namespaces.
Reading a shared precompiled header with either `/YX` or `/Yu` preserves
the command-line case in both. The seed **always uses the original argument** in these
compiles. For example, `ObjectType.cpp` at 05:48:45 UTC gives 666525781.
The jumps for the three slot traits agree on
`?%d:\source_code\game\objecttype.cpp666525781@`, even though the seed
used `D:\Source_Code\Game\ObjectType.cpp`.

The two groups in [the SoD compile paths](../../config/od_compile_paths.tsv)
agree with the split inferred independently from header emission order.

| Compiler input | Evidence in Chinese SoD |
| --- | --- |
| Shared header | The three sets of `TAutoStrPtr` methods in CreatureType, HeroDefs and SpellDefs, the campaign stream adapter, the text scroller's slider, the ForceFeedback descriptor at 0x807a78 and the file names at 0x7c9208 and 0x7d23d8 all preserve case. |
| Fresh automatic header | The terrain and object traits, the four line helpers, the random object placer's three destructor names and the two resource file adapters use lower case after seeding. |

AdventureMapWindow comes first in the response file and builds the
shared file with `/YXstring`. The consumers use the same setting and
compiler database. Explicit `/Yustring` preserves the case too, but
[changes the order of the terrain masks](data-layout.md#automatic-header-reuse-in-chinese-sod-31).

The campaign object constrains the contents of the prefix. VC6 emits
`std::_Fputc` at 0x4f8880 before `char_traits<char>::not_eof` at
0x4f88c0. With only `<new>` precompiled the pair reverses. Precompiling
through `<string>` and reading `<fstream>` before the game headers restores
both positions. Reusing the file also preserves the spelling in all
five `TStreamBufFile` names. Creating it here would fold them to lower case.

The creator and exact prefix remain inferred. In both games only
`gzfile` and `tiles` lack the stream guard. These files precompile
their own leading includes. The three literal path spellings survive
alongside the 64 extra bytes in the debug frames and the eleven line
variables in WINGRAPH.CPP.
Ordinary `/Zi` loses both. The times are specific to this build, so
Complete uses its own paths and clock.

Mac RTTI at data+0x5dbfc names `@unnamed@text_scroller_cpp@::type_text_slider`.
The Chinese build preserves `D:\Source_Code\Game\text_scroller.cpp` with
scope number 51729518 at 05:51:06 UTC. The constructor at 0x6c85a0
fits bucket 1779, both deleting names at 0x6c8610 fit 1927 and 5735,
the destructor at 0x6c8660 fits 3557 and the state-change hook at
0x6c8690 fits 3920. All the scroller's uses of its slider go through
the public `slider` interface after construction.

Chinese SoD's `SortMaps` at 0x67b160 calls six `std::sort` instances at
0x688930–0x688a70. Each predicate accounts for its constructor, call
operator and eight algorithm instances. Excluding the entire window
module from the anchors, all 60 names fit the jump table with
`?%D:\Source_Code\Game\SingleSelectionWindow.cpp2986513053@`
(05:50:26 UTC). Lowercasing the path or letting `customcampaign.h`
introduce the first anonymous namespace loses all 60 matches.

For example, the `f_victory_compare(bool)` constructor at 0x67b5a0 gives
bucket 6488 in the range 6487–6488. An unsigned byte gives 6339.
Its call operator at 0x68acd0 gives 3168 in the range 3167–3168.
Making the operator `const` gives 3323. Using `struct` for the six
predicate classes loses all 48 algorithm matches. These observations
recover the Chinese scope. Complete's compile time remains unknown.

Older editor builds decode the same way. SoD 3.0 shows several incremental build
sessions between 1999-09 and 2000-02-29. Buka's SP5 rebuild compiled every
unit on 2003-02-27.

## Compiling as retail

A unit with a row is compiled from retail's path at retail's second
(`homm3.build.configure` passes `--retail-source` and `--compiled` to
`homm3.core.cc_wrap`; units without a row get a fixed spelling and second the
same way, see [Order and static layout](#order-and-static-layout)):

- The path must be the one CL opens: the spelling reaches the name only as
  the command-line argument. `C:` is the Wine prefix's `drive_c`, so the
  wrapper makes `C:\Dev\Heroes 3 Exp 2\Editor\MapDoc.cpp` a symbolic link to
  `src/Editor/MapDoc.cpp` under `$WINEPREFIX/dosdevices/c:` before each such
  compile and checks afterwards that it still names that source. Nothing in
  our tree is renamed.
- The clock is frozen for the Wine process alone, with libfaketime as
  `homm3.build.link` freezes LINK (`HOMM3_FAKETIME_LIB` from the build shell).
- The staged directory holds the source alone. Every `#include` of ours
  resolves through `INCLUDE` (no header sits beside a source), so the
  directory of the source is never the one that answers; the wrapper refuses
  a source that includes a file beside itself. The include directories have
  fixed spellings of their own (`config/retail/include-paths.tsv`).
- `/Fo` and the per-object `.pch` keep their checkout paths; neither is
  recorded in the object.
- The compile receipt records the path and second, so a changed row
  recompiles its unit.

What the path and second change in the object (measured: every unit of the
three tables compiled both ways and compared section by section, sections
paired by the symbols they define):

- every name with the scope (symbols, and the type-descriptor strings, which
  are image bytes): all 174 + 41 + 1 descriptor strings of the candidates'
  objects occur byte for byte in the retail images;
- the `.file` symbol and `__FILE__`, which are the command-line spelling, and
  the COFF header's `TimeDateStamp`, which is the frozen second: the object
  is the same file on every compile;
- the ORDER of the object's contents ([emission order](emission-order.md));
- no code: all 6,488 function sections of the map editor's 25 units, and the
  game's 141 in `forcefeedback`, are byte-identical with equal relocation
  targets, and no function's score moves (`build --fast` of the 25 and the 7
  units: no MAX change beyond rename resets).

The label join (`homm3.retail_labels.source.own_anonymous_scope`) accepts a
scope whose path is the unit's row, since retail's file name need not be the
unit's name.

Measured in one tree (the units rebuilt with and without their rows, each
candidate linked and compared, `homm3 --image KEY verify link-diff`):

| Image | `data` without rows | with rows | what remains |
| --- | --- | --- | --- |
| `h3maped` | 14,084 | 3,377 | 14 rows, none in an anonymous namespace |
| `h3ccmped` | 3,340 | 443 | `EditStartingBonusDlg`'s `.rdata` order (397) and `g_roeSpriteArchives` (46) |

(The count without rows moves with the checkout's path length, since a
longer scope runs further past retail's descriptor: the states banked before,
from another tree and earlier sources, were 15,518 and 3,295.)
`data-unplaced` falls from 3,117 to 2,862 in the map editor: twelve RTTI
records and three vtables of anonymous classes are now found by name.

## Order and static layout

The path and the second decide more than the names:

- An object's RTTI groups and its end-of-unit per-class function batches
  come in an order the front end takes from heap addresses, and those move
  with the length of every string it stored earlier: the source path, the
  paths of the headers it opened, the digits of the number.
  [Emission order](emission-order.md) has the mechanism and the measurements
  (it replaces the table that stood here: `GUIGameObject.cpp` has 694 to 724
  of 2,383 sections at another place between spellings of different length,
  and none between two spellings of one length).
- A `.bss` layout follows the content of the decorated names
  ([data layout](data-layout.md)), so the statics of an anonymous namespace
  move whenever its number changes: with the compile second and with the
  path.

Both are why every unit, not only the 32 with a proven row, is compiled from
a fixed spelling at a frozen second. A unit whose retail directory is known
takes it (`config/retail/[<image>/]compile-paths.tsv`), any other is
presented as the checkout under `C:\Dev\Heroes 3 Exp 2\`. The clock
defaults to 2000-09-01T00:00:00Z. The optional `compiled` column records
inferred seconds in the same format as the proven ones.

### The game copies of the shared resources and the obstacle tool

The game compiles the resource sources in its alphabetical object list.
The two editors link a separate copy from the ResourceManager library. The Chinese
game's jumps identify `Game\ResourceManager.cpp` and
`Game\random_object_placer.cpp`. Its campaign editor has
`ResourceManager\ResourceManager.cpp` in the same file adapter descriptors.
The Complete editors prove `Libraries\ResourceManager\ResourceManager.cpp`
and `Editor\random_object_placer.cpp`. In the Complete game the corresponding
paths under `Game` are inferred. Dreamcast keeps fourteen resource file
stems together with the other game sources. The context unit's file name
is still provisional. Its startup routines place it between inputmgr and kb.

The Chinese game groups its private archive and cache data between BlueMask
at 0x82bec0 and BlueShift at 0x82cbf0. In Complete these data fall between
RedShift at 0x69d868 and RedMask at 0x69e598. The game spelling with the
default reproducible second hashes to bucket 158, inside the Complete
interval 154–183. There is no unique time. Even within the inferred
random_map to SpellDefs window ten seconds work. The separate editor's
name hashes to 203, outside the interval.

Both the default and an estimate of 01:28:50 UTC give identical unmodified
LINK output. All sixteen path trials preserve the order, sizes and
relocation counts of the game's code contributions. The anonymous names
change in the two units. No time is assigned to either unit on this evidence.

### What retail's order of such statics can and cannot confirm

Retail's `.bss` order of a unit's anonymous-namespace statics is evidence
about the path and the compile second together, never about the path
alone: the order follows the decorated names, and those hold both (the path
as spelled, and the number drawn from the second and the path's CRC).

Measured 2026-12-04 on the editors' units that have an anonymous namespace
and no proven row (they are compiled from the tree spelling at the frozen
second). Each was compiled under three spellings of its source and linked;
`homm3 --image <image> verify link-diff --detail bss-misplaced` (then `--detail bss-layout`) counts the
symbols of an object's `.bss` that retail orders differently.

| Spelling | Map editor: artifact, creaturetype, herodefs, spelldefs, rmg | Campaign editor: artifact, creaturetype, herodefs, spelldefs, Player, GameResource, PrimarySkillTraits, SkillMasteryTraits |
| --- | --- | --- |
| the tree's, flat (`...\src\artifact.cpp`, `...\src\editor\Player.cpp`) | 5/6, 3/4, 7/8, 3/4, 14/16 | 6/7, 3/4, 7/8, 3/4, 1/4, 2/3, 2/3, 1/3 |
| the tree's, in project folders (`...\src\Game\artifact.cpp`, `...\src\Editor\rmg.cpp`) | 5/6, 3/4, 7/8, 2/4, 14/16 | 6/7, 3/4, 7/8, 1/4, 3/4, 2/3, 2/3, 2/3 |
| retail's directories, tree file names (`Game\artifact.cpp`, `Editor\rmg.cpp`, `CampaignEditor\Player.cpp`) | 5/6, 0/4, 7/8, 2/4, 14/16 | 6/7, 3/4, 7/8, 3/4, 1/4, 2/3, 2/3, 2/3 |
| retail's directories, original-cased names (`Game\Artifact.cpp`, `Game\CreatureType.cpp`, `Game\HeroDefs.cpp`, `Game\SpellDefs.cpp`, `Editor\Player.cpp`) | 5/6, 3/4, 7/8, 3/4, 14/16 | 6/7, 3/4, 7/8, 3/4, 1/4, 2/3, 2/3, 2/3 |

Every spelling gives another pseudo-random order, none retail's, and the
differences between them are one to three symbols either way. The one unit
that comes out in retail's order (the map editor's `creaturetype` under
`Game\creaturetype.cpp`, four statics) does not under the same spelling in
the campaign editor, whose retail object was compiled at another second:
chance, not confirmation. The gated regions do not see any of this:
uninitialized data has no bytes, so `data`, `data-unplaced` and
`bss-conflicts` are the same under all four spellings (map editor 18, 4, 0;
campaign editor 0, 0, 0), as are `code-order`, `code-exact` and
`code-unplaced`.

So a candidate path for such a unit cannot be tested without its second.
Recovering both from the order would be a search over the numbers a second
can give (about 2^30) at one compile each, and nothing short of an image
string holding the name (the 32 proven rows) fixes the second. The spelling
of these units is therefore a convention, and the tree's is used.

The second alone is a smaller search when the directory is proven and the
batch is known (2026-12-06). The map model's sources that compile without
the precompiled header (docs/reference/editor-link.md) lie in the second,
alphabetical batch, between ToolkitBase (01:39:21) and VictoryCondition
(01:41:53), and their neighbours' proven seconds leave a window of a few
seconds to about eighty. Within it only some seconds put the unit's
anonymous-namespace statics in retail's .bss order, scored offline from one
`verify bss-order --unit` listing (the number substituted into every
decorated name, the walk's keys recomputed). The sequence that results is
alphabetical: Generator 01:39:54, Hero 01:40:04, MapEditorText 01:40:30,
ObjectSpecializations 01:40:39, ObjectSprites 01:40:41 (the only fitting
second before ObjectType's proven 01:40:42), ObjectTypeTable 01:40:43, and
Tile 01:41:49 (alone between TerrainPlacement 01:41:45 and TownTypeTraits
01:41:52). The `compiled` column of `config/retail/h3maped/compile-paths.tsv`
freezes those units there and states the alternatives; the seconds stay
inferred, since several fit where the window is wide, and no image byte
holds the numbers. bss-misplaced 1,147 -> 1,135 (ObjectTypeTable 6 -> 0,
ObjectSprites 9 -> 5), no MAX change.

### ObjectType in the game

**Proven.** The map editor preserves `Editor\ObjectType.cpp` and
3104028164 at 0x58d0d8, fixing its second at 01:40:42 UTC. Loki also
names the file and its anonymous `getImageNameSet`. The game retains
`Game\ForceFeedback.cpp` at 01:26:05. The two editors share a
ResourceManager object compiled at 01:35:26. These times are all on
September 1, 2000.

**Reconstructed.** Assume the game compiled ObjectType in the same
alphabetical run after ForceFeedback, before the editor library build.
For each second in the inclusive interval, substitute the namespace
generated for each of `Game\ObjectType.cpp` and `Editor\ObjectType.cpp`
under the common project root. Compare the C1XX file-scope buckets for
the namespace itself and the local registry in the game object.

| Evidence in the game | Required bucket | Result at 01:27:51 |
| --- | --- | --- |
| Palette at 0x69cac8 after dirt and before snow | 243 to 262 | 247 |
| Registry at 0x69cb80 after sand | 991 or higher | 1019 |
| Initialization guard at 0x69cb64 between swamp and subterranean | 528 to 794 | 531 |

Even allowing ties, the first two conditions leave only
`Game\ObjectType.cpp` at 01:27:51, number 1691927503. That pair
predicts the third row using the existing `$S58` guard. The game has
no surviving RTTI string here. The interval assumes a common build,
and the registry key depends on the inferred local `imageNameSet`.
The second belongs in `compile-paths.tsv`. A different batch or
better name evidence would warrant revisiting it.

### Creature and spell strings in the game

Loki's map editor retains the filenames `CreatureType.cpp` and
`SpellDefs.cpp`. Both loaders use their own anonymous `TAutoStrPtr`.
Its qualified name enters each array's key. The guard keys depend
on the loader signatures and counters and stay fixed when the
compile time changes.

**Provisional.** To choose among possible seconds, take the
alphabetical game link order as a proxy for compilation order.
ForceFeedback and ObjectType are 29 objects and 106 seconds apart.
At this mean rate CreatureType, 20 objects before ForceFeedback,
falls near 01:24:52. SpellDefs, 33 objects after ObjectType, falls
near 01:29:52. Individual compile times will vary.

| File in Game | Nearest second giving strict retail order | Namespace number | File-scope buckets in retail order |
| --- | --- | --- | --- |
| CreatureType.cpp | 01:25:05 | 827721169 | ability 655, name 692, guard 971, plural 972 |
| SpellDefs.cpp | 01:29:48 | 1897028519 | name 499, guard 599, abbreviation 721, description 823 |

CreatureType also admits 01:25:23 and 01:23:47. For SpellDefs
there are 19 possibilities after ObjectType and before the editors'
ResourceManager, including 01:29:20 and 01:31:03. These estimates
depend on the ObjectType reconstruction, the present guard numbers
(`$S19` and `$S14`) and the spelling of the locals. No seconds were
selected by comparing executable similarity. The folded destructor
at 0x47b7b0 still comes from CreatureType.

### The two spreadsheet buffers in Artifact.cpp

**Proven.** Loki retains the file name and the private
`aArtifactSlotTraitsImp`, also named by Dreamcast. All three Windows
images have two different 8-byte owners. The game teardown at 0x44d360
reads the traits buffer at 0x694c90, and 0x44d340 reads the slot buffer
at 0x694c98. The editors reverse the two buffers in memory. In all three
images the traits loader registers cleanup first. The unoptimized SoD
loader releases the second spreadsheet before computing its success
result, just as it releases the first before processing the recipes.

**Reconstructed.** The 288-byte recipe table, 4,608-byte traits array
and 152-byte slot array stay together in that order. All three move
as a group relative to the masks and the buffers. The group is private
to the file. Other units use the published pointer at 0x660b6c for
recipes and the two array references at 0x660b64 and 0x660b68 for
traits. They use the 60-byte mask table directly. The guard follows
those masks immediately, occupying one byte before the next aligned
object. The twelve recipe rows also supply the width of the offered
combinations bitset in a saved game.

**Provisional.** `aArtifactTraitsImp` follows the surviving slot-array
name. `kCombinationArtifacts` is the const recipe array and
`aArtifactSlotMasks` names the public array of masks. The three
namespace keys are 69, 73 and 173. Both spreadsheet blocks use
`pAutoStringBuffer`, following the loaders that call their owner
`pAutoTextBuf`. The two VC6 scopes are 7 and 43 (`?CL@`). The same
source gives the following file-scope keys, ordered by address.

| Image | Provisional UTC second | Ordered groups |
| --- | --- | --- |
| Game | 01:23:23 | masks 99, guard 255, tables 611, traits text 734, slot text 860 |
| Map editor | 01:39:39 | tables 88, masks 99, guard 695, slot text 717, traits text 806 |
| Campaign editor | 01:43:15 | masks 99, guard 695, slot text 717, tables 771, traits text 806 |

These are estimates for `Game\Artifact.cpp` on September 1. In the
game the closest second to the alphabetical estimate of 01:23:24
is 01:23:23. In the map model's batch, 01:39:22, :39 and :50 fall
between ToolkitBase and Generator. The middle candidate leaves time
for earlier and later files. In the campaign editor's assumed
01:43:12 to 01:43:21 interval before Campaign, only :15 works with
these spellings. Neither the scope numbers nor the spelling of an
inferred name are independent evidence for a timestamp.

### HeroDefs.cpp

**Proven.** Loki names `HeroDefs.cpp` and the three loaders. Dreamcast
records an `aNameAutoStrs` in each and an `aDescAutoStrs` in the
secondary-skill loader. The four arrays carry the anonymous namespace
of `TAutoStrPtr` in their decorated names. Each loader tests one
guard, independent of the namespace. Follow the three loaders' code
references to recover the order of the four arrays, the three guards
and the secondary-skill table in each Windows build.

**Reconstructed.** Use the directory each build's RTTI gives for its
own project. In particular Buka 2003 calls its map editor directory
`MapEditor`. Its counterpart in Complete is `Editor`. Keep the same
class, filenames and function signatures, with the game's fastcall
and the editors' cdecl. Use the VC6 counter of the shared source
with [the game's stream headers](runtime-link.md) only in the game.
The first guard is the hero guard, followed by class and skill at
increments of two. The key order below follows addresses.

| Project and UTC time on 2000-09-01 | Namespace number | First guard | Keys in memory order |
| --- | --- | --- | --- |
| Game 01:26:44 | 141693291 | 24 | skill names 55, skill guard 244, hero guard 630, class guard 745, descriptions 746, table 789, hero names 832, class names 858 |
| Editor 01:40:07 | 3255024078 | 14 | descriptions 167, class guard 406, skill names 458, skill guard 788, table 789, hero names 810, class names 899, hero guard 995 |
| CampaignEditor 01:43:30 | 2026929585 | 14 | skill names 145, class guard 406, class names 467, hero names 517, skill guard 788, table 789, descriptions 969, hero guard 995 |

To infer the directory and time without guessing the table's spelling,
omit the table. Walk the seconds between the two named anchors in each
editor and compare the other seven keys. The anchors' RTTI names
supply their paths and clocks independently. The following times
fall at a consistent point in each project's alphabetical batch.

| Windows build | Seconds from Campaign to TownTypeTraits | HeroDefs after Campaign | Seconds from ToolkitBase to ObjectType | HeroDefs after ToolkitBase |
| --- | ---: | ---: | ---: | ---: |
| Complete | 12 | 8 | 81 | 46 |
| Buka SoD 2000 | 20 | 14 | separate batches | unknown |
| German SoD 2000 | 35 | 24 | 185 | 103 |
| French SoD | 30 | 21 | same anchors as German | 103 |
| CD Projekt 2002 | 3 | 2 | 24 | 13 |
| Buka 2003 | 15 | 10 | 89 | 51 |

For the last map editor, +11 and +16 also work. The German, Polish and
Complete results favor +51. Using `Game\HeroDefs.cpp` for the editors
gave a possible +55 in Complete's map editor but could not reproduce
the series. Moving the class to a `struct` is unnecessary.

**Provisional.** Reinsert the table. The editors put it after the
skill guard (788). The Buka SoD 2000 campaign editor puts it before
the class names (803). Excluding ties leaves 789 through 802.
`aSecSkillTable` (789) uses the array prefix of the loaders and the
`SecSkill` stem of `eSecSkillPathfinding` and `kNumSecSkills`.
`SSkillTable` (801) would work too. The earlier hypothesis
`aSSkillTraitsStorage` (828) fails in two editors and
`aSSkillTraitsImp` (716) would precede the guard. Only the name
`akSSkillTraits` of the public const reference is proven.

The three other games below independently permit the same storage
key. Each time is relative to that build's `Game\ForceFeedback.cpp`
RTTI clock. With the guards at 24, 26, 28 the order is as follows.

| Windows build | Offset | Keys in memory order | Table VA |
| --- | ---: | --- | --- |
| Buka SoD 2000 | +71 s | 229, 229, 244, 415, 630, 707, 745, 789 | 0x698020 |
| CD Projekt SoD 2002 | +91 s | 14, 244, 512, 627, 630, 745, 789, 965 | 0x69bed0 |
| Buka 2003 | +150 s | 179, 244, 541, 613, 630, 745, 773, 789 | 0x69c748 |

In the first row the descriptions precede the class names (0x697b98
and 0x697ce8), as reverse insertion predicts for the tie. The game
keys alone also allow guard 30 and the editors' keys allow 20.

#### The adjacent creature and spell loaders

**Provisional.** Use the same project-local paths and Loki spellings
for `CreatureType.cpp` and `SpellDefs.cpp`. In the campaign editor
the earlier estimates for the game directory put CreatureType after
HeroDefs and SpellDefs after TownTypeTraits. The three project-local
compiles at 01:43:27, :30 and :33 fit between Campaign (:22) and
TownTypeTraits (:34), in alphabetical order. In the map editor the
estimates put CreatureType between Artifact and Generator and SpellDefs
between SeersHut and TerrainPlacement. The anchors and inferred seconds
have different status in the manifests.

| Project | CreatureType, guard 19 | SpellDefs, guard 14 |
| --- | --- | --- |
| Editor | 01:39:47 plural, ability, name, guard | 01:41:43 guard, name, descriptions, abbreviation |
| CampaignEditor | 01:43:27 name, plural, ability, guard | 01:43:33 guard, abbreviation, descriptions, name |

These shorter lists admit several seconds. The other five campaign
editors admit the same SpellDefs path between HeroDefs and TownTypeTraits
(inclusive). The CreatureType evidence is weaker. The German and Buka
2003 campaign editors do not reproduce the CreatureType order with
this path and the current names before their inferred HeroDefs times.

### AdvObjectTypeTraits.cpp

**Proven.** Loki exports the qualified name of
`aAdvObjectTypeTraitsImp` in the anonymous namespace of
`AdvObjectTypeTraits.cpp`. The Windows game links it between advmgr
and advspells. Consumers read the pointer at 0x660428.

**Provisional.** The local `pAutoNameBuf` follows the campaign loaders'
`pAutoTextBuf`. It has key 1 in the game and 561 in the map editor.
In the game the order is buffer, guard (48), rows (618). In the
editor it is rows (420), buffer, guard (626). The game time 01:22:55
comes from the same rate estimate as CreatureType. The editor time
01:39:32 is one possible compile between ToolkitBase and Artifact.
Many times place the group correctly. The order constrains the
local spelling more strongly than the time.

### random_map.cpp

**Proven.** Both executables put the generator between a Q source and
`random_object_placer.cpp`. The latter name survives in the editor.
Editor and Mac RTTI name `type_random_map` and `type_random_map_generator`.
The game saves `random_map_%i.h3m`. The eight neighbour vectors and
four shipyard vectors occupy consecutive addresses between the Lava
and Rock masks in both images. The two initializers in the game are
at 0x530da0 and 0x541910, far apart in the same object.

**Reconstructed.** The vectors belong to one file-private group.
Their existing names have keys 110 and 156 within the namespace.
Its file-scope key must lie between 30 and 206. The generator is
11 objects after ObjectType on the game link line. At the rate used
above its estimated compile time is 01:28:31 UTC.

**Provisional.** `random_map.cpp` uses the stem of the map class,
sorts into both gaps and follows the neighbouring file's spelling.
The longer `random_map_generator.cpp` also sorts there, but gives no
namespace in the required interval between the editor's two observed
times. The evidence assumes compilation in alphabetical order.

| Source directory | UTC time on September 1 | Namespace number | File key |
| --- | --- | --- | --- |
| Game | 01:28:34 | 2340927647 | 112 |
| Editor | 01:40:51 | 2987127697 | 154 |

The game second is the closest to the estimate. The editor second
is the only one strictly inside the interval from QuestLocation
(01:40:48) to random_object_placer (01:40:52). Both endpoints would
also work if the files shared a second.

#### The four river deltas

The water wheel calls two searches. The second (0x548df0 in the game,
0x4abd5f in the editor) connects the river to an outlet. The search
can stop at the coast, a map edge or a previously marked river cell.
The four vectors translate an outlet into the delta object's position
for each cardinal approach. Only their initializer writes them.

**Reconstructed.** With the declaration order of the Complete generator
VC6 numbers the local static guard `$S65` in scope `?CF@` in the game and
editor. The allocation failure declarations bring in one more compiler
symbol before the river function. The earlier order gave `$S64` and the
provisional `finishWaterPathToMouth` placed that guard at key 896. With
the extra symbol its key is 821, ahead of the Water mask.

**Provisional.** The protected `routeRiverBedTowardExit` follows the path
from the water wheel towards the outlet. Its decorated name gives
bucket 6751 in the Chinese SoD jump table (0x61dfa0, slot 9992,
buckets 6747 through 6751). In Complete it places the guard between
Water and Grass (832 < 875 < 952). The four `deltaObjectOffsets` give
the displacement for the delta object. The array falls between Dirt
and Snow (243 < 256 < 262). These names satisfy all three constraints.
Neither spelling is established by a native symbol.

### TerrainPlacement.cpp

**Proven.** The Windows editor records `Editor\TerrainPlacement.cpp`
at 01:41:45 UTC with namespace number 1837512156. Loki preserves
the filename, the trait class names and `TRockTraits::_s_kGroundShapeMap`.
The editor puts that table between the dirt and rough traits. The
corresponding keys are 152, 189 and 205.

**Reconstructed.** In the game the traits start at 0x6a3d88, after
the lava mask and before the rock mask. The namespace needs a key
between 30 and 206. The rock table at 0x6a4158 follows the snow
traits and precedes the sand traits, constraining its key within
that namespace to the interval between 22 and 86.

#### Reflections and the diagonal probes

**Proven.** Loki's file-local `computeGroundShape`, `isOutsideDiag`
and `isInsideDiag` use the anonymous namespace's `TTransType`,
`TGroundShape` and `TFlippedState`. The two diagonal tests take a
flipped state by value in Loki. SoD 3.1 passes its address at 0x6c02eb.
At 0x6bee7e the caller passes two addresses to the selector and takes
the ground shape in EAX. In the Complete editor the three guard tests
are at 0x4bb07c, 0x4bcba0 and 0x4bcd49. The stores that follow identify
arrays of 8, 64 and 32 bytes respectively.

**Reconstructed.** The private implementation class follows the same
pattern as `TGameMap::_TImpl` and `TGameMap::TLayer::_TImpl` in Loki.
In `TTerrainPlacementOp::_TImpl` the two probes are private const
members. Both take a point and flipped state by const reference. The
selector is a private static member taking a const reference to eight
transitions and a pointer to the output flip. These choices enter the
decorated names of both the arrays and their guards. Loki's free-function
form does not fit the Complete editor's order: as `computeGroundShape` in
the anonymous namespace the guard and array take keys 703 and 798, and as
a file-static function 145 and 633. In both forms the array follows the
traits (567), where the map editor places it ahead of them.

Each editor's RTTI gives its own path and namespace number. Start at the
constructor for `TNormalTerrainTypeTraits` (0x4ba868 in Complete). The
ten preceding initializers store the masks in terrain ID order. Use the
destinations of those stores to locate the fixed keys 30, 206, 243, 262,
467, 528, 794, 832, 952 and 991 in memory. Identify each guard by its
test and each table by the lowest store in its initializer. The first
store can have a nonzero offset.

The columns give the VC6 file-scope keys. Each pair is guard / array.
Sorting by key together with the masks predicts every position in all
six editors. The German and French executables share a namespace number
and order and count once.

| Image | Namespace number | Traits | `_computeGroundShape` | `_isOutsideDiag` | `_isInsideDiag` |
| --- | ---: | ---: | ---: | ---: | ---: |
| Complete editor | 1837512156 | 567 | 140 / 234 | 542 / 197 | 129 / 638 |
| SoD 3.0 editor | 1257830485 | 378 | 286 / 119 | 833 / 912 | 956 / 746 |
| Buka SoD 2000 | 2385216037 | 403 | 499 / 944 | 443 / 513 | 378 / 814 |
| German SoD 2000 | 1464730228 | 76 | 742 / 20 | 1000 / 452 | 41 / 909 |
| CD Projekt 2002 | 2548212396 | 444 | 157 / 942 | 33 / 253 | 277 / 427 |
| Buka 2003 | 2280312411 | 798 | 714 / 417 | 112 / 774 | 947 / 650 |
| Complete game | 1558926156 | 173 | 464 / 986 | 368 / 352 | 136 / 166 |

The guards are `$S102`, `$S104` and `$S106` in source order. The
corresponding const arrays are `akFlipped[4]`, `aakDiagOffset[4][2]`
and `akDiagOffset[4]`. The prefix distinguishes a single offset from a
pair for each reflection. Direct construction of the four flips and
the default flip agrees with the calls at 0x6bbe40 and 0x6bc801 in
SoD 3.1. The const table allows both builds to use those direct calls.

**Game clock.** The earlier estimate of 01:30:34 UTC considered only
the two trait constraints. Keep the provisional path
`C:\Dev\Heroes 3 Exp 2\Game\TerrainPlacement.cpp` and the compiler's
`/Gr` convention for the static selector. Of the 3,600 seconds from
01:00:00 through 01:59:59 UTC on September 1, 2000, only 01:31:05
satisfies both trait constraints and the order of the two diagonal
tables and guards. This gives the rock table key 36. The selector guard
then falls between 368 and Rough (467), and its array between Grass
(952) and Sand (991). Those two predictions did not enter the clock
selection. The second is reconstructed conditional on the path and
source declarations. The retail image has no timestamp for this object.
