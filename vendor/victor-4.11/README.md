# Victor Image Processing Library 4.11

The Victor Image Processing Library (Catenary Systems) is third-party code
that retail links statically: a Visual C++ 5.0 archive, whose objects sit
behind the game's own in every image (`HEROES3.EXE` 0x603590..0x604823, and
both editors). The game reads PCX files through it (`pcxinfo`, `allocimage`,
`loadpcx`, `flipimage`, `freeimage`).

No upstream source of the Win32 library is available. Unlike every other
directory of `vendor/`, the sources here are **reconstructed from the retail
objects**, as the project's own sources are: they carry `VA()`/`DATA()`
claims, are compiled with Visual C++ 5.0 SP3 (`compiler = "msvc5.0"` in
`config/units*.toml`) and are compared with retail byte for byte.

The library is C (docs/vc6/victor-library.md, "Primary Victor sources"):
every member is a `.c` file compiled by VC5's C compiler, one per retail
object, under the module name the 1993 DOS library gives it where that is
known.

- `pcx.h`: the library's interface as the game sees it (`imgdes`,
  `PcxData` and five entry points; the Dreamcast type stream names the
  members).
- `victor.h`: the rest of what the members share. Names, parameter names
  and calling conventions follow the library's own header (`VICDEFS.H` of
  the 4.11 build) where it declares them; the other internal names are ours
  (`victor...`, `g_victor...`).
- `viccore.c`, `flip.c`, `savepcx.c`, `onebit.c`: the members with retail
  code (24 functions).
- `wtavg.c`, `cover.c`, `colproc.c`, `prtimage.c`, `savejpg.c`,
  `savetif.c`, `savetga.c`, `savebmp.c`: retail keeps each one's lock and
  lock cleanup (and tables); the rest of their code is dropped by
  `/OPT:REF`.
- `copy.c`, `resize.c`, `rgbtopal.c`, `twoimage.c`, `pack.c`, and
  `victor_mediancut.c`, `victor_colorreduce.c`, `victor_palconv.c`,
  `victor_palette.c` (module names unknown): members only dropped code
  reaches.
- `tablemod.c`, `usertab.c`: members nothing in the images reaches; LINK
  never loads them.

Functions without a retail body are reconstructed from period DLL builds
of the library (addresses in the comments, mostly of the 4.12 build
`repfiles98.dll`); they are a version's code, not proven retail bytes.

## Version

Retail carries no version string for the library. The directory is named
after the build the evidence fits, 4.11: the full `VIC32.DLL` 4.11
(1996-08-26) and its `VICDEFS.H`.

- Not 4.12 (1997-02, `repfiles98.dll`/`mm35.dll`): 4.12 adds
  `savejpgtobuffer` and its 80-byte table of memory outputs, and retail's
  `.bss` has no room for that table between the JPEG and TIFF locks.
  Retail's `savejpg` is the 4.11 form, which calls `_lwrite` and `_lclose`
  itself.
- Not 4.25 (1997-12, 1998-03) or later: those read files with CreateFileA
  and ReadFile; retail's `loadpcx` and `pcxinfo` use OpenFile, `_llseek`,
  `_lread` and `_lclose`. 5.00 imports CreateDIBSection directly; retail
  calls it through a pointer.
- Not the 4.10 and 4.11 demo builds: their JPEG reader lacks
  IsBadHugeReadPtr, which both editors' dropped imports need.
- The full 4.11 DLL fits on every count checked: each retained function's
  sequence of calls (with VC5's `/Ob2` expansions of `zeroimgdes`,
  `calc_DIBcolors_`, `updatebitmapcolortable` and `loadpcx`'s two static
  helpers), every data table retail keeps (found byte for byte in the
  DLL, the TIFF tables with VC5's 8-byte alignment between them), the lock
  and `.bss` sizes of the eight lock modules, and the imports: every import
  of the reconstructed members is one of the DLL's.

The limit of that: no static 32-bit Victor library was found, and 4.11 and
4.12 are six months apart with no build between them available. Retail's
library may be a build of that span that kept the 4.11 JPEG writer.

See [docs/vc6/victor-library.md](../../docs/vc6/victor-library.md).
