// playvideo.cpp - E:\gamedcs\playvideo.cpp
//
// Retail links a functionless object between philai and puzzlewindow: the
// initializer 0x52bda0 of a 16-byte vector at .bss 0x69ccd8 (allocator
// byte, three zeroed words), its cleanup 0x52bdd0 and the <string> guard
// 0x52bdf0; no terrain masks, no .data or .rdata. Dreamcast's roster has
// two modules in that slot: playvideo.obj (playVideoDll, a WinCE video DLL
// loader that Complete does not have; config/source/dc_only.tsv) and
// precompiledheaders.obj, which contributes nothing there. The unit takes
// the first name. If the second was linked into retail as well, the guard
// may be its contribution and this source's vector came without <string>;
// the two readings produce the same bytes.
//
// The cleanup is emitted without a frame, as VC6 does only for an
// internal-linkage vector of a trivially destructible element. No retail
// code reads the object: the element type is unknown and `int` stands in
// for it, any trivially destructible type giving the same bytes.
#include "va.h"

#include <string>
#include <vector>

#include "playvideo.h"

// PLACEHOLDER in two respects: the element type (`int`) and the name are
// unknown; only "an internal-linkage vector of a trivially destructible
// element, defined in the object linked here" is proven. The guard this
// unit runs behind it may instead be the contribution of the
// precompiled-header stub Dreamcast links between playvideo and
// puzzlewindow.
DATA(0x0069ccd8) static std::vector<int> g_unnamed69ccd8;
