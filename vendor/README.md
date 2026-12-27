# Vendor dependencies

This directory contains the third-party source the programs are built with:
zlib for the game and the editors, and Victor for the editors. The game's
window, sound and movies come from SDL3 and FFmpeg, which are not kept here
(docs/porting.md).

`zlib-1.1.3/` is the RETAIL zlib source: the official zlib 1.1.3 release plus
NWC's two deviations and one `#ifndef` for current compilers, all in `gzio.c`,
applied in place and recorded in `zlib-1.1.3/gzio.c.patch`: the tree holds the
target state, the `.patch` documents the delta from the official release.

- Retail's `check_header` compares signed (`jl` at va 0x6064b5) where every
  official zlib 1.0.4-1.2.1 declares `uInt len` (unsigned `jb`) - proven by
  a VC6 compile experiment; the retail bytes bound that edit to this single
  site.
- The library defines `errno`. It was compiled single-threaded (`/ML`), so
  `<errno.h>` gives gzio.c a plain `extern int errno`, and the game's
  multithreaded runtime has no such variable. Retail has the cell
  (0x6ab15c, four gzio references) as a contribution of the zlib archive,
  between Victor's data and the C++ runtime's, and no extra archive member.
  The image proves an explicit definition in one of the fourteen members;
  that it is gzio.c (the one file NWC edited and the only user), and where
  in the file it stands, are inferred.
- `#ifndef errno` around that definition is ours. In a current C runtime
  `errno` is a macro for a function call, and the definition does not compile.

Nothing else may be reformatted,
patched, or annotated; project macros never enter this tree. The official
`zlib-1.1.3.tar.gz` SHA-256 is
`cae5847bc0e1cf113d3f70d037400da3e47c2e2b7b1c96b0b08447a5fbb906f4`.

