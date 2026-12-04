# Victor Image Processing Library

The Victor Image Processing Library (Catenary Systems) is third-party code
that retail links statically: a Visual C++ 5.0 archive, whose objects sit
behind the game's own in every image (`HEROES3.EXE` 0x603590..0x604823, and
both editors). The game reads PCX files through it (`pcxinfo`, `allocimage`,
`loadpcx`, `flipimage`, `freeimage`).

No upstream source is available. Unlike every other directory of `vendor/`,
the sources here are **reconstructed from the retail objects**, as the
project's own sources are: they carry `VA()`/`DATA()` claims, are compiled
with Visual C++ 5.0 SP3 (`compiler = "msvc5.0"` in `config/units*.toml`) and
are compared with retail byte for byte. The file names are ours.

- `pcx.h`: the library's interface as the callers see it (`imgdes`,
  `PcxData` and the entry points; the Dreamcast type stream names the
  members).
- `victor.h`: declarations the reconstructed sources share.
- `victor*.cpp`: one file per retail object.

See [docs/vc6/victor-library.md](../../docs/vc6/victor-library.md).
