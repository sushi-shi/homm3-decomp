# Victor Image Processing Library 4.12

The Victor Image Processing Library (Catenary Systems) is third-party code
that retail links statically: a Visual C++ 5.0 archive, whose objects sit
behind the game's own in every image (`HEROES3.EXE` 0x603590..0x604823, and
both editors). The game reads PCX files through it (`pcxinfo`, `allocimage`,
`loadpcx`, `flipimage`, `freeimage`).

No upstream source is available. Unlike every other directory of `vendor/`,
the sources here are **reconstructed from the retail objects**, as the
project's own sources are: they carry `VA()`/`DATA()` claims, are compiled
with Visual C++ 5.0 SP3 (`compiler = "msvc5.0"` in `config/units*.toml`) and
are compared with retail byte for byte. The library is C (docs/vc6/victor-library.md,
"Primary Victor sources"); `viccore.c` is compiled as C under its original
module name. The other file names are still ours.

- `pcx.h`: the library's interface as the callers see it (`imgdes`,
  `PcxData` and the entry points; the Dreamcast type stream names the
  members).
- `victor.h`: declarations the reconstructed sources share.
- `victor*.cpp`: one file per retail object.

## Version

Retail carries no version string for the library. The directory is named
after the closest build available: Victor 32-bit DLL 4.12 (FileVersion of
`repfiles98.dll` and `mm35.dll`, built 1997-02-03). The period DLLs parsed
for this (docs/vc6/victor-library.md, "Period copies of the library") read
4.05 (`corel8`, 1995), 4.08 (`dv95_124`, 1996), 4.10 (`demvic32`, 1996),
4.12 (1997) and 5.00 (`radtools`, 1999).

What the evidence supports:

- Retail's library is of the 1995-97 generation: `loadpcx` and `pcxinfo`
  use OpenFile, `_llseek`, `_lread` and `_lclose`, and the allocation worker
  reaches CreateDIBSection through a pointer. The 5.00 build uses
  CreateFileA and imports CreateDIBSection directly.
- 4.12 is the only available build whose KERNEL32 imports fit both editors'
  dropped imports (4.10's JPEG lacks IsBadHugeReadPtr; 5.00 lacks `_lwrite`).

Its limit: every available version, 4.12 included, leaves the editors one or
two GDI32 imports over retail. Retail's library may therefore be a nearby
4.1x build rather than 4.12 itself. The functions reconstructed from 4.12
code are its version of each function, not proven retail bytes; only the
retained functions are compared with retail.

See [docs/vc6/victor-library.md](../../docs/vc6/victor-library.md).
