#ifndef HOMM3_DRAWFIX_H
#define HOMM3_DRAWFIX_H

// The original's partial redraws leave wrong pixels: shadows blended
// again over pixels that were not restored, among others. The fixes
// change nothing but pixels. A build can always have them with
// HOMM3_FIX_DRAWING, as those for Linux, a Mac and the web do; otherwise
// they come with HOMM3_FIX_BUGS (docs/optional-fixes.md, Drawing).
#ifndef HOMM3_FIX_DRAWING
#if HOMM3_FIX_BUGS
#define HOMM3_FIX_DRAWING 1
#else
#define HOMM3_FIX_DRAWING 0
#endif
#endif

#endif
