# Victor Image Processing Library 4.11

The game links Catenary Systems' Victor Image Processing Library
statically. It uses five entry points to read PCX files, `pcxinfo`,
`allocimage`, `loadpcx`, `flipimage` and `freeimage`.

The Win32 sources here are **reconstructed**. The C files correspond
to individual library members. They compile with Visual C++ 5.0 SP3
(`compiler = "msvc5.0"` in `config/units*.toml`). The 1993 DOS library
supplies module names where known.

- `pcx.h` declares the game's interface, including `savepcx` for the
  unused `Bitmap8Bit` exporter. Dreamcast type records name the members
  of `imgdes` and `PcxData`.
- `victor.h` contains the other shared declarations and image macros.
  Public names and calling conventions follow the 4.11 `VICDEFS.H`.
  The DOS objects name some private helpers. Their Win32 spellings
  are inferred from the corresponding calls and data flow.

Complete keeps 18 functions from `viccore.c`, `flip.c`, `savepcx.c`
and `onebit.c`. It also keeps eight lock cleanups and associated data
from `wtavg.c`, `cover.c`, `colproc.c`, `prtimage.c`, `savejpg.c`,
`savetif.c`, `savetga.c` and `savebmp.c`. Its linker discards unused
functions with `/OPT:REF`.

Chinese SoD 3.1 retains 191 functions, including code for formats
the game never opens. Its `OD_ADDRESS` claims give us a direct byte
comparison for many routines that Complete discards. Period builds
of the DLL provide additional evidence for helper calls and functions
neither executable retains.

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
