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
  `g_dwellingType` and `g_creatureGenerator1Types` in all three images, as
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
- Each object's initializers, header COMDATs and anonymous-namespace
  destructors without a retail identity are listed with their reason in
  `config/link_unplaced.<image>.tsv`. Most of the editors' initializer
  rows are one `<string>` guard (`std::ctype<unsigned short>::id`) that
  retail's object runs too. Each guard registers the empty `ret` that ICF
  keeps, and retail kept a different copy (h3ccmped 0x401ed0, h3maped
  0x45f6da), so the pair fails on that relocation alone. Counted directly,
  the editor objects run as many guards as retail (h3ccmped 36, h3maped
  157 against 158). The Libraries archive runs it in nine members, and
  retail's only in gamecontext, lodfile and textresource.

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
