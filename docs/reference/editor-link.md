# The editors' retail link lines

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
  `<yvals.h>` before any MFC header, or included none). The candidate's
  first campaign-editor object, `Army`, starts with `afx.h`. A diagnostic
  link with a first object whose `.drectve` names `libcpmt` first gives
  retail's plain `.text` order exactly (LIBCPMT, LIBCMT, imports, CTL3D32S,
  `appmodul`, victor) and lowers code-order from 165 to 151.
- Both editors link with no unresolved symbol. `creaturetype.cpp` defines
  `gDwellingType` and `g_creatureGenerator1Types` in all three images, as
  retail places them. `ResourcePropsGeneralPage.cpp` defines
  `akMapFileVersion` (0x541460, the first item in that object's `.rdata`)
  and includes `GameMap.h`, whose `extern` declaration gives the `const`
  table external linkage.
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
have no counterpart in the other image; a retail entry is located between
the functions around it. What the lists said on that date, after the
toolchain libraries' own initializers were placed
(`build/editor-link/initializers-<image>.txt` holds the full lists of that
measurement):

Campaign editor, 24 entries, 9 of retail's 346 and 15 of the candidate's 352:

- A functionless object with nothing but the guard (0x403280) links between
  `artifact` (guard 0x403250) and `CampaignEditor` (0x4032b0): the
  candidate has no such object, and its `NewCampaignDlg` runs a guard that
  retail's does not.
- `Campaign`: retail runs two `call`/`jmp` initializers (static objects
  with a destructor) at the END of the object, 0x410810 and 0x410850,
  behind its template members; the candidate's two (`_$E216`, `_$E222`)
  open the object.
- `artifact` (shared with the game): retail's two table thunks sit behind
  `makeArtifactSlotMask` and `makeArtifactComponentMask` (0x402490,
  0x402770); the candidate emits each thunk and body before the helper.
- The Libraries archive: `font`, `csprite`, `palette`, `sample`, `resource`
  and `csequence` run a guard that retail's members do not; retail runs it
  in `lodfile` (0x44a620), `gamecontext` (0x44a8c0) and `textresource`
  (0x44c750). Retail links `gamecontext` right behind `lodfile`
  (0x44a650..0x44a8c0); the candidate's archive has it behind `palette`.
- LIBCPMT's members load in another order: retail's table runs `string`,
  `locale0`, `locale`, `iostream`, `wiostrea`, `strstrea`, `wlocale`,
  `xlocale`; the candidate's `string`, `iostream`, `wiostrea`, `locale0`,
  `locale`, `strstrea`, `wlocale`, `xlocale`. This goes with the first
  object's default-library order above.
- Left by the tooling: `locale`'s, `wlocale`'s and `xlocale`'s single
  initializers (retail 0x44d1c6, 0x44f33f, 0x44f360) and NAFXCW `app3d`'s
  second one (0x47d508). Those members have no placed section beside the
  initializer, so nothing computes its address; a reviewed
  `runtime-contributions.tsv` row would.

Map editor, 210 entries, 109 of retail's and 101 of the candidate's:

- Retail runs the ten `terrain.h` masks directly before the first function
  of `objecttype` (thunks from 0x48fde5), `rmg` (0x499bf6), `rmg_river`
  (0x4b39d6), `rmg_road` (0x4b403c), `rmg_terrain` (0x4ba6b0) and
  `rmg_voronoi` (0x4cc3f5): the six sources whose game objects hold the
  same initializers deferred into their code
  ([runtime-link](../vc6/runtime-link.md)). The candidate's six run none.
  Two more runs have no candidate: before `HeroPropsSecSkillsPage`
  (0x4531d0) and inside `HeroPrototypePropsGeneralPage`'s range (0x455b4a).
- The candidate runs masks retail does not in `ArmyDlg`, `MapEditorText`,
  `MapViewingWnd`, `ResourceQuantitiesDlg`, `RoadToolkit`, `TimedEvent` and
  `VictoryCondition` (each includes `terrain.h` directly, or reaches it).
  `MapViewingWnd`, `ResourceQuantitiesDlg` and `VictoryCondition` also run a
  guard, and retail's objects end without one (`ResourceQuantitiesDlg`'s
  last function is followed by `rmg_river`'s masks).
- `TimedEvent`: retail runs two 22-byte initializers of static objects
  with a destructor (0x4c0188, 0x4c01a8) before its first function; the
  candidate has none.
- `Hero`: retail initializes `akHeroPrimarySkillTraits` and
  `akHeroSkillMasteryTraits` in ONE 21-byte function (0x44af3c: two
  load/store pairs and a `ret`); the candidate emits two 11-byte
  functions. A 22-byte constructor initializer (0x449fdd) precedes `Hero`.
- `objecttype`: retail's ten slot-traits initializers (0x4900fd..0x49025e)
  and the candidate's (`g_dirtSlotTraits` ..) have the same size and do not
  pair.
- `MapDoc` (`theObjectFactory`, retail 0x45da96) and `MiniMapWnd`
  (`s_kClientSize`, retail 0x487a9e): one initializer each whose bytes
  differ. `artifact`, the Libraries' guards and the four library
  initializers are as in the campaign editor.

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
  "Campaign Editor"). `src/objecttype.cpp` is `Editor\ObjectType.cpp` and
  `src/rmg_terrain.cpp` is `Editor\TerrainPlacement.cpp`.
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
order, 397, and the Libraries' `g_context0Sprites`, 46); `data-unplaced`
3,117 to 2,862 in the map editor.

The path also moves the order of each such object's COMDATs and statics, and
not towards retail's: the order follows the length of every path string the
compiler holds (source, include directories, the number's digits), so
`code-order` and `bss-layout` differ between checkouts at paths of different
length. [Anonymous-namespace names](../vc6/anonymous-namespace-names.md#order-follows-the-length-of-path-strings)
has the measurements.

## Resources

`src/campaign_editor/CampaignEditor.rc` and `src/editor/MapEditor.rc` are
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

## Not reconstructed yet

- The import thunk order inside a DLL (LINK sorts it with the C runtime's
  `qsort`, whose result follows the order LINK first saw each import) and
  fourteen import (1/0) and unmarked (0/0) Rich entries in each editor.
