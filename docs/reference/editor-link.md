# The editors' retail link lines

Both editors match their GOG executables byte for byte with the
[forced link](#the-forced-link-2026-12-19). LINK chooses a different
layout on its own. See [the final map editor comparison](#map-editor-byte-match)
for the commands and the last two source changes.

`homm3 --image h3ccmped build` and `homm3 --image h3maped build` link each
editor as retail was linked (homm3.build.link) and compare the candidate with
retail contribution by contribution (`homm3 --image KEY verify link-diff`).
Each image's line is the reviewed table `config/retail/<image>/link-line.tsv`;
its object order is derived from the objects themselves like the game's
(homm3.build.link_order, the image's placements standing in for VA() claims),
and the units a `library` key names in `config/units.<image>.toml` are
archived as libraries. This file records how the line was read from the
retail executables.

## What the executables say

Both editors were linked by LINK 6.00 at base 0x400000 for the Windows
subsystem, with characteristics 0x10f, no post-link edits (every import
descriptor's timestamp is 0, there is no load-configuration directory) and
the header TimeDateStamps 0x39b53878 (h3ccmped) and 0x39b53731 (h3maped),
which the candidate takes from the retail image through LINK's frozen clock.

They link MFC 4.2 statically: NAFXCW.LIB (the SP3 build, whose members
`config/retail/<image>/runtime-contributions.tsv` verifies) and its static
CTL3D32S.LIB, with LIBCMT and LIBCPMT. Every import is a system DLL, in
the order VERSION, KERNEL32, USER32, GDI32, comdlg32, WINSPOOL.DRV,
ADVAPI32, SHELL32, COMCTL32, oledlg, ole32, OLEPRO32, OLEAUT32: VERSION and
then `afx.h`'s `#pragma comment(lib)` order. No vendor import library and no
`/ENTRY` are needed.

## Reading the library line from `.text`

MFC puts its own code in `.text$AFX_*` sections, which LINK sorts after the
plain `.text` of every input. The plain `.text` is laid out object by object
in command-line order, then library member by member in LOAD order: LINK
searches its library list in order, and repeats the whole list (a pass) while
a search still resolves something; each member's code goes where it loaded.
Read that way, the retail campaign editor's plain `.text` is

| Retail | Contents | Read as |
| --- | --- | --- |
| 0x401000.. | the objects | object order: homm3.build.link_order |
| 0x436f20..0x43e884 | NAFXCW members' plain code (`AfxGetMainWnd`, monitor stubs, exception constructors) | `nafxcw.lib` searched first |
| 0x43e8c0 | three VERSION import thunks | `version.lib` next |
| 0x43e8e0..0x443db0 | zlib, in pull order (deflate, crc32, inflate, zutil, adler32, trees, infblock, infcodes, inftrees, infutil, inffast) | `zlib.lib` |
| 0x444170..0x44c7f0 | the Libraries archive | `Libraries.lib` |
| 0x44c800 | zlib's `uncompr`, in the same search | the Libraries archive also holds zlib's members |
| 0x44c890.. | LIBCPMT, LIBCMT, import thunks, CTL3D32S | the default libraries, pass 1 |
| 0x462ab7 | NAFXCW `appmodul` (`_WinMain@16`, first wanted by LIBCMT's `wincrt0`) | pass 2 |
| 0x462b30..0x463d50 | victor | pass 2: searched before the Libraries members that call it loaded |

The map editor's (h3maped) plain `.text` has the same shape: NAFXCW's plain
members up to 0x4d53bd, the VERSION thunks at 0x4d53be, zlib from 0x4d53d0,
the Libraries archive with `uncompr` (0x4e5ba0) after it, LIBCMT, LIBCPMT,
CTL3D32S, then pass 2: NAFXCW's `appmodul`, victor (0x4fbdd0) and sixteen
LIBCMT members victor needs (0x4fd070..).

So the line is `nafxcw.lib version.lib victor.lib zlib.lib Libraries.lib`
before the default libraries, with zlib's members archived into
Libraries.lib as well: an explicit `nafxcw.lib` (the documented cure for
MFC's `operator new` clash with LIBCMT: MFC's `afxmem` copy is the one both
editors use) and VERSION in the project's library list, and the three
library projects as dependencies, Libraries depending on zlib. victor's
position between NAFXCW and the Libraries archive is all the layout fixes;
the order of the empty searches is not observable.

`/OPT:REF` (Libraries members such as `csprite` and `sample` load and leave
no code) and `/NODEFAULTLIB:LIBC` (the `/ML` zlib and victor objects) are
kept from the game's line.

## Differences that are object content, not the line

- The campaign editor's default libraries run LIBCPMT before LIBCMT, the
  map editor's LIBCMT before LIBCPMT: the first object's `.drectve` decides.
  The map editor's first object includes `afx.h` first (`nafxcw`, `libcmt`,
  ...), the campaign editor's first object named `libcpmt` first (it reached
  `<yvals.h>` before any MFC header, or included none). `Army.cpp` now
  omits MFC. Its `.drectve` names `libcpmt`, `LIBCMT`, then `OLDNAMES`. A diagnostic
  link with a first object whose `.drectve` names `libcpmt` first gives
  retail's plain `.text` order exactly (LIBCPMT, LIBCMT, imports, CTL3D32S,
  `appmodul`, victor) and lowers code-order from 165 to 151.
- Both editors link with no unresolved symbol. `creaturetype.cpp` defines
  `gDwellingType` and `g_creatureGenerator1Types` in all three images, as
  retail places them. `akMapFileVersion` is an object of its own in both
  editors (`src/Editor/MapFileVersion.cpp`, name inferred): h3maped
  0x541460 between RandomGeneratorPropsDlg and ResourcePropsGeneralPage,
  h3ccmped 0x48a0a0 between NewCampaignDlg and ScenarioPropsCrossoverPage,
  where the campaign editor never reads it. With it each editor's Rich
  header has retail's count of C2 8447 C++ objects (h3ccmped 154; the
  campaign editor's `rich` 2 -> 1). It reads only the precompiled header:
  retail runs no initializer for it, and `<string>` would add one.
- `gzfile` is a map-editor object although none of its code survives.
  `rmg`'s `TRandomMapRequest::generate`, a `/Gy` COMDAT that `/OPT:REF`
  drops because the editor never calls it, references `TGzFile`'s
  constructor and destructor, and LINK resolves every symbol before it
  discards COMDATs. Those bodies reference `gzopen`, `gzread`, `gzwrite`
  and `gzclose`, which load zlib's `gzio`. All of gzio's functions are
  dropped, but its non-COMDAT `gz_magic {0x1f, 0x8b}` stays, unreferenced,
  at `.data` 0x5947ac. That is between `inflate`'s messages and `zutil`'s
  `z_errmsg`, so gzio loaded in the first `zlib.lib` search, right after
  `inflate`. Only a `gzopen` left unresolved by the objects does that. As
  a Libraries member, gzfile loads after `zlib.lib`'s search, and its gzio
  data follows the Libraries members' data instead. A relink with gzfile
  after `gzinflatebuf` (`GzBuf.cpp`, the same `codec` pair, compiled with
  its profile; `config/retail/h3maped/link-order.tsv`) resolves `TGzFile`
  and puts `gz_magic` at retail's place. The code and vtable-slot counts
  move by tens to hundreds of bytes in either direction with the profile
  and placement, because the inputs change which identical body ICF keeps,
  so those counts do not decide the placement.
- The `<string>` guard under `/O1` is two sections: 25 bytes ending
  `jmp`, padded to 32, and the 12-byte `atexit` registration it jumps to.
  The editors' census (`config/retail/<image>/functions.tsv`) counts both
  as one 44-byte function (0x401ea0 in h3ccmped). The destructor it
  registers is the one-byte `ret` that ICF folds with every other empty
  function; retail kept the first object's copy (h3ccmped 0x401ed0,
  h3maped 0x45f6da), the candidate another object's, and `link-diff` reads
  a fold through every name at its address.

## Initializers per object (2026-12-03)

`homm3 --image KEY verify link-diff --detail initializers --detail
initializer-list` lists the entries of each image's initializer table that
have no counterpart in the other image; a retail entry is located between the
functions around it. Three compiler facts read the table
(`build/editor-link/exp/` holds the probes):

- `<istream>` is what brings the `std::ctype<wchar_t>::id` guard: its
  non-template inline `ws(basic_istream<wchar_t>&)` instantiates the class.
  `<string>`, `<bitset>`, `<iostream>`, `<fstream>` and `<sstream>` include
  it; `<vector>`, `<memory>`, `<stdexcept>` and `<ostream>` do not. An object
  that reaches several such templates runs ONE function with a block per
  guard (GameMap.cpp's 105 bytes at h3maped 0x4390f0 are four).
- `<iostream>` adds two more initializers at the include point, each a
  constructor call and an `atexit` registration: `ios_base::Init _Ios_init`
  and `_Winit _Wios_init`, two adjacent one-byte objects. Under `/O2` each is
  a 10-byte `call`/`jmp` thunk, under `/O1` 22 bytes.
- One declaration is one initializer function, however many declarators it
  has: `T* A::a = x, * A::b = y;` is a single 21-byte function, two
  declarations are two of 11 bytes.

What the lists said, and what was done:

Campaign editor:

- The functionless object at 0x403280, between `artifact` (guard 0x403250)
  and `Campaign Editor.cpp` (0x4032b0), is the 16-bit palette source
  (`src/Editor/T16bppPalette.cpp`). The objects are in alphabetical order of
  their sources; the map editor's object of `T16bppPalette::rgbToEntry`
  (0x40657e) sits in the same slot, between `ArtifactsDlg` and `BlackBox`,
  and runs a guard (0x4065a0) that the candidate lacked. The source includes
  `stdafx.h`; the campaign editor compiles it too, where nothing calls its one
  function and `/OPT:REF` leaves the guard
  (`config/retail/h3ccmped/link-order.tsv`).
- The two `call`/`jmp` initializers at 0x410810 and 0x410850 are
  `<iostream>`'s pair, and they OPEN `CampaignDoc`: they follow `Campaign`'s
  guard (0x4107e0, the last entry of an object) in the table and in the code
  and precede `CampaignDoc`'s first function (0x410890). `CampaignDoc.cpp`
  includes `<iostream>`, `Campaign.cpp` does not. With that the LIBCPMT
  members load in retail's order as well (`string`, `locale0`, `locale`,
  `iostream`, `wiostrea`, `strstrea`, `wlocale`, `xlocale`): the first
  reference to `iostream.obj` comes from the later object.
- `NewCampaignDlg` ran a guard that retail's object lacks (its last function
  ends at 0x42988e and `Player`'s first starts at 0x429890). Every object that
  reads `stdafx.h` runs one: an all-units build of the map editor with
  `<string>` and `<bitset>` taken out of `stdafx.h` took the guard from 17
  objects that have it in retail (`ToolkitBase`, `GameMapMask`, `DIBSection`,
  `MemoryDC`, the toolkits, ..., whose sources read nothing else that reaches
  `<istream>`). In the campaign editor `stdafx.h` holds MFC only (next
  section), so `NewCampaignDlg.cpp` reads it like every source and only
  leaves out `CampaignEditor/common.h` and `Campaign.h`, which reach
  `<string>`; it takes the campaign version enumerations from
  `CampaignEditor/CampaignVersion.h` (a name of this tree; the original
  header is unknown).
- `artifact`'s two table thunks follow `makeArtifactSlotMask` and
  `makeArtifactComponentMask` in retail (0x402490, 0x402770). Giving the
  helpers external linkage restores their ordering in the shared source.
  The campaign object emits the helpers in sections 6 and 56 and the table
  thunks after both.
- `font`, `csprite`, `palette`, `sample`, `resource` and `csequence` each
  have one `<string>` guard in the game and none in either editor. The
  six shared sources take `<string>` from the game compiler profile
  `game_o2_mt_gr_windows_string`. All eighteen objects now have the
  retail guard count. [Compiler evidence](../vc6/runtime-link.md)
- Retail loads `gamecontext` right behind `lodfile` (0x44a660) and ahead of
  `font` and `palette`. Archive members load in the order of the undefined
  symbols of the object that needs them, and an object's undefined symbols
  are in the order its EMITTED code first names them. Retail's
  `resourcemanager` keeps four helpers out of line in definition order right
  behind `add_to_cache` (the Libraries build is `/O2` without `/Ob2`, so only
  `inline` functions expand): `open_lod`, `lookup_sprite_resource`,
  `lookup_bitmap_resource` (the first to name `g_installedGameContext`) and
  `report_missing_resource`, at h3maped 0x4db160, 0x4db220, 0x4db2a0, 0x4db320
  and h3ccmped 0x444670, 0x444730, 0x4447b0 (it never calls the second).
  A `static` function that is called is emitted behind its first caller
  instead. VC6 preserves definition order for the searches and reporter in
  ResourceManager’s anonymous namespace. Mac keeps the first three in the same order.
- `wlocale` and `xlocale` each contribute one initializer (h3ccmped
  0x44f33f and 0x44f360, h3maped 0x4f8422 and 0x4f8443). NAFXCW's
  `app3d` contributes a second one at 0x47d508 and 0x51ac85. The initial
  inventory assigned two of `locale.obj`'s identical 12-byte `atexit`
  registrations to `iostream.obj` and `iomanip.obj`. The corrected member
  chain verifies byte for byte in both editors. [Initializer identities](#the-librarys-own-initializers)

Map editor:

- `<iostream>`'s pair opens `TimedEvent` (0x4c0188, 0x4c01a8) and follows the
  ten masks in `Hero` (0x449fdd, 0x449ffd) and `Town` (0x4c18c4, 0x4c18e4);
  the callees are `ios_base::Init::Init` (0x4f67e9) and `_Winit::_Winit`
  (0x4f722c). The three sources include `<iostream>` behind `terrain.h`.
- `HeroPropsSecSkillsPage` opens with the masks (0x4531d0).
  `HeroPrototypePropsGeneralPage` holds them between `OnPlayer8Check` and
  `_isspace` (0x455b4a..0x455d02): the header that brought them was read at
  that place in the source. Which header of the original that was is unknown;
  the source includes `terrain.h` there.
- `Hero`: `s_akPrimarySkillTraits` and `s_akSkillMasteryTraits` are defined
  by one declaration behind `initialize()` (one initializer, 0x44af3c), so
  the two row types are one type.
- `MapDoc`: `TTheObjectFactory::s_theObjectFactory` is defined ahead of its class's constructor
  (initializer 0x45da96, constructor 0x45dae4). `MiniMapWnd`:
  `s_kClientSize` is defined between the destructor and `clearMap`
  (0x487a9e).
- `T16bppPalette`: as in the campaign editor.
- The guard at 0x43c117, "between `GameMap` and `GameMapMask`", closes a
  separate object: `GameMap.cpp`'s own guards are the four-block function at
  0x4390f0, followed by its deferred template instances up to 0x43acf0; then
  come the map location operators and `TGameMapHeader`'s members in source
  order (0x43acf0..0x43bab6), their template instances and that guard. The
  map editor has a `GameMapHeader.cpp` of its own (alphabetically between
  `GameMap.cpp` and `GameMapMask.cpp`), as the campaign editor has
  (`src/CampaignEditor/GameMapHeader.cpp`): `src/Editor/GameMapHeader.cpp`,
  a unit of its own. The tree had compiled those members inside `GameMap.cpp`
  as `inline` functions to land them behind its guard.
- `MapViewingWnd`, `ResourceQuantitiesDlg` and `VictoryCondition` ran a guard
  that retail's objects lack. As with `NewCampaignDlg`, these three sources do
  not read `stdafx.h` (see there for the all-units measurement):
  `MapViewingWnd.h` brings `<afxwin.h>` itself, `ResourceQuantitiesDlg.cpp`
  includes `<afxwin.h>` and `<afxcmn.h>`, `VictoryCondition.cpp` needs no MFC.
- Retail runs the ten `terrain.h` masks directly before the first function
  of `objecttype` (0x48fde5), `rmg` (0x499bf6) and `rmg_terrain` (0x4ba6b0),
  as well as `rmg_river`, `rmg_road` and `rmg_voronoi`. Each of the six
  compiled objects now has the ten registrations first, from `kDirtMask`
  through `kRockMask`. [Compiler evidence](../vc6/runtime-link.md)
- `artifact`, the Libraries' guards and member order and the library
  initializers are as in the campaign editor.
- The Libraries' `gamecontext`: retail runs its two table initializers at
  0x4e3b70 and 0x4e3b90 (a `jmp` thunk and a body each, 0x4e3b70..0x4e3ca0),
  then holds a lone `ret` on a 16-byte boundary at 0x4e3ca0, then
  `bitset<4>::set` (0x4e3cb0), `_Xran` and the object's guard (0x4e3df0).
  That is one `/O2` object's run of COMDATs in emission order, and the `ret`
  is `detectGameContext`, the image's only caller being `InitInstance`
  (0x45c9d1). It pushes the game directory from +0xc0 and pops the
  argument at 0x45c9dd. [SoD's retained probe](../versions/sod-3.1-chs.md#installed-game-detection)
  establishes the operation. The function follows the two tables.
  The tree had it in a `log.cpp` of its own, linked among the map
  editor's objects, which also kept the two thunks from pairing (an object
  with code at 0x4e3ca0 stood between them and `gamecontext`'s other code).
  `src/ResourceManager/gamecontext.cpp` defines it now; the compiled object has retail's
  order. In the game the body is folded into `textWidget::Dim` (0x5bc690),
  so the game's object only gains the COMDAT.
- `random_object_placer.cpp`: the game links it too, as a compile-only,
  functionless object. The label step had then read it as a shared source
  (whose `VA()` claims are the game's), so the map editor lost its eight
  claims. A source in an image's own tree stays that image's
  (`homm3.retail_labels.source._game_sources`).

### The library's own initializers

Every LIBCPMT member that reaches `<string>` ends with the same initializer
(42 bytes: the `ctype<wchar_t>::id` and `collate<char>::id` guards; 21 bytes
with one guard in `wlocale.obj` and `xlocale.obj`) and one 12-byte `atexit`
registration per guard directly behind it. The bodies are alike in every
member, so only the place says whose a copy is: the initializer follows the
member's last function, the registrations follow the initializer, `ctype`'s
first. Read that way the members are, in both editors, `string`, `locale0`,
`locale`, `iostream`, `wiostrea`, `strstrea`, `wlocale`, `xlocale`
(h3ccmped 0x44c9d2, 0x44d036, 0x44d1c6, 0x44df89, 0x44ed97, 0x44f2fd,
0x44f33f, 0x44f360; h3maped 0x4f5ade .. 0x4f8443); `fiopen.obj` and
`iomanip.obj`, which the reviewed rows had named for some of the
registrations, are not linked. In the campaign editor the two registrations
also differ in what they push (`ctype`'s target folded to 0x401ed0,
`collate`'s to 0x436f44), which agrees with the positions. NAFXCW's
`app3d.obj` runs two initializers (`_afxCtl3dThread`, `_afxCtl3dState`:
thunk, a one-byte constructor call, registration, destructor call, 33 bytes
each). `config/retail/<image>/runtime-contributions.tsv` holds a row for
every one of these sections, and `homm3 --image KEY verify library-code`
proves each (h3ccmped 2,477 of 2,477 contributions, h3maped 2,861 of 2,861).

## The campaign editor's precompiled header (2026-12-04)

The campaign editor is an AppWizard MFC project in its precompiled-header
form: `StdAfx.cpp` (a unit of its own, `compare = false`) creates the header
with `/Yc`, and the project's sources read it with `/Yu"stdafx.h"`
(`ccmped_o2_gr_windows_yc`/`_yu` in `config/units.h3ccmped.toml`; `cc_wrap`
gives both the header's one `.pch` file and `configure` builds every reader
behind the creator). `stdafx.h` holds exactly AppWizard's MFC block; what the
sources share beyond it (`<memory>`, `<string>`, `<vector>`, `using namespace
std`, `exceptions.h`, `ubyte`/`uword`) is `CampaignEditor/common.h`, read
right behind it, which is an INFERRED choice: the original name, and whether
it was one header, are unknown. The block is shared because the sources' own
headers (and the map editor's headers they read) spell the library's names
without `std::` and use the sized integer names, so nearly every source needs
all of it.

How it was decided: each campaign editor object's code order against
retail's addresses of the same names inside the object's retail range
(named sections out of place by longest increasing subsequence; the count
includes order breaks that no header model moves, so only differences between
models count). Scratch compiles, `build/editor-link/s7/` of lane E.

| object | no PCH | `/YX`, one `.pch` in build order | `/Yu`, whole old `stdafx.h` | `/Yu`, MFC | `/Yu`, MFC + `<vector>` | `/Yu`, `<vector>` + MFC |
| --- | --- | --- | --- | --- | --- | --- |
| `CampaignEditor` | 5 | 19 | 10 | 5 | 0 | 10 |
| `Campaign` | 40 | 74 | 42 | 40 | 40 | - |
| `CampaignDoc` | 4 | 11 | 8 | 5 | 3 | 5 |
| `CampaignMapWnd` | 0 | 2 (bytes) | 2 (bytes) | 0 | 1 | 2 (bytes) |
| `CampaignPropsDlg` | 4 | 0 | 0 | 0 | 0 (tail) | 0 |
| `EditCrossoverScenarioOptionDlg` | 0 | 2 | 2 | 0 | 2 | 0 |
| `EditStartingBonusDlg` | 5 | 5 | 4 | 5 | 4 | 4 |
| `ScenarioPropsCrossoverPage` | 2 | 0 | 0 | 1 | 0 | 0 |
| `ScenarioPropsProloguePage` | 2 | 3 | 3 | 2 | 2 | 3 |
| `GameMapHeader` | 3 | 4 | 3 | 3 | 3 | - |
| `NewCampaignDlg` | 1 | 0 | - | 0 | 0 | - |

The other objects do not move under any model. "(bytes)":
`TCampaignMapWnd::initialUpdate` (not exact) compiles differently.

- A precompiled MFC is proven where retail defers MFC inline bodies as only
  a precompiled stream does: `CampaignPropsDlg` (the deleting destructors of
  `CStatic`, `CButton`, `CComboBox`, `CEdit`, 0x41c370..0x41c3d0),
  `ScenarioPropsCrossoverPage` (`CCheckListBox`, 0x42aa00), `NewCampaignDlg`
  (`CListBox`, 0x429870, the object's last function).
- The standard library is not precompiled: `std::logic_error`'s and
  `out_of_range`'s constructors follow their callers in
  `EditCrossoverScenarioOptionDlg` (0x41d830 behind the first constructor,
  0x41df70 behind `OnInitDialog`), and `basic_string`'s template tail precedes
  `CampaignPropsDlg`'s trailing initializer; with `<vector>` (or `<string>`)
  in the header both move.
- `/YX` with one `.pch` (Developer Studio's default for a project without
  `/Yc`) gives exactly the per-object result of each source's whole leading
  include block: no source's include list extends the previous source's, so
  every compile writes the file anew. Rejected by `CampaignEditor`,
  `Campaign` and `CampaignDoc`.
- Function bytes: the applied form changes no function's bytes in any object
  (masked at relocations, every object before and after).
- `Campaign.cpp` keeps no precompiled header: retail compiled it (01:43:22)
  and `TownTypeTraits.cpp` (01:43:34) before `Campaign Editor.cpp`
  (01:43:49), which leads the alphabetical link line, so the two had per-file
  settings of their own (Developer Studio compiles one batch per set of
  options); the 15 s before `Campaign Editor.cpp` fits the `/Yc` compile of
  `StdAfx.cpp`. Its object is the same either way. The sources shared with the
  map editor (`DIBSection`, `MemoryDC`, `Player`, the traits, ...) and with
  the game keep their profiles: their objects do not move under any model,
  and they read the map editor's `stdafx.h`. `MemoryDC` is the exception
  (2026-12-07): retail defers `CGdiObject`'s constructor (0x4293e0) to the
  object's closing batch, so the campaign project compiled it against its
  own precompiled header
  ([emission order](../vc6/emission-order.md#inline-bodies-of-a-precompiled-header-2026-12-07)).
- `StdAfx.obj` defines nothing; its link slot (alphabetical, behind
  `spelldefs`) is a reviewed row of `config/retail/h3ccmped/link-order.tsv`.
  It is one of the C++ objects of the Rich header (retail 154 at C2 8447).
- Linked (2026-12-04): code-order 135 -> 131, rich 27 -> 26; code-exact,
  code-unplaced, code-absent, data and imports unchanged.
- `CampaignEditor.cpp` uses three trait table initializers from the editor's
  hero and town units. With their function declarations alone, VC6 emits
  `CWnd::BeginModalState` and `EndModalState` in sections 325 and 327 near
  the object's tail, where retail has them at 0x404cd0 and 0x404ce0.
  Including both class definitions emits them in sections 113 and 115. The
  95 nonempty `.text` sections have the same bytes across both builds.
  The lighter includes also bring `CBitmap::GetRuntimeClass` forward.
  Together these changes reproduce the pull order of all 398 surviving
  named imports in retail's hint/name table. With the class headers,
  `EnableWindow` came early and the six USER32 imports from `wingdi.obj`
  came late. The original location of the three declarations is unknown.
- `CampaignDoc` emits `TStringBuffer`'s destructor before `CFileDialog`'s
  (retail 0x410b70 and 0x410b80) when the definition is in its local
  class. Declaring the inflate buffer classes before the deflated scenario
  map also places their two base-adjusting destructor thunks in retail
  order (0x416e80 and 0x416e90). Together these choices preserve the
  contents of all 241 nonempty `.text` sections.
- Three of `CampaignDoc`'s 120 placed names still fall outside retail
  order. Reading its own header first or giving the included creature
  stack only its creature enumeration leaves `CDocument::IsModified` and
  `SetModifiedFlag` early. Retail's vtable references place the two at
  0x415b90 and 0x415ba0. Its bulk stream writer appears in a group of
  template instantiations at 0x4167b0. A member template taking a typed
  pointer moves the char specialization into that group but ahead of the
  `TArray<unsigned,4>` destructor that precedes it in retail. The four
  surviving calls supply only char buffers.
- `ScenarioPropsCrossoverPage` has one such difference among 16 placed
  names. Retail's `_getCrossover` calls `bitset<145>::_Tidy` at 0x42a37c.
  Both its target (0x42a9d0) and the `CCheckListBox` destructor at 0x42aa00
  are in the object's tail. VC6 emits them in reverse order when the page
  reads its own header first or when it reads the trait tables first.

### The project's `_MBCS` (2026-12-08, lane OT)

Developer Studio's MFC AppWizard writes `/D "WIN32" /D "NDEBUG" /D
"_WINDOWS" /D "_MBCS"` into a new project's release settings, and the
static library it links (`NAFXCW`) is the MBCS build. The campaign editor's
profiles had `NDEBUG` and `_WINDOWS` only. `_MBCS` changes what MFC's and
the run time's headers declare (`<tchar.h>` maps the `_tcs` names to the
`_mbs` functions), so every class the front end makes behind those headers
stands at another heap address, and with it the order of each object's
RTTI groups
([emission order](../vc6/emission-order.md#rtti-groups-the-key-is-the-class-symbol-2026-12-08-lane-ot)).
Added to every `ccmped_*` profile:

- RTTI records out of retail's place: `CampaignDoc` (`TCampaignDocLoadFailure`
  and `TCampaignDocInvalidFileVersion`), `CampaignPropsDlg` (the dialog
  behind `CEdit`, `CComboBox`, `CButton`, `CStatic`),
  `ScenarioPropsCrossoverPage` (`CCheckListBox` ahead of the page) and
  `ScenarioPropsStartingOptionsPage` (the page ahead of `TVisitor`) come out
  in retail's order; `EditStartingBonusDlg`'s `CSpinButtonCtrl` and
  `TStartingBonusCreatureDlg` too. No object that had retail's order lost it.
  Type descriptors out of place 19 -> 6, same-offset bytes `.data` 1,305 ->
  889 and `.rdata` 6,056 -> 5,605 (the two-byte gap at 0x4b785e is gone).
- Function bytes: none changes; `TCampaignMapWnd::initialUpdate` comes out
  with retail's bytes in the build's state (CUR 98.78 -> 100; its MAX was
  already 100), and the `TScenarioPropsSheet` constructor swaps two loads
  (CUR 100 -> 99.98, MAX 100): the handle-state pair data-layout.md names
  for the `csprite.h` statics. `.text` same-offset nonexact bytes 701 -> 10.
- `WIN32` alone changes no object, `/W3` and `/FD` (also AppWizard's) none
  either; they are not added. Writing `stdafx.h` in AppWizard's own form
  (the `AFX_STDAFX_H__<GUID>__INCLUDED_` guard, `#pragma once`, the
  `_AFX_NO_AFXCMN_SUPPORT` test) turns four objects' RTTI orders away from
  retail and fixes none: not applied.
- The map editor does not take it: in 43 of its dialog and window objects
  compiled with `_MBCS` one order comes right (`EditTimedEventSheet`) and
  four go wrong (`ArmyDlg`, `MapFrameWnd`, `ObjectPaletteWnd`, `MapView`).

## The map editor's precompiled header (2026-12-04)

The map editor is the same AppWizard form as the campaign editor:
`src/Editor/StdAfx.cpp` (`compare = false`) creates `Editor/stdafx.h` with
`/Yc`, and the project's sources read it with `/Yu"Editor/stdafx.h"`
(`editor_o1_ob2_gr_windows_yc`/`_yu` in `config/units.h3maped.toml`).
`stdafx.h` holds exactly AppWizard's MFC block; the rest of the old header
(`<bitset>`, `<string>`, `<vector>`, `using namespace std`, `exceptions.h`,
`ubyte`/`uword`/`TColor`) is `Editor/common.h`, read right behind it by every
source and by the eight editor headers that read `stdafx.h`; like the
campaign editor's `common.h` it is an INFERRED choice (original name
unknown). The campaign editor's objects of the shared sources read the same
text in the same order.

Decided as for the campaign editor (scratch compiles of all 164 units of
the editor profiles, lane E's `build/editor-link/s7/pch.py`; named sections
out of place against retail inside each object's range, initializers placed
where `link-diff` pairs them). Scratch totals over the 164 objects, out of
place / initializers misplaced: no precompiled header 625 / 11, `/Yu` with
the MFC block 541 / 7, `/Yu` with the whole old `stdafx.h` 544 / 12 (and
changed function bytes in about 120 objects). The applied build (`/Yc` +
`/Yu`, every object before and after): 625 / 11 to 613 / 12. The objects
that move:

| object | no PCH | `/Yu`, MFC | what retail shows |
| --- | --- | --- | --- |
| `OptionsDlg` | 1 | 0 | `CSliderCtrl` deleting destructor deferred |
| `EditTownEventBuildingsPage` | 1 | 0 | `CTreeCtrl` |
| `EditTownEventCreaturesPage` | 1 | 0 | `CStatic` |
| `ArmyDlg` | 4 | 1 | `CComboBox`, `CEdit`, `CSpinButtonCtrl` |
| `QuestLocationPropsDlg` | 1 | 0 | `CTabCtrl` |
| `AbandonedMinePropsDlg` | 7 | 6 | `CButton` constructor and deleting destructor |
| `MemoryDC` | 2 | 0 | `CDC::BitBlt`, `CDC::SelectObject` |
| `GUIGameObject` | 280 | 278 | (order of the anonymous classes' batches) |

No object moves the other way. Initializers: the trailing one of
`OptionsDlg` and `MapDoc` now precedes the deferred control destructor
(`CSliderCtrl`, `CProgressCtrl`) that retail emits before it, and
`EditTownEventBuildingsPage`'s now follows its `CTreeCtrl` as in retail
(11 to 12). The scratch compiles (`#pragma hdrstop` behind the same block,
one `.pch` per object) also moved `Generator` (15 to 12) and more of
`GUIGameObject` (264); the real `/Yc` header does not, so those batch
orders follow the compiler's allocation history, not the header's content.

- The standard library is not precompiled, and this is shown by bytes: with
  `<string>` or `<vector>` in the header, `std::runtime_error`'s destructor
  (which `exceptions.h` instantiates) compiles to 28 bytes without an
  exception frame; retail's (0x401f42, 0x3d bytes) is the framed form that
  the source's own stream gives. The whole old `stdafx.h`, and `/YX` (which
  precompiles each source's whole leading block), are rejected by the same
  fact.
- Function bytes: no function of any object changes (masked at
  relocations). One is fragile: `TTileHRuler::TTileHRuler` loads the two
  commutative operands of `tm.tmExternalLeading + tm.tmHeight` in the other
  order in the scratch `hdrstop` compile (2 bytes, exact again when spelled
  the other way), but in the order retail has under the real `/Yc` header,
  with the source as it is.
- `Quest`, `QuestLocation`, `SeersHut` and `TownTypeTraits` read `stdafx.h`
  but keep no precompiled header: retail compiled them in the second batch
  (`ObjectType` .. `VictoryCondition`, 01:40:42 .. 01:41:53, after the batch
  ending with `ToolkitBase` at 01:39:21; see below), i.e. with per-file
  settings. Their objects are the same either way. `TownTypeTraits` was in
  the campaign editor's batch without the header too.
- The nine editor sources that read no `stdafx.h` (`Army`,
  `FormattedStdString`, `MapViewingWnd`, `PlayerInfo`, `random_object_placer`,
  `ResourceQuantitiesDlg`, `TeamInfo`, `TilePoint`, `VictoryCondition`) and
  the game-shared sources keep their profiles: no model moves their objects
  (MFC precompiled at the top of `MapViewingWnd` and `ResourceQuantitiesDlg`
  included).
- `StdAfx.obj` defines nothing; its link slot (alphabetical, behind
  `SpellsDlg`) is a reviewed row of `config/retail/h3maped/link-order.tsv`.
- Linked (2026-12-04, the same tree with the 136 readers' objects with and
  without the header): code-order 514 -> 513; imports (408), code-exact,
  code-unplaced, code-absent, data, data-unplaced, initializers and rich
  unchanged. The later correction to `rmg.obj`'s link position restores the
  pull order of all 444 surviving named imports (see below).

### What `.bss` says about the precompiled header (2026-12-06)

An object compiled against a precompiled header (`/Yu`) lays its
uninitialized data out in reverse insertion order; any other compile walks
the front end's symbol table ([data layout](../vc6/data-layout.md), rule 6).
Every object that includes `terrain.h` carries ten masks whose two orders
differ (walk: Lava, Rock, Dirt, Snow, Rough, Swamp, Subterranean, Water,
Grass, Sand; `/Yu`: Rock, Water, Lava, Subterranean, Rough, Swamp, Snow,
Grass, Sand, Dirt), so retail's own `.bss` says, object by object, whether
it read `stdafx.h` precompiled (`homm3 --image <image> verify bss-order
--pch`: the longer of the walk-ordered and the candidate-ordered run among
retail's addresses, object by object).

- Map editor: 120 of the 136 `/Yu` readers show the insertion order. Sixteen
  show the walk and now compile without the precompiled header: `BlackBox`,
  `Event`, `GameMap`, `GameObject`, `Generator`, `Hero`, `LinkableObject`,
  `MapEditorText`, `Monster`, `ObjectSpecializations`, `ObjectSprites`,
  `ObjectTypeTable`, `PannerCtrl`, `QuestGuard`, `Tile`, `Town`. They are the
  map model's sources (no dialog, page, sheet or window but `PannerCtrl`),
  the same family as `Quest`, `QuestLocation`, `SeersHut` and
  `TownTypeTraits` above; the seven from `ObjectSpecializations` on lie in
  the second batch (`ObjectType` .. `VictoryCondition`). `MapEditorText`'s
  927 placed statics follow the walk for 655 (75 in insertion order).
- Campaign editor: `CampaignEditorText` (100 placed, 56 in walk order, 17 in
  insertion order) now compiles without it; `CampaignDoc`, `CampaignEditor`
  and `CampaignMapWnd` show the insertion order.
- Function bytes: no exact function changes (`GameMap`'s and `PannerCtrl`'s
  targets refreshed with `homm3 --image h3maped delink --unit`). Functions
  whose `.bss` references now pair reach 100: the map editor goes from 6,233
  to 6,236 exact (`GameMap`'s `_placeNewObject<TTown>`,
  `_onIdentifiedHeroAdded`, `_writeHeroSettings`, `writeContainer<TRumor>`,
  a `_TImpl` constructor; `Hero`'s `TSecondarySkills::write`, `Monster`'s
  and `Town`'s `write`).

### Can the headers' contents be solved from retail? (2026-12-07, lane OP)

The question: what the original `stdafx.h` files (and the headers every
source read behind them) held, and in what order, solved as one
constraint over all `/Yu` objects (121 map editor, 17 campaign editor).
**Not as a solve: the evidence each object carries does not depend on most
of the unknowns.** What it does decide is below; the trees' `stdafx.h`
(AppWizard's MFC block) and `common.h` files stay as they are.

Why the solve has no data:

- **Guard numbers of `/Yu` objects are unobservable.** A guard is an
  internal symbol, stripped from retail; its number enters no code byte;
  and under `/Yu` `.bss` comes in insertion order, which the name does not
  affect. 0 of the 138 `/Yu` objects yields a `$S` number. (The `$S`
  numbers in `placements.tsv` are the candidate's names given to retail's
  addresses.) The boundary moves the count, though: with `common.h` and
  `terrain.h` moved into the map editor's `stdafx.h`, `MapEditor`'s three
  guards go from `$S322/318/311` to `$S330/326/319` with the same text read
  overall.
- **Guards of the objects compiled without the header see only the total.**
  For a source that reads `stdafx.h` textually, the count does not depend
  on where the boundary is, only on the headers read, and lane OB
  ([data layout](../vc6/data-layout.md), "What takes a counter number")
  measured every share: `Editor/stdafx.h` 198 (without `<afxdtctl.h>` 196,
  without `<afxcmn.h>` 170, `<afxwin.h>` alone 115; this lane's probes:
  `<afxwin.h>` and `<afxext.h>` 163, `<afxdisp.h>` 5 only without
  `<afxdtctl.h>`, which includes it), `common.h` 14, `VC_EXTRALEAN`, `<afxtempl.h>`, `<afxpriv.h>`
  and `resource.h` 0. A guard's walk interval admits 15 to 40 % of the
  numbers around it, and the units that fit at all need +1 or -5
  (GameResource, Player, SkillMasteryTraits) while TownTypeTraits's two
  guards and CampaignEditorText against campaignmovie need different shifts
  inside one source. No MFC variant gives any of them (-2, -7, -28, -35,
  ...), and the map editor's non-precompiled readers with a guard
  (`GameMap` -1/+2, `Tile` -2/+5, `PannerCtrl` -12/+32 at the nearest fits;
  `MapEditorText` none within 80) share no shift within 80 at all. So the
  guards say nothing about the header set beyond OB's open +1.
- **`.bss` separates only headers that define data.** Measured (map editor,
  `MapEditor` and `Options`, then reverted): with `terrain.h` at the end of
  `stdafx.h` the ten masks and their ten initializers leave every `/Yu`
  object and are compiled once into `StdAfx.obj` (720 to 19,180 bytes,
  `.CRT$XCU` included). Retail has its own masks in 92 of the map editor's
  121 `/Yu` objects, none in the other 29 (the toolkits, the timed-event
  and artifact dialogs, the traits units), and nothing in `StdAfx.obj`'s
  slot behind `SpellsDlg` (behind `spelldefs` in the campaign editor). So
  neither precompiled header nor any header common to all sources held
  `terrain.h`, `<iostream>` (its `_Ios_init`) or another header defining an
  object. A header of declarations, inline bodies and templates leaves no
  such trace: MFC with `Editor/common.h` precompiled gives `StdAfx.obj` one
  external symbol, the template initializer of
  `std::ctype<unsigned short>::id`, which the library's other users define
  as well.
- **What remains observable is order and bytes, and it has been read.**
  The MFC block is precompiled (the deferred MFC inline bodies above and in
  the campaign editor's section); the standard library is not (map editor:
  `std::runtime_error`'s destructor loses its frame with `<string>` or
  `<vector>` precompiled; campaign editor: `logic_error`'s and
  `out_of_range`'s constructors, `basic_string`'s tail, `MemoryDC`'s
  `CGdiObject` constructor, which needs `<string>` behind the header and
  not `<bitset>`/`<vector>`). Macro-only headers (`resource.h`) leave
  nothing at all: they take no counter number and define nothing, so where
  they were included is undecidable.

The other builds and ports add no header evidence:

- Every older Windows editor (RoE 1.0..1.2 and their localizations at VC6
  RTM, AB 2.0/2.1, SoD 3.0, German and Russian SoD at SP3, CD Projekt 2002
  and Buka 2003 at SP5) is an optimized release build like Complete
  (18 % of the campaign editors' and 23..25 % of the map editors' direct
  call targets set up a frame, no debug runtime names; the READMEs in
  `homm3-orig/editors/`), stripped, so no object emits extra inline copies
  and their guards are as invisible as retail's. SoD 3.0's and the German
  SoD's `h3ccmped.exe` are Complete's size (1,212,416 bytes) with other
  contents.
- Loki's `h3maped` (g++ 2.95, `-O0`) has its own `stdafx.h`: its GTK+ MFC
  shim, whose `CWnd::MoveWindow` asserts under `__FILE__` "stdafx.h" (66
  copies). Of its 76 `.ctors` entries (the per-object static initializers,
  in link order), 72 construct the ten masks
  (`bitset<10>::operator<<` ten times); the four that do not belong to
  `artifact`, `TilePoint`, ResourceManager's `LODFile` and `CSpriteFrame`,
  and `Player` has none. But Loki's timed-event and artifact dialogs run
  the masks where retail's do not, so the port changed the dialogs'
  includes: it is evidence for what Loki's sources read, not for the
  Windows header.
- Dreamcast's line tables and Mac's per-object initializers cover only the
  game's sources; the shared game sources the editors compile (artifact,
  creaturetype, spelldefs, herodefs, ...) read no `stdafx.h` in either
  editor.

Inferred contents, with what supports each entry:

| entry | map editor | campaign editor | evidence |
| --- | --- | --- | --- |
| MFC (`afxwin`, `afxext`, `afxdisp`, `afxdtctl`, `afxcmn`) in `stdafx.h` | high | high | deferred MFC inline bodies (code order, both editors); the 198 count fits as well as any variant (none fits OB's +1) |
| `VC_EXTRALEAN`, `afxdisp`, `afxdtctl` individually | convention | convention | no counter, data or order effect measured |
| `<string>`, `<vector>`, `<bitset>`/`<memory>`, `exceptions.h` behind the header, not in it | high | high | bytes (runtime_error's frame), library constructors' order, `MemoryDC` |
| `terrain.h` or any data-defining header in a common header | excluded | excluded | per-object masks in 92 of 121 `/Yu` objects, none in 29; empty `StdAfx.obj` |
| `resource.h`, typedef headers (`ubyte`, `uword`, `TColor`) | undecidable | undecidable | no trace by construction |
| one more counter taker reached by the traits units (+1) | open | open | OB's joint fit; no header candidate found |

For the campaign editor's open functions: `Campaign.cpp` and
`CampaignEditorText.cpp` compile without the precompiled header, so only
the text they read counts, not the boundary, and no evidenced header change
touches that text. `TScenario::_TImpl::setMap` (lane OM) and
`TCampaign::_TImpl::importText` get nothing from this: `importText`'s
handle window (-8..+26 handles at the top of the unit) stays where the
present text puts it, and a header edit made only to move it would not be
recovered source.

2026-12-12 (lane FY2): after `_MBCS` the window stood at +5..+7 / +16..+41
and `importText` at 99.99. No header was edited: `Campaign.cpp` reads
`bitset_iterator.h` behind `Campaign.h` (in front of the stream header, as
`GameMapHeader.cpp` does) instead of first among the game headers, which
puts `TImportTextFailure`'s vtable 28 handles lower and the function inside
a -4..+7 window. The include's place leaves no other trace in `Campaign.obj`
(sections, function order and RTTI groups are the same), so the function's
bytes decide it; reading no `stdafx.h` in `Campaign.cpp` (the batch it was
compiled in suggests that) was measured as well: the unit still compiles,
`importText` stays at 99.99 and two more RTTI groups leave retail's order,
so the header stays. One RTTI pair of the object is still not retail's
(`TScenarioStartingOptions` behind `TScenarioOptionsBonus`, a far pair).

2026-12-19: `importText` had been at 99.99 again since 2026-12-14 (header
churn ahead of its handles). On 2026-12-18 `Campaign.cpp` had also begun
reading the game's `campaignmusic.h`, only to spell the constructor's
default cue; nothing shows the original read it. The model reads that
header no more and writes the cue as `0x22`: its 16 handles stood between
`akCampaignMapTraits` and `TImportTextFailure`'s vtable, and without them
`importText` has retail's bytes (-16, i.e. +48 at that point, inside the
+48..+51 window measured on the tree that read it). The same removal puts
the map's RTTI group between `TMapFileIsInvalid`'s and `TCreateFailure`'s
(retail 0x94318, 0x94348, 0x94398), the order the 2026-12-12 notes still
missed; nothing else in `Campaign.obj` moves.

## Compile paths and seconds

Both editors were compiled with `/GR`, so every polymorphic class of an
anonymous namespace left its scope `?%<path><number>@` in an RTTI type
descriptor: 174 descriptors in the map editor (172 in 24 `Editor\` objects, 2
in the Libraries archive's `resourcemanager`) and 41 in the campaign editor
(39 in 6 `CampaignEditor\` objects and the same 2). The path is the one the
IDE gave CL, and the number inverts to the compile second
([anonymous-namespace names](../vc6/anonymous-namespace-names.md));
`config/retail/<image>/source-paths.tsv` holds every unit's row. What they
say about the project:

- The directories are `C:\Dev\Heroes 3 Exp 2\Editor\`, `...\CampaignEditor\`
  and `...\Libraries\ResourceManager\`.
- The applications' main sources are `Map Editor.cpp` and `Campaign
  Editor.cpp` (AppWizard's names for projects called "Map Editor" and
  "Campaign Editor"). `src/Editor/objecttype.cpp` is `Editor\ObjectType.cpp` and
  `src/Editor/rmg_terrain.cpp` is `Editor\TerrainPlacement.cpp`.
- `ResourceManager.cpp` was compiled once (2000-09-01 01:35:26 UTC): both
  editors hold the same number, so they linked one Libraries archive.
  `TownTypeTraits.cpp` was compiled once per editor, from each project's own
  directory (01:41:52 and 01:43:34).
- The map editor's 24 units were compiled between 01:35:47 and 01:41:53 in two
  alphabetical runs, `BlackBoxPropsContentsPage` .. `ToolkitBase` (01:35:47 ..
  01:39:21) and `ObjectType`, `Quest`, `QuestLocation`,
  `random_object_placer`, `SeersHut`, `TerrainPlacement`, `TownTypeTraits`,
  `VictoryCondition` (01:40:42 .. 01:41:53). The campaign editor's six
  followed: `Campaign` (01:43:22) and `TownTypeTraits` (01:43:34), then
  `Campaign Editor`, `CampaignDoc`, `EditStartingBonusDlg`,
  `ScenarioPropsStartingOptionsPage` (01:43:49 .. 01:44:09). The images were
  linked four days later (TimeDateStamps 2000-09-05 18:10:57 and 18:16:24
  UTC): the last build recompiled none of these units.

The build compiles these units from retail's path with the clock frozen at
retail's second, so the candidates carry retail's names: every one of the 174
and 41 descriptor strings of the candidates' objects occurs byte for byte in
retail. Measured in one tree, with and without the rows: `data` 14,084 to
3,377 in the map editor (the 14 rows left are in no anonymous namespace) and
3,340 to 443 in the campaign editor (`EditStartingBonusDlg`'s `.rdata`
order, 397, and the Libraries' `g_roeSpriteArchives`, 46); `data-unplaced`
3,117 to 2,862 in the map editor.

The path also moves the order of each object's RTTI groups and per-class
function batches: the front end orders them by heap addresses that move with
every string it stored earlier ([emission order](../vc6/emission-order.md)).
Every unit of the three images is therefore compiled under fixed spellings
(source, include directories) with a frozen clock, so that `code-order` and
`bss-layout` do not depend on where the checkout is. Retail's own order of
those batches needs retail's whole allocation history, not only its paths.

## Data in definition order

A plain (non-COMDAT) `.rdata` section holds an object's constants in the
order the source defines them, and `link-diff` reports a section whose retail
layout differs under its first symbol. Read that way
(`build/editor-link/secorder.py` finds each piece in retail):

- `EditStartingBonusDlg` (campaign editor): `g_bonusSkillControlIds` (0x488df8)
  follows the primary skill dialog's message map.
- `HeroPropsGeneralPage` and `HeroPrototypePropsGeneralPage`: the level
  experience table follows the page's message map (0x5372d8, 0x538370).
- `MapSpecsTeamsPage`: the four ID tables (0x53b450..0x53b588) follow
  `TFocusRectStatic`'s message map (0x53b418).
- `Tile`: `akZoomTraits` (0x543a30) follows the tile traits tables.
- The mage guild level table `5 4 3 2 1` (0x54404c), which only the town
  spells page reads, is `Town.cpp`'s: it lies in front of `TTown`'s vtables
  (0x544064), 0x61c bytes from the page's own message map (0x544668).
- `GameMap`: Loki exports four distinct `s_kInvalidObjID` objects. Windows
  has their four zero words in the same order. The map's constant is at
  0x535210, then its implementation's four dimensions at 0x535214 and
  invalid ID at 0x535224. The layer and its implementation follow at
  0x535228 and 0x53522c. Windows references the layer's ID from other
  objects. The comparison at 0x41f3f5 uses the dimension array's end
  address, which coincides with the map implementation's constant.
- All three Windows images keep the bitmap loaders' three fallback arrays
  together. The middle `dfault24.pcx` belongs to `GetBitmap24` (game
  0x641098, h3ccmped 0x4913a0, h3maped 0x54b808). Loki h3maped exports
  that getter at 0x0818ed60 between `GetBitmap816` and `GetBitmap16`.
  It reads this fallback string at 0x083b42a0, reports bitmap type 17,
  reads a 12-byte archive header and constructs a `Bitmap24Bit` from its
  pixels. Both Loki game binaries retain the same fallback and report.
  Windows drops the function and its private diagnostic literal. The
  loose-file branch is inferred from the adjacent Windows bitmap loaders.
  The restored plain `.rdata` section matches all 192 bytes in each image.

The Windows executables have empty COFF symbol tables and debug directories.
The map and campaign editors bind their dialog controls through numeric MFC
resource IDs. Loki's map editor binds its GTK controls by widget name. In
one shared data case, Loki reads the same twelve hero-experience thresholds
at 0x083d03e0 from `THeroPropsGeneralPage::OnInitDialog` (0x081ec4bd).
The object has no exported name. The Windows array and cursor names record
their observed uses. [Per-object evidence](../../config/reviews/global-names.tsv)

## Data that nothing names

Some initialized data has no identity from a name or a reference, and
`link-diff` places it by the layout around it (`place_between`: the
candidate's chain of contributions between two placed ones, replayed from the
first one's retail address, has to arrive at the second one's, and retail has
to hold the bytes there):

- six `uuid.lib` GUIDs (176 B per editor): the MFC functions that read them
  are unreferenced COMDATs LINK dropped, the GUID members stay;
- LIBCMT `fpexcept.obj`'s 26 function-name strings, `___dnames`, `__HUGE`,
  `__amblksiz`, the exception filter pointer of `throw.obj` (211 B in the
  campaign editor, 199 in the map editor), and LIBCPMT's `nothrow`;
- `artifact`'s `g_artifactSlotColumnBits` (124 B, read only by a function
  whose bytes differ) and, in the campaign editor,
  `g_creatureGenerator1Types` (320 B, no reader in that image).

The early single-object Victor reconstruction left 2,331 bytes per editor
unplaced. The shared reconstruction now has fourteen library members. It
restores the JPEG, TIFF, TGA and colour tables, both literals, the four TIFF compression
lists and the eight file-private locks with their cleanups. The sixteen bit-mask bytes between
the TIFF and colour tables locate the same boundary in all three images
(game 0x644120, h3ccmped 0x493050, h3maped 0x54d490). Member assignments
that retail leaves ambiguous are recorded with their evidence in the
[Victor library reconstruction](../vc6/victor-library.md#library-members).

The map editor's layout around the four-byte `throw.obj` filter pointer
(0x596038..0x596050) has eight additional zero bytes in retail.

## Resources

`src/CampaignEditor/CampaignEditor.rc` and `src/Editor/MapEditor.rc` are
the editors' resource scripts in the AppWizard layout: the application's
icon, bitmaps, toolbars, menus, accelerators, dialogs, cursors, version and
string table in retail payload order, then MFC's `afxres.rc` with the four
AppWizard exclusions (`_AFX_NO_SPLITTER/OLE/TRACKER/PROPERTY_RESOURCES`).
Retail holds exactly the rest of afxres.rc (the context-help cursor 30977,
CTL3D's 26567 bitmap, the new-type dialog 30721, the mini-frame and
check-list bitmaps 30994..30996 and its string blocks) and nothing of
`afxprint.rc`. The application's texts are placeholders (`"."`, `""`): the
editors load every caption, label and menu text at run time. With the
binary files rebuilt from the user's executables (homm3.build.resources),
both scripts compile to every retail payload byte for byte; the links'
`rsrc` and `headers` regions are 0 and the Rich header gains CVTRES's
6/1735 object.

## Loaded and discarded imports

The pinned retail executables and cached candidate links contain the same
imports, including twelve ordinals in each editor. The cached link inputs,
with the repaired `CampaignEditor.obj` and `rmg.obj` link order, also
reproduce the order of every surviving named import in the retail hint/name
table. The Rich `1/0` count includes short-format import members loaded
before `/OPT:REF` discards their only callers.

| Editor | Final import slots | Named pulls in retail order | Loaded short imports, retail / candidate | Discarded short imports, retail / candidate |
| --- | ---: | ---: | ---: | ---: |
| Campaign | 410 | 398 / 398 | 504 / 490 | 108 / 94 |
| Map | 456 | 444 / 444 | 526 / 514 | 85 / 73 |

With the pinned import libraries, 396 campaign and 441 map slots come from
short-format members. Subtracting these from the Rich counts gives the
discarded counts above. The candidate's discarded short members come from
GDI32, USER32, KERNEL32 and OLE32. The Rich `0/0` field separately counts
80 unmarked members in each retail editor and 73 in each candidate. The
shared Victor reconstruction accounts for fourteen of the 21 members inferred
from the game. Retail preserves no callable bodies from the other seven.
The counts cannot assign particular missing imports to those members.

Every nonzero byte in the retail hint/name and DLL-name area belongs to a
surviving record (h3ccmped 0x4a284c..0x4a43b7, h3maped 0x577554..0x5793ad,
end exclusive). The final IAT preserves the effect of each discarded
member's DLL and load position on LINK's unstable sort. Permuting discarded
names from the same DLL leaves the Rich count and IAT unchanged. In both
editors MFC's `wincore.obj` already pulls `GetVersion`, `GetProcAddress` and
`LoadLibraryA`, the three named Victor leads from the game. The game's
`winfile.obj` is absent from both editor link lines. Identifying the remaining
fourteen campaign and twelve map imports requires an independent record of
the discarded callers or their original objects. The sorting and counting
experiments are described in the [link layout reference](link-layout.md#import-libraries-and-dropped-imports).

## The campaign editor's code order and Rich header (2026-12-07)

`link-diff`'s campaign editor rows, read against retail object by object:

- **code-order** (122). About 82 rows are `/OPT:ICF` survivors: the
  candidate keeps another copy of a fold group than retail (all of
  NAFXCW's, LIBCPMT's and most LIBCMT rows, and the object rows whose
  candidate address holds several names). The survivor is a function of
  the whole COMDAT array ([fold survivors](link-layout.md#fold-survivors)),
  so these wait for the array: the non-exact functions' sizes, the
  objects' COMDAT emission and the two modules the Rich header still lacks
  (below). Twelve are exception funclets that follow their parents. The rest
  are emission order inside objects: `Campaign` (9), `DIBSection` (5:
  retail emits `??_GT16bppDIBSection` and `~T16bppBitmapBase<K>` ahead of
  the first constructor, in both editors; compiling the source against the
  campaign editor's precompiled header moves the deleting destructor up but
  not ahead of it), `CampaignDoc` (3, above), `GameMapHeader` (2, not
  exact), `MemoryDC` (`CGdiObject`'s constructor, which retail emits behind
  `setMenuItemText`), and the load order of four library members: LIBCMT's
  `crt0dat`/`strdup` (`CampaignEditor.obj` lists `__strdup` ahead of
  `_exit` in its symbol table, retail's search met `_exit` first),
  `stricmp`, `tolower`, and Victor's PCX kernels
  ([Victor](../vc6/victor-library.md#library-members)).
- Fixed: functions retail emits in definition order that the tree had made
  `static` (VC6 emits a called static behind its first caller): MainFrame's
  four menu text helpers, `promptMapFileName`, `isCreatureBefore` and
  `addCreature`; ResourceManager's `GetFromCache` (ahead of `AddToCache`,
  as Mac has it) and `LODHeader::LODHeader` (behind `~LODFile`, Dreamcast's
  line order). 126 -> 122, all of those rows gone, a few survivor rows
  traded.
- **code-unplaced** (160), **code-absent** (320), **untranslated** (3) are
  all non-exact functions' bytes: `artifact`'s `bitset<19>::reference`
  operators that `InitializeArtifactTraitsTable` emits where retail keeps
  `bitset<19>::set` (0x402f30, 93 B; the three untranslated fields point
  at them), `GameMapHeader`'s `vector<THeroID>::capacity` (0x423e40) and
  `bitset<156>::set` (0x424b50), and `readStartingOptions`' eleven funclets
  (0x481790..0x481800).
- **rich** (2): retail counts one more C++ object at 11/8447 (154 against
  153) and one more C object at 10/8168 (200 against 199). The map editor
  also lacks one C++ object (285 against 284) but no C object; the game
  matches. Counting the candidate's loaded modules by `@comp.id` reproduces
  its header exactly, so the two are modules retail loaded that leave no
  bytes: LIBCMT is built with `/Gy`, so a member whose functions `/OPT:REF`
  drops and that has no data is invisible, and the same holds for a C++
  object whose code is all unreferenced. A C++ module common to both
  editors that calls a CRT function the map editor already loads would
  explain both counts; of the map editor's C members the campaign editor
  lacks, `fprintf`, `rand` and `rewind` have no data. Nothing references
  `Bitmap8Bit` in either editor (no `GetBitmap8` in Dreamcast, Mac or Loki),
  so the Libraries' `bitmap8` is not it. Unidentified.

### Rich 0/0, the section sizes and the padding (lane OL, 2026-12-07)

- **Rich 0/0** (Victor's VC5 objects, 80 against 78 after the PCX merge):
  the DOS library's TWOIMAGE.C and PACK.C are modules of their own, as in
  the 4.11 DLL, and `wtavg`, `cover` and `savetif` name them, so both are
  loaded members; `usetable` and `table_mod_` have modules of their own
  that nothing loads ([Victor](../vc6/victor-library.md#the-two-members-the-merge-left-lane-ol-2026-12-07)).
  `rich` 3 -> 1.
- **section-sizes** (`.text` VirtualSize 0x10 short) and the 13 padding
  bytes behind `_strncnt`: the fold group `_matherr` / `__init_collate` /
  `__init_dummy` (`xor eax,eax; ret`). Retail keeps setlocal's
  `__init_dummy` (0x453872, between `__expandlocale` and `__strcats`), the
  candidate kept `matherr.obj`'s, so setlocal's run was three bytes short
  and `strcat.obj`'s 16-byte alignment rounded that to 0x10. With the
  Victor members the array gives retail's survivor: `section-sizes` 16 -> 0.
- What `padding` (20) and the header still show are fold survivors and
  data order, not padding of their own: `_strncnt` (retail keeps
  `a_cmp.obj`'s copy, the candidate `a_map.obj`'s; the same 13 bytes),
  `ArrayUnwindFilter` (the candidate keeps ehvecdtr's 0x16-byte copy
  ahead of `??_L`, where retail's `??_L` starts the run; 6 bytes ahead of
  `_strcspn`), the unwind funclets' `jmp` targets at 0x480555..0x48461f
  (destructor survivors), a CatchableType pointer at 0x4950bc and a type
  descriptor name in `.data` at 0x4b7834 (data order). The LIBCMT
  survivors also move `AddressOfEntryPoint` by 0x10; the header's other 82
  differing bytes are the Rich block, whose key follows the counts (the
  one missing 10/8168 object).
- **10/8168** (200 against 199) is still open. The three images narrow it:
  the game is one short too and the map editor is not, which is what a
  dropped call in a source the game and the campaign editor share and the
  map editor does not would give. Those are `campaignmap.cpp`,
  `campaignmovie.cpp` and `campaignmusic.cpp`; no native body of theirs
  (Dreamcast keeps `InitializeCampaignMapTraitsTable` alone, Mac nothing
  more) names a C-library function the candidates do not load.
- **10/8168, round 2.** Counting `@comp.id` over the modules a `/VERBOSE`
  link loads reproduces each candidate's header: h3ccmped 199 = 180
  LIBCMT, 6 LIBCPMT, 11 `zlib.lib` and the Libraries archive's `compress`
  and `uncompr`; the game 177 = 157 LIBCMT, 6 LIBCPMT, 14 zlib. Retail holds
  no CRT body the candidates lack (`code-absent` and `code-unplaced` 0), so
  the missing object keeps no code: a `/Gy` C member without data whose
  externals the link already defines (an import it named would move Rich
  1/0, which is equal). Of LIBCMT's 10/8168 members, 153 qualify in the
  campaign editor and 149 in the game, 124 in both (scratch list
  `xcand`). The fold survivors do not pick one: inserting each candidate
  at every LIBCMT load position of either link and scoring the survivors
  against the 130 (h3ccmped) and 158 (game) groups whose retail copy the
  image places gives scores that follow the position, not the member
  (the game's best, 103, comes from dozens of members at one position),
  because the arrays still differ from retail elsewhere (below).
- **10/8168, round 3.** The /Od SoD 3.1 game (`homm3 odbuild`'s pairing)
  names no unloaded C-library member either: the campaign units there are
  `InitializeCampaignMapTraitsTable`, the unreferenced
  `InitializeCampaignMovieTraitsTable` and `InitializeCampaignMusicTraitsTable`
  with their static destructors, calling `strlen`, `memcpy` and `new`
  only; every C-library callee of the bodies Complete dropped
  (`odbuild lacking`) in units the campaign editor also compiles is a
  member both links already load (`fopen`, `fseek`, `ftell`, `fread`,
  `fclose`, `atof`, `_fullpath`, `_chkstk`), and the game-wide extra
  calls of paired bodies (`sprintf`, `stricmp`, `strcpy`, `rand`, `strcat`,
  `memcpy`, `getcwd`) are loaded by the game. The campaign editor alone
  lacks `rand`, but no shared source calls it. Open.
- **10/8168, closed (lane OR, 2026-12-07): two members, one per image.**
  Matching the debug CRT's (`lib-rtm/LIBCMTD.LIB`) member bodies against
  the /Od game, which links `/OPT:NOREF` and so keeps every loaded member's
  code, lists what that build loaded; its call sites name the callers
  round 3 read as `od:` addresses. Two dropped bodies call a member
  their candidate does not load, and retail's `.data` shows both:
  - The campaign editor: `ResourceManager::Report` (/Od 0x644620, behind
    `Expunge`) opens its file "w", walks the cache and writes each entry with
    `fprintf` (/Od 0x767d00), then `fclose`. The game and the map editor
    load `fprintf.obj` for zlib's `gzio`; the campaign editor does not link
    `gzio`, so `Report` alone loads it there. The tree's body was `return
    true` (Dreamcast compiles the rest out). The game's `.data` holds the
    object's "w" behind its last literal, `GetBackdrop` (0x6830a0; LIBCPMT's
    `fiopen.obj` references the "w" COMDAT, so the first definition stays).
  - The game: `winfile.cpp`'s `CTextFile` (/Od 0x72b570..0x72b8a2, between
    `File::GetLength` and `CFindFile`'s constructor, Dreamcast's unrecorded
    lines 279..369): `ReadLine` calls `fgets`, which nothing the game keeps
    calls (`fgets.obj` is one of the game-only candidates). Its `Open` uses
    "r", "a" and "w": retail's "a" and "r" sit between `window.obj`'s
    `jktext.txt` and `wingraph.obj`'s data (0x68c844, 0x68c848), the
    place of `winfile.obj`, and its "w" is `resourcemanager.obj`'s.
  Rich: h3ccmped 199 -> 200, the game 177 -> 178 (its Rich block now
  equals retail's byte for byte), every function's MAX holds. In the
  campaign editor `section-sizes` 16 -> 0 and `padding` 32 -> 16;
  `code-order` 64 -> 75: `Report` was a three-byte `return true` in the ICF
  array and is now its full body, so unrelated fold survivors move (the
  [fold survivors](#rich-00-the-section-sizes-and-the-padding-lane-ol-2026-12-07)
  above).
- **Fold survivors (round 2).** `_strncnt` (static in `a_map` and `a_cmp`,
  verbose `".text"` groups), the unwind filter (static in `ehvecdtr` and
  `frame`; retail keeps `frame.obj`'s), the funclets' destructor targets
  and the entry point's 0x10 (the filter's 0x16 bytes ahead of
  `WinMainCRTStartup`) are all one effect: the survivor is the first copy
  in LINK's qsort of the whole COMDAT array, so no member order or
  selection rule fixes one of them alone. What keeps the array from
  retail's: 183 entries are Victor sections, about 160 of them dropped
  bodies rebuilt from the 4.12 DLL whose sizes and relocation counts are
  not retail's (the /Od SoD 3.1 game keeps retail's own bytes of all of
  them: [Victor](../vc6/victor-library.md#retails-whole-members-in-the-od-sod-31-game-lane-ol-2026-12-07)) (their keys go into the sort; 114 share a key with another
  entry), the emission order inside objects (`code-order`, lane OC), the
  missing 10/8168 member, and the one non-exact function.

### Emission order inside the objects (2026-12-07, lane FO)

Each object's code sections against retail's addresses of the same names
inside the object's retail range (names out of the longest increasing run;
fold-mates count, so only differences count), and the linked figure:

- `Campaign` 37 -> 30 and `MemoryDC` 1 -> 0; code-order 114 -> 104, every
  other `link-diff` count unchanged. Three causes, all in
  [emission order](../vc6/emission-order.md): the map header read behind
  `Campaign.h` (`~TPlayerSlot`'s place in the run behind
  `TCampaignScenarioMap`'s stream constructor, and six template instances
  that follow header order), the two cloners' members defined in their
  classes (the implicit destructor closes the run), and `MemoryDC` compiled
  against the campaign editor's precompiled header with `<string>` alone
  behind it (`CGdiObject`'s constructor in the closing batch).
- Open, per object: `Campaign` 30 (about half are fold-mates; the real ones
  are the order of the class batches at the head of the closing batch,
  where retail has `TRefCountingPtr<TCampaign::_TImpl>`, `bitset<5>`,
  `auto_ptr<TScenarioPrologue>`, `TRefCountingPtr<TScenario::_TImpl>`,
  `vector<auto_ptr<TScenarioStartingBonus>>` and the tree has the vector and
  the bit set first, as `Campaign.h` declares them; and
  `TRawIStream::read(char*, unsigned)` at 0x40d6c0 directly ahead of
  `std::copy<char*>` among the function template instances, which a member
  template gives and an ordinary inline member does not), `DIBSection` 5
  (`TBitmapBase<G>` and `TBitmap<G, K>`: retail has the destructors and
  `operator=` ahead of `allocate`, `free` and `computePitch`),
  `CampaignDoc` 3, `EditStartingBonusDlg` 3, `GameMapHeader` 3 and
  `gzinflatebuf` 3, `Army`, `ScenarioPropsCrossoverPage` and
  `ScenarioPropsProloguePage` 1 each.
- `Army`: retail emits the implicit copy constructors of `TReadFailure`,
  `TRuntimeError` and `TWriteFailure` (0x401910, 0x401bb0, 0x401d20) in the
  closing batch, among `basic_string`'s members; the tree emits them in the
  run behind the first function that throws. Not explained.
- Round 3 (lane FO, the same day): VC6 orders an object's functions by
  their offsets in the compiler's stream, a precompiled header's against
  the unit's own ([emission order](../vc6/emission-order.md#function-order-ascending-offset-in-the-il-stream-2026-12-07)).
  `campaignmap.h` no longer reads the resource owners (17,201 bytes of
  bodies in every source that reads `Campaign.h`): `CampaignDoc` 3 -> 1
  (`TRawOStream::write` is left), `ScenarioPropsCrossoverPage` 1 -> 0,
  `EditStartingBonusDlg` 3 -> 2. `CampaignEditor.cpp` reads the resource
  manager behind `MemoryDC.h`: `CDC::PtVisible` and `RectVisible` follow
  `~TMemoryDC` as in retail (0x403af0, 0x403b10; the two are rows of
  another unit in the symbol table, so the per-object count above did not
  show them). No section's bytes change in any object.
- Round 4 (lane OO): `gzinflatebuf`'s `TDataError()` is an in-class body
  and `_mustGetC` is defined ahead of the inflater's constructor
  ([emission order](../vc6/emission-order.md#the-closing-batch-template-instances-2026-12-07-lane-fo-b),
  the copy constructor paragraph): 3 -> 1 names out (the one left is a fold
  mate), the map editor's object 2 -> 0, the game's in retail's order;
  code-order 88 -> 85. Left per object: `Campaign` 28 (fold mates and the
  class order of the closing batch, which `TScenario::getPlayer` blocks:
  its return type names `TCampaignScenarioMap::TPlayerInfo`, so the map's
  class cannot follow `TScenario` as retail's instance order says),
  `GameMapHeader` 3 (not exact), `EditStartingBonusDlg` 2 (`create` is a
  fold mate; `CButton()` open, see emission order), `Army` 1 (the stream header, above),
  `DIBSection`, `gzinflatebuf`, `ScenarioPropsProloguePage` 1 each, all
  fold mates.
- Round 5 (lane OO): `Campaign.h` reads its classes in the order of
  `Campaign.obj`'s instances (the options and the scenario map behind
  `TScenario`; the tree's `TScenario::getPlayer` accessor, which blocked it,
  is gone, its callers exact without it): `Campaign` 28 -> 23 names out,
  code-order 89 -> 88 (after the Victor commits), no function's bytes change.
  `Army.cpp` is compiled as `CampaignEditor\Army.cpp` beside the campaign
  editor's own `RawStream.h` (header-paths.tsv,
  [emission order](../vc6/emission-order.md)): `Army` 1 -> 0, code-order
  88 -> 82, no other object's bytes change.
- Round 6 (lane OC): the copy-on-write handles' members that allocate or
  release the wrapper (`TRefCountingPtr`'s constructors, destructor and
  `operator=`, `TRefCountingAutoPtr`'s constructor, destructor and
  `operator=`) are defined out of their classes and `TRefCountingWrapper`'s
  destructor is the compiler's; `TScenario::_TImpl` is defined beside its
  members; the equivalency testers dispatch through a member template, as
  the map editor's quest and condition testers do; `Campaign.cpp` reads
  `artifact.h` ahead of `Campaign.h`
  ([emission order](../vc6/emission-order.md#the-closing-batch-template-instances-2026-12-07-lane-fo-b)).
  `Campaign` 23 -> 7 names out, code-order 82 -> 71, and with them
  section-sizes 16 -> 0, padding 24 -> 4 and data-absent 105 -> 53; no
  function's bytes change in either editor (the map editor's 83 readers of
  `RefCountingPtr.h` compiled before and after: only BlackBox's and Hero's
  discarded copies of `~TAllocationFailure` lose their EH frame; rmg_support's
  copies are the linked ones), and the map editor's `GameMap` object goes
  from 142 to 69 names out of retail order (those 83 objects 539 -> 449).
- Left after round 6 (71): 61 rows are `/OPT:ICF` survivors (35 in the
  objects, 26 in NAFXCW, LIBCMT and LIBCPMT); a model of the array with every
  object's placed sections in retail's order agrees with retail's survivor
  no more often than the candidate's (47 and 55 of 123 identified groups),
  so the survivors do not follow from the object order alone. The ten
  others: `artifact`'s `basic_string::assign(const char*, size_t)`
  (retail 0x402fb0 ahead of `bitset<19>::_Xran`, which in the tree first
  names it; retail's unit named a string from a pointer earlier),
  `Campaign`'s `ctype<unsigned short>::id` initializers (`_$E245`, retail
  behind the stream readers' instances), `EditStartingBonusDlg`'s
  `CButton()` and `??_GCSpinButtonCtrl` (the unit's own stream is about
  38 KB longer than retail's, above), `GameMapHeader`'s
  `vector<THeroIdentity>` members behind `bitset<8>`'s (retail instantiated
  the vector before `TPlayerMask`: the campaign editor's copy of the header
  read fewer of the map editor's headers ahead of it),
  `resourcemanager`'s `ios_base::setf` (both editors emit it between
  `loadSpreadsheet` and `GetSpreadsheet`, h3ccmped 0x445d60, h3maped
  0x4dcc90, with `ios_base`'s constructor and deleting destructor behind
  `GetSpreadsheet`, though `report_missing_bitmap_resource` is its only caller)
  and four fold mates whose names the classifier does not pair.

- Round 7 (lane OC): the Libraries project precompiles automatically
  (`/YX`, both editors' Libraries profiles). Both editors emit
  `ios_base::setf`, whose only caller is `report_missing_bitmap_resource`,
  between `loadSpreadsheet` and `GetSpreadsheet` (h3ccmped 0x445d60, h3maped
  0x4dcc90), and `ios_base`'s constructor and deleting destructor behind
  `GetSpreadsheet` (h3maped 0x4dccf0): inline bodies deferred against the
  source's own stream as only a precompiled header defers them. With every
  header of `resourcemanager.cpp` precompiled `setf` follows `load_sample_data`;
  the precompiled part has to end after `genericresource.h` and before
  `textresource.h` in the tree's include order (applied as a `#pragma
  hdrstop` ahead of `sample.h`, an inferred window). `Expunge` and `Report`
  stand behind `ReadFromBitmapResource` (Mac 0x154748, h3maped 0x4dd340).
  No byte of the 15 Libraries objects changes in either editor; code-order
  61 -> 60. Open after this round: `TAbstractFile`'s deleting destructor
  `??_GTAbstractFile` (retail behind the string buffer's members, 0x446810,
  the tree ahead of them), `Campaign`'s `ctype<unsigned short>::id`
  initializers (retail behind the stream's `_read`/`_write` instances,
  0x4107e0..0x410810), `artifact`'s `assign(const char*, size_t)` (not a
  precompiled-header effect: `/YX` leaves the object's order), and
  `GameMapHeader`'s `bitset<8>` (`Editor/GameMapHeader.h` cannot lose
  `GameMap.h` or `Hero.h` without `TPlayerInfo` and `kNumHeroes` from
  elsewhere).

- Round 8 (lane OC), leads without a change:
  - `artifact`'s `assign(const char*, size_t)`: the tree's front end first
    names it through `bitset<19>::_Xran` (`_Xran`, `string(const char*)`,
    `assign(const char*)`, `assign(const char*, size_t)`, one round each),
    so it is written behind `_Xran`. Retail writes it ahead, so retail's
    unit named a string built from a pointer in the first round: an inline
    non-template function or an ordinary class's in-class body read by
    `artifact.cpp`. The /Od Chinese SoD build does not show it: its
    `artifact` object takes `assign` from an earlier object (0x41fbc0) and
    only `_Xran` (0x48ee10) calls it there.
  - `ctype<unsigned short>::id`'s initializers (`_$E`): nothing in the
    objects references the member; the header instantiates it. Retail
    writes them behind every `_read`/`_write` member-template instance in
    `Campaign` (0x4107e0, 0x410800) and in `GameMapHeader` (0x424e50); the
    tree writes them ahead of those instances in both.
  - `TAbstractFile`'s deleting destructor stands in the same place (behind
    `basic_streambuf`'s members, ahead of the cache map's constructor)
    with the whole include block precompiled, with the tree's `hdrstop`
    and without a precompiled header, so the precompiled boundary does not
    move it; retail has it behind the string buffer's members (0x446810).
  - `EditStartingBonusDlg`: retail compiled the town traits as
    `CampaignEditor\TownTypeTraits.cpp` (source-paths.tsv), the campaign
    editor's own copy, as with `Army.cpp`, whose `RawStream.h` is the
    campaign editor's own. A campaign editor copy of the town and hero
    headers beside those sources would read less ahead of the dialog's
    visits; nothing yet shows their content.

- Round 9 (lane OC): the campaign editor's own copies of the map editor's
  town, hero and map header headers (`include/CampaignEditor/Town.h`,
  `Hero.h`, `GameMapHeader.h`), as the original team copied editor files
  into `CampaignEditor\` (its own `TownTypeTraits.cpp` and `Army.cpp`
  with its `RawStream.h`). The bonus and starting options pages read the
  town type and skill name traits without the map editor's town and hero
  objects: `??_GCSpinButtonCtrl` follows `EditStartingBonusDlg`'s
  initializers as in retail (0x421bf0) and `CButton()` stands one visit
  after retail's place (a copy that also kept `TTown::TBuildingState`
  puts it three visits before; its constructor alone would put it in
  place, which nothing but the order supports, so it is not applied).
  The map header copy reads the condition records' header
  (`VictoryCondition.h`) and not `GameMap.h` and `Hero.h`, and keeps the
  player's behaviour as the stored number: `vector<THeroIdentity>`'s
  members lead `bitset<8>`'s as in retail (0x4238f0, 0x423e00) and
  `TCampaign::_TImpl::importText` is exact. Of the natural include sets
  tried for the copy (conditiontype, MapObjectRef, heroclass, herospec,
  primaryskill, Army, Array, objecttype, secondaryskill, terrain_type),
  only `VictoryCondition.h` gives `importText` retail's bytes. code-order
  70 -> 69; every function exact.

### Library load order and the last Rich object (2026-12-07, round 2)

LINK searches a library over its list of undefined symbols in the order
they were added, and an object lists its undefined symbols in the reverse
order of their first reference in its emitted code (`CampaignEditor.obj`:
`InitInstance` names `strdup`, `exit`, `_tcsdup` in that order and the
symbol table holds `__strdup`, `_exit`, `_strdup`). Read that way:

- LIBCMT's `stricmp.obj` follows `87fmod.obj` in both editors because
  `lodfile`'s qsort comparator names `__strcmpi` directly (`_strcmpi`); its
  OLDNAMES spelling `stricmp` resolves only in a later search. `stricmp.obj`
  references `_tolower`, which then loads `tolower.obj` ahead of `inittime`.
- `crt0dat` (exit) loads ahead of `strdup` in both editors, so
  `InitInstance` names `__strdup` before `exit` only through the
  application name: `_tcsdup` there, OLDNAMES' `strdup` for the registry key
  and profile name (the alias member Rich 12/7291 counts).
- With these and `TRefCountingPtr`'s out-of-class destructor, code-order
  122 -> 110. The `.text$AFX_*` stretches `verify exe-diff` lists sit at a
  constant shift from the code-size differences ahead of them, varying by a
  few bytes where an ICF survivor moved; no link-line or object-order cause.
- The remaining Rich difference is one C object at 10/8168 (200 against
  199; CX's `MapFileVersion` object closed the C++ one). The candidate's and
  retail's LIBCMT load orders now agree, so the module leaves no trace in
  the order either: its symbols resolve nothing else. Of the members the
  map editor loads and the campaign editor does not, `fprintf`, `rand` and
  `rewind` (all `/Gy`, no data) remain candidates. Dreamcast's
  `ResourceManager::del_Spr_from_Cache` calls `strrev` and `strnicmp`; the
  tree keeps it as an empty inline (Complete's callers emit no call), and
  as an out-of-line Libraries function it would add two members, not one.
  It was `fprintf`, which `ResourceManager::Report` names (lane OR, above).

## The forced link (2026-12-19)

The owner's stop condition for the editors is every function exact and a
link that, told retail's order, writes retail's file. `homm3 --image
h3ccmped link --forced [KINDS]` (homm3.build.forced_link) is that second,
separate link; the stock `homm3 link` candidate stays LINK's own layout
and the stock comparison is unchanged. The step changes COFF metadata on
copies of our compiled objects (and of the members of the image's own
archives) and nothing else; LINK still folds, lays out, pads and
relocates, and no byte comes from the retail executable:

- `text`, `data`: in each object, the sections of one name (`.text`,
  `.text$x`; `.data`, `.rdata`, `.rdata$r`, `.xdata$x`) are renumbered into
  the order of their retail addresses among the places that name holds
  (homm3.build.layout_probe). An associative section (funclet, EH table,
  FPO record) waits behind its parent: LINK 6.00 fails with "Internal error
  during ReadSymbolTable" when a parent follows its child.
- `bss`: each symbol of an object's plain `.bss` takes the offset its
  retail address gives against the object's lowest one, and the section
  reaches to where retail starts the next contribution.
- `fold`: the copy retail keeps of each /OPT:ICF group gets
  NumberOfLinenumbers 0xFFFF and LINK runs as the copy whose comparator
  breaks ties of its key (size, relocations) by that count, the
  fold-survivor patch of [link-layout](link-layout.md#fold-survivors-as-a-link-step-lane-ol3-2026-12-12).
  NAFXCW's sections carry line numbers (two for a one-line body), so the
  earlier mark of 1 lost to unmarked MFC copies.
- `checksum`: see the map editor's section below.
- `members`: LINK loads a library's members in the order it meets their
  names among the unresolved ones, so a name that only a body retail
  dropped gave early leaves its member late. For the first default library
  the stock link loads out of retail's order (a member's place is its first
  code address that no other body shares), the members retail placed up to
  and including the first late one are copied byte for byte, from the
  `fold`-marked library where there is one, into one archive searched
  behind the image's own libraries (`homm3 link --head-members`). That
  archive loads them in the stock order, the late one among them since no
  earlier name it holds stands in between, and the library loads the rest
  as before. The campaign editor's libraries load in retail's order, so
  the kind states nothing for it.

The rows are generated from link-diff's placement of the previous link,
in rounds until the plan stops changing (two for this image): 6,619 order
and `.bss` rows and 139 survivors, none written by hand. The survivors are
read once, from the stock link: the member whose object surrounds the body
retail's references reach (`verify icf-survivors`), and for the toolchain
libraries' members the copy that lies between retail's neighbours of the
body, groups taken in retail address order. Among identical copies inside
one member, `runtime-contributions.tsv`'s `code` row names one of them,
not necessarily the one LINK kept (`CPropertyPage::OnWizardBack` 0x47829f
and `OnQueryCancel` 0x4782a2 would invert dlgprop's order), so it only
breaks ties between copies that fit.

Bytes that differ from retail `h3ccmped.exe` (1,212,416 bytes); each
forced line adds one kind to the one before, and the last two lines carry
the second source fix:

| link | file | headers | `.text` | `.rdata` | `.data` |
| --- | ---: | ---: | ---: | ---: | ---: |
| stock, at 19d03a8ed | 578,377 | 2 | 516,645 | 9,749 | 51,981 |
| stock, `font.h` without `<string>` | 335,254 | 1 | 328,966 | 5,501 | 786 |
| forced: code order | 325,857 | 1 | 320,194 | 4,800 | 862 |
| + fold survivors | 4,448 | 1 | 3,373 | 674 | 400 |
| + `.bss` | 985 | 0 | 13 | 591 | 381 |
| + data order | 4 | 0 | 4 | 0 | 0 |
| stock, `Campaign.cpp` without `campaignmusic.h` | 335,222 | 1 | 328,966 | 5,469 | 786 |
| forced, every kind | 0 | 0 | 0 | 0 | 0 |

The last forced output is `h3ccmped.exe` byte for byte (SHA-256
`93e98214c1d21d320281f3ef6b8db5bb2ab5a1056b84bf0cf34815d01f7533c1`), with
all 1,610 functions at CUR 100.

Code order alone barely moves the count: as long as LINK's own fold
survivors put a body elsewhere, every later address and every reference
to it differs. The four bytes left by the data order were
`TCampaign::_TImpl::importText`'s two swapped reloads (0x4069f7). The
padding between contributions needed no row of its own: it follows from
the order.

Two source differences only the link showed:

- `font.h` read `<string>` (since e57d9b042). The game forces `<string>`
  into font.cpp, but the editors' Libraries build does not, and the
  campaign editor's font object runs no `<string>` guard initializer: with
  the include, 48 bytes of code and an initializer table entry stood ahead
  of everything behind them. Every game object stays byte-identical
  without it.
- `Campaign.cpp` read `campaignmusic.h` (since eb72cebef) only to spell
  the default cue; its 16 handles took `importText` out of retail's
  register order and one RTTI group out of retail's place.

The run keeps every Wine process of the step in UTC: a wineserver started
in the host's zone stamps LINK's header an hour off.

## The map editor's forced link (2026-12-19, lane MAPLINK)

The campaign editor's kinds alone move the map editor's forced output
very little (1,364,692 differing bytes stock, 1,296,756 forced): from
0x40657e on every body is a byte or more away from retail, because LINK
does not fold the same bodies retail folds. Which identical bodies fold
is decided before survivors and order matter, by two things the order
rows do not change:

- **The COMDAT selection.** LINK folds an out-of-line definition
  (selection 1) only with out-of-line ones and an inline one (selection 2)
  only with inline ones. Retail's fold groups therefore say, body by body,
  whether a definition was inline. The tree had 19 groups where retail
  folds across the two, each now a source fix (below). `homm3 --image KEY
  link --forced` lists any such group it meets.
- **The checksum.** VC6 adds to a section's checksum the new names of what
  it emits next ([emission order](../vc6/emission-order.md#a-following-symbol-can-keep-two-identical-bodies-apart-2026-12-12)),
  so the checksums follow the compiler's emission order, which the `text`
  rows impose on the layout but not on the checksums. The `checksum` kind
  (homm3.build.forced_link.checksum_rows) gives every member of a fold
  group that differs from retail's bodies one checksum per retail body; a
  body a toolchain library member holds keeps that member's. 91 rows in
  the map editor (vector insertions, stream operators, bitset helpers),
  none in the campaign editor, whose forced link stays h3ccmped.exe byte
  for byte with the kind on.

With the groups retail's, their survivors are read from each round's own
groups as well (`range_survivors`: the member whose object surrounds the
retail body), since the stock link's survivor table names other groups.

Source fixes, each with every function of both editors and the game
unchanged in bytes:

| Fix | Evidence |
| --- | --- |
| Every quest's `accept` defined in its class | folds with the conditions' and rewards' inline accepts (GameMap 0x42967b..0x429845; Quest 0x4950d8..0x4953bc, each behind its constructor like the inline `??_GTQuest` at 0x4950e7) |
| Quest and reward pages: the defeat pages' `setQuest`, `isAvailable` and `OnOK`, the specific player page's `OnOK`, the empty pages' `create` and `OnOK` out of line | each folds onto an out-of-line survivor in definition order (0x410c43, 0x40edac, 0x40f41a, 0x40e6e5, the one-byte 0x40ed06 between the primary skill page's `OnInitDialog` and `_onLevelChange`) |
| The event sheets' `onEnableOK`/`onDisableOK` out of line | fold with the town sheet's out-of-line pair (0x4c6bd7); Loki defines TEditTimedEventSheet's between `_deleteAllPages` and `DoModal` |
| TLinkableObject's `getPContainedObject` pair out of line | its vtable slots reach LIBCMT's `___init_collate` (0x4f3345) |
| ClassWizard `DoDataExchange` for the four prototype pages and the about box, TRandomHero's `setStoredHeroID`, the validator's three empty visits out of line | their slots reach the out-of-line `ret 4` at 0x45726f, between the secondary skills page's destructor and message map; Loki has the three visits |
| `getListedSlots`, `getPatterns`, `getCategoryName` inline | their guards and statics are among the communal statics of inline functions (0x5aa6e0..0x5aa704) |
| The main frame's registry buffers in `TAutoArrayPtr<BYTE>` | a 15-byte `TAutoArrayPtr<unsigned char>` destructor folds in its range (0x45b3bc); without it LINK took the Libraries' 16-byte /O2 copy |
| `terrain.h` without `terrain_type.h` | its enumerations moved TTileVRuler's constructor out of retail's handle state |
| The resource quest's amounts `TArray<unsigned int, 7>`, the hero's primary skills `TArray<unsigned int, 4>` | retail's bodies are the unsigned instances' (`~TArray<unsigned,7>` in EditQuestDlg 0x412cf0, `operator==` in Quest 0x4959fb and 0x495abe); the signed ones came from BlackBox and GameMap first |
| The map document's object factory a static member of its class | its destructor is registered behind a once-only guard (0x45daac, guard 0x59fe64), as for TMapDoc's defaults (0x45ed5b) and TGameObject's type map (0x43d2d6); the plain global's registration was 0x11 bytes shorter |
| GUIGameObject's two specialized-object templates with their members defined behind the classes | retail's template instances open with `bitset<232>`'s constructor, the skill map's `_Copy` pair, `bitset<232>::set` and `_Xran` (0x443947..0x443af2) ahead of the first template member (0x443b4c), which VC6 gives members defined outside their class; the string's `_Tidy` is then compiled before `~TMonster`, whose kept copy (GUIGameObject precedes Monster) loses its EH frame: 20 bytes as at 0x4440db, not 47 |
| The town sprite names a table of three-name records, like the sprites beside them | GUIGameObject's constant data starts on an 8-byte boundary (0x535818, behind the generator vbtable that ends at 0x535814); VC6 aligns a section holding an array of 12-byte records to 8, an array of pointers to 4 |
| The map implementation's `getLinkableObjectRef` defined behind its class | the hero map's tree statics lead the linkable objects' (`_Nil` 0x59e3bc, 0x59e3c0; `_Nilrefs` 0x59e3d4, 0x59e3d8); VC6 instantiates a class where an in-class body uses it, and the getter was the first use of `map<unsigned int, TMapObjectRef>` |

Comparing every retail vtable slot's target with the selections of the
functions our vtables name in that slot found the last of these groups;
all of them now agree.

Bytes that differ from retail `h3maped.exe` (2,134,016 bytes), in the
order the lane went (each forced line has every kind named before it):

| link | file | headers | `.text` | `.rdata` | `.data` | `.rsrc` |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| stock | 1,364,692 | 7 | 1,190,799 | 104,193 | 69,693 | 0 |
| forced, the campaign editor's kinds | 1,296,756 | 17 | 1,137,427 | 97,188 | 61,698 | 426 |
| + `checksum` | 1,334,482 | 18 | 1,171,101 | 100,510 | 62,427 | 426 |
| + the selection fixes | 1,219,367 | 6 | 1,065,323 | 93,348 | 60,690 | 0 |
| + each round's own survivors, the frame's array pointer | 1,136,886 | 6 | 984,876 | 91,718 | 60,286 | 0 |
| + one object's copies taken alike as survivors | 1,137,403 | 6 | 985,387 | 91,721 | 60,289 | 0 |
| + LIBCMT's `throw` in retail's place, the unsigned quest amounts and primary skills | 1,089,155 | 8 | 933,332 | 91,475 | 64,340 | 0 |
| + the map document's guarded factory | 1,092,472 | 8 | 936,123 | 91,885 | 64,456 | 0 |
| + GUIGameObject's template members behind their classes | 531,736 | 5 | 411,554 | 57,888 | 62,289 | 0 |
| + the town names as records, the getter behind its class | 490,983 | 5 | 409,698 | 19,015 | 62,265 | 0 |
| + `members` | 493,036 | 5 | 411,722 | 19,044 | 62,265 | 0 |

The guarded factory removes the break at MapDoc (0x45dad1); its count rose
only because GUIGameObject's 0x1b shift then ran on unbroken to
`rmg_voronoi`. The template line removes that shift and with it the breaks
at GUIGameObject's 0x5235d8 and resourcemanager, and the stock link falls
to 1,334,158. The records line puts `.rdata` at retail's addresses up to
the data segment and the GameMap trees' `.bss` in retail's order (the
stock link falls to 1,305,328). `members` loads LIBCMT in retail's order:
the `.text` breaks at `_ctype`, `rand` and `memchr` are gone, and the
count rises only because deflate's 0x20 shift now runs unbroken to the
end of the section.

The partition is retail's in the last line (no body is folded on one side
only), `.bss` is placed for all but 5 of 333 contributions, and the code
is at retail's addresses up to 0x4cc3f5. The remaining layout differences
follow a body of another size or place. The `checksum` line alone
is worse because a group it joins across selections cannot fold, which
the source fixes then resolve.

The "one object's copies" line settles the one-byte group (MapDoc's copy
at 0x45f6da, which the stock table had given to an NAFXCW member) and with
it the NAFXCW stubs around 0x4cdb..0x4ce9.

At the end of the December 19 run, the only code layout breaks were
VictoryCondition (+0x1c) and deflate (+0x20 after 16-byte alignment).
The following observations describe that run.

- **First definers.** LINK keeps the first object's definition of an
  inline function before it folds anything, so a retail body inside
  object Y needs Y to define one of its names first. Of the 5,768 retail
  bodies our COMDATs land on, none fails that now; the ten the check
  lists fold onto toolchain library copies or come from objects without
  code (gzfile 0x449e08, 0x486b90, NAFXCW, LIBCMT and LIBCPMT members). No
  kept copy differs in bytes from the copy its body is scored against.
- **VictoryCondition's locale guard (+0x1c).**
  Retail's object ends with its last tester (rmg_voronoi follows at
  0x4cc3f5); ours runs the `std::ctype<wchar_t>::id` guard because
  `armygrp.h` reads `<string>` (since the game's header cleanup,
  d1084458e) and VictoryCondition.h reads `armygrp.h` for TCreatureType.
  The guard's initializer also adds a four-byte pointer to `.CRT$XCU`
  (`___xc_z` at 0x57c4e0 for 0x57c4dc), which the 16-byte `.data`
  alignment makes 0x10: the data segment starts at 0x57c520 for 0x57c510
  (NAFXCW's `appui3` string at 0x57c7c0 is inside it), and `.bss` follows.
  - Restoring the header's forward declaration of `basic_string` removes
    the guard and keeps the game's stock link and every function of the
    three images, but it reorders the symbol tables of ten campaign-editor
    objects (and of seven game objects) and the campaign editor's forced
    link goes from 0 to 220,235 bytes; even spelling the two declarations
    with the template name while keeping `<string>` reorders twelve.
  - Every path we tried to include the full definition led to
    `armygrp.h`. It defines TCreatureType, and `creaturetype.h` and
    `creaturetype_fwd.h`, like every map editor header that uses the type,
    read it. Dreamcast's `GetArmyName` is `CreatureType.h` line 296 and
    Loki's line 294, room for the 172-line enumeration ahead of it, where
    our `creaturetype.h` has 54 lines.
  - Moving the enumeration and the creature traits into `creaturetype.h`
    (which `armygrp.h` then reads at the enumeration's old place, with
    `GetBaseCreature`, which needs `town.h`, beside its table in
    creaturetype.cpp) compiles in every image and keeps every claimed
    function's MAX, but in the campaign editor 19 objects change, 15 of
    them in symbol order, `TCampaign::_TImpl::importText` falls to CUR
    99.99 and the forced link loses its 0; in the game 8 objects change
    symbol order, rmg's functions change order and TCampaignBrief's
    constructor falls to CUR 99.82. It was reverted.
- **Library load order** (solved by `members`). Retail loads LIBCMT's
  `_ctype` between `atox` and `memcmp` (`_atol` 0x4e6af1, `_isspace`
  0x4e6b87, `_memcmp` 0x4e6bb0); the stock link loads it behind `vsprintf`.
  `_ctype.obj` defines only the `is*` functions, and `atox` needs
  `__pctype`, `__isctype` and `___mb_cur_max`, none of them its, so the
  library does not bring it in: retail's global list had `_isspace`
  between `_atoi` (first named by artifact) and `_memcmp` (first named by
  ArtifactPropsGeneralPage). Neither object's retail code calls or takes
  `isspace` (its only callers are the seven blank checks and text imports
  and the CRT's input; no absolute reference to 0x4e6b87 exists in the
  image), so the name came from a body retail discarded; any `_ctype.obj`
  name would do, since `/OPT:REF` keeps only `_isspace`. It is not one of
  the seven made a header inline: `_isspace(const CString&)` is kept
  inside HeroPrototypePropsGeneralPage (0x455d02) although EditRumorDlg,
  earlier in the link, calls it out of line, so no object defines a copy
  of it. The campaign editor compiles the same `artifact.cpp` (with `/O2`)
  and loads `_ctype` late, behind the CRT's input, which points at
  ArtifactPropsGeneralPage.cpp, but the body (likely an ordinary function
  nothing calls, as [the external-order rule](../vc6/external-order.md)
  describes) leaves nothing else to recover it by.
- **`.bss`.** Behind the data segment's 0x10 the offsets move once more
  around LIBCPMT's `ios` (+0xc, then +0x10) and to +0x20 at the communal
  statics; whether these are only alignments of that start is not
  checked.

## Map editor byte match

On 2026-12-20 a clean VC6 SP3 build reproduced all 2,134,016 bytes of
`h3maped.exe` with the original order supplied to the linker. The stock
link of the same objects differed at 1,302,991 file offsets. The
[forced link record](../../config/forced_link.h3maped.tsv) tracks the
ordered result separately.

| Source used for the forced link | Differing bytes |
| --- | ---: |
| December 19, with library member order recovered | 493,036 |
| Forward declaration in `VictoryCondition.h` | 2 |
| Same declaration and the Witch Hut mask in its original evaluation order | 0 |

[`TVCAccumulateCreature`](../../include/Editor/VictoryCondition.h) stores
a creature ID and compares IDs for equality. It needs no enumerators.
VC6 accepts `enum TCreatureType;` as a Microsoft extension. This keeps
`<string>` out of `VictoryCondition.cpp` without changing the game's army
header. The extra 28-byte locale initializer and its pointer disappear.
The following code, data and uninitialized statics then land at their
original addresses. The six other map editor objects and both campaign
editor objects that include the header stayed byte-identical.

The last two differences were immediate operands in the static initializer
for [`TWitchHut::_s_kabDefaultPotentialSkill`](../../src/Editor/ObjectSpecializations.cpp).
A new Witch Hut excludes Leadership (6) and Necromancy (12). The original
initializer pushes 6 at `0x0048f75d` and 12 at `0x0048f788`. The two
values were reversed at file offsets `0x8f75e` and `0x8f789`. VC6 evaluates
the right operand of this bitset expression first. Putting Leadership on
the right preserves the skill mask and restores the instruction order.

With the editor objects built, run

```sh
homm3 --image h3maped link --forced
cmp build/orig/h3maped.exe build/h3maped/exe/forced/h3maped.forced.exe
sha256sum build/orig/h3maped.exe build/h3maped/exe/forced/h3maped.forced.exe
```

Both files have SHA-256
`4480fba145c9f885942cc668d4bce430fe39c0fa482d1a6e58f96318ab857a37`.
