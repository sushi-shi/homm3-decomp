# Anonymous-namespace names

VC6 names an anonymous namespace `?%<path><number>@`. The name appears in
decorated symbols and in RTTI type descriptors, e.g.
`.?AVt_initialize_failure@t_initializer@?%C:\Dev\Heroes 3 Exp 2\Game\ForceFeedback.cpp210603558@@`.
The number is neither a checksum of the source text nor of its timestamp.

## Mechanism

Measured with the pinned VC6 SP3 `CL.EXE` under Wine and libfaketime (frozen
clock, `FAKETIME_DONT_FAKE_MONOTONIC=1`):

- `<path>` is the source path exactly as spelled on the `CL` command line. A
  relative argument gives a relative path.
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
editor's 17. For the others the retail image holds neither the number nor
the file name, so their second cannot be recovered from it; no image byte
holds their names either.

The tables are also the record of the original file names. Five differ from
ours: `Editor\Map Editor.cpp` (unit `MapEditor`), `CampaignEditor\Campaign
Editor.cpp` (`CampaignEditor`), `Editor\ObjectType.cpp` (`objecttype`),
`Editor\TerrainPlacement.cpp` (`rmg_terrain`) and
`Libraries\ResourceManager\ResourceManager.cpp` (`resourcemanager`).
`TownTypeTraits.cpp` was compiled once per editor, from `Editor\` and from
`CampaignEditor\`. The game holds two more paths as `__FILE__` strings,
`C:\Dev\Heroes 3 Exp 2\Game\Remote.cpp` (0x682bb8) and
`C:\Dev\Heroes 3 Exp 2\Game\WINGRAPH.CPP` (0x68c87c); `src/remote.cpp` and `src/wingraph.cpp`
spell those paths as literals, so those bytes already agree and those units
are not compiled from the retail path.

Older editor builds decode the same way. SoD 3.0 shows several incremental build
sessions between 1999-09 and 2000-02-29. Buka's SP5 rebuild compiled every
unit on 2003-02-27.

## Compiling as retail

A unit with a row is compiled from retail's path at retail's second
(`homm3.build.configure` passes `--retail-source` and `--compiled` to
`homm3.core.cc_wrap`):

- The path must be the one CL opens: the spelling reaches the name only as
  the command-line argument. `C:` is the Wine prefix's `drive_c`, so the
  wrapper makes `C:\Dev\Heroes 3 Exp 2\Editor\MapDoc.cpp` a symbolic link to
  `src/editor/MapDoc.cpp` under `$WINEPREFIX/dosdevices/c:` before each such
  compile and checks afterwards that it still names that source. Nothing in
  our tree is renamed.
- The clock is frozen for the Wine process alone, with libfaketime as
  `homm3.build.link` freezes LINK (`HOMM3_FAKETIME_LIB` from the build shell).
- The staged directory holds the source alone. Every `#include` of ours
  resolves through `INCLUDE` (no header sits beside a source), so the
  directory of the source is never the one that answers; the wrapper refuses
  a source that includes a file beside itself.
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
- the ORDER of the object's contents (next section);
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
| `h3ccmped` | 3,340 | 443 | `EditStartingBonusDlg`'s `.rdata` order (397) and `g_context0Sprites` (46) |

(The count without rows moves with the checkout's path length, since a
longer scope runs further past retail's descriptor: the states banked before,
from another tree and earlier sources, were 15,518 and 3,295.)
`data-unplaced` falls from 3,117 to 2,862 in the map editor: twelve RTTI
records and three vtables of anonymous classes are now found by name.

## Order follows the length of path strings

The spelling of the source path also changes the order in which an object
emits its COMDATs (functions, RTTI records) and lays out its statics in
`.bss`/`.data`; the bytes of each stay the same. Measured on
`GUIGameObject.cpp` (2,383 sections, 1,060 of them functions), sections
paired by the symbols they define, `moved` = at another section index:

| Compared with the retail spelling at the retail second | moved (functions) |
| --- | --- |
| the same spelling one second, or one day, later (10-digit numbers again) | 0 |
| the same spelling at a second whose number has 9 digits | 694 (417) |
| `C:\Dev\Heroes 4 Exp 2\Editor\...`, 9-digit number | 694 (417) |
| `C:\Dev\Heroes 4 Exp 2\Editor\...`, 10-digit number | 0 |
| an unrelated directory of the same length, 10-digit number | 0 |
| `C:\D\GUIGameObject.cpp` | 724 (439) |
| the checkout spelling (`Z:\home\...`, 54 characters) | 723 (438) |
| the retail spelling, `include/` reached under a longer directory name | 724 (439) |

With the checkout spelling, two compiles one second apart (a 10-digit and a
9-digit number) differ in 616 sections (377 functions).

Units without an anonymous namespace reorder too: of six sampled
(`Army`, `ArmyDlg`, `BlackBox`, `Monster`, `MapFrameWnd`, `EditArtifactDlg`)
`ArmyDlg` and `MapFrameWnd` emit their RTTI groups in another order from the
retail spelling (35 and 33 sections moved, no function), are unchanged by a
`C:` spelling as long as the checkout's or by another directory of the same
length, and move again (20 and 25 sections) when only the include
directory's name is longer.

So it is not the name that orders. Content never matters and length always
does: the length of the source path, of the number's digits (through every
name of the namespace) and of the include directories. That is the
signature of an order taken from where the compiler's allocations fall, not
of a sort or hash over decorated names. Consequences:

- An object's COMDAT and static order is a property of the tree's location.
  Two worktrees at paths of different length give different orders for the
  same sources, and with them different `code-order`, `bss-layout` and
  ICF-representative counts in `link-diff`. An anonymous-namespace unit not in the
  tables also changes order from one compile to the next, whenever the
  number's digit count changes.
- Giving one path retail's spelling does not give retail's order. The
  compiler held retail's header paths too (`Editor\*.h` beside the sources,
  the Visual Studio and MFC include directories), and none of ours has
  those lengths. `GUIGameObject`'s 334 placed function COMDATs are no nearer
  retail's order from the retail spelling (longest run in retail order 141,
  adjacent pairs 224) than from the checkout spelling (136, 228) or the
  other variants above (141 to 157, 223 to 233). Over the images, the
  type-descriptor order gains a little (longest run in retail order 608 to
  611 of 686 in the map editor, 259 to 262 of 270 in the campaign editor)
  and `code-order` moves both ways (519 to 534, 159 to 157).
- Extending the tables to every unit would therefore fix no order. A
  reproducible order needs every path the compiler sees to have a fixed
  length (the tree presented to Wine under one fixed drive and directory);
  retail's order needs retail's lengths for all of them.
