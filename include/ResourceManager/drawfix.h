#ifndef HOMM3_DRAWFIX_H
#define HOMM3_DRAWFIX_H

// The original's partial redraws leave wrong pixels: shadows blended
// again over pixels that were not restored, among others. The fixes
// change nothing but pixels, so the port always has them. The Win32
// programs draw as the original does unless HOMM3_FIX_BUGS is on
// (docs/optional-fixes.md, Drawing).
#if HOMM3_FIX_BUGS || !defined(_WIN32)
#define HOMM3_FIX_DRAWING 1
#else
#define HOMM3_FIX_DRAWING 0
#endif

#endif
