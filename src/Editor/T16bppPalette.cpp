// The editor's 16-bit palette: only the 5:5:5 conversion the map windows
// call.
//
// Evidence: h3maped 0x406562..0x4065a0, between ArtifactsDlg.cpp and
// BlackBox.cpp; Loki h3maped object 6, whose file name follows the class.
// The object reaches <istream>, as stdafx.h's <string> does: it runs its
// std::ctype<wchar_t>::id guard behind rgbToEntry (h3maped 0x4065a0). The
// campaign editor links the object too and drops its one function, which
// nothing there calls (/OPT:REF): the guard alone is left at h3ccmped
// 0x403280, between ArtifactTraits.cpp's guard and Campaign Editor.cpp.
#include "Editor/stdafx.h"
#include "Editor/common.h"

#include "va.h"
#include "Editor/T16bppBitmap.h"
#include "Editor/T16bppPalette.h"

// Keep the top five bits of each channel:
//
//     red   rrrrr...      green ggggg...      blue  bbbbb...
//     entry 0 rrrrr ggggg bbbbb
VA(0x0040657e, 0x22)
unsigned short T16bppPalette::rgbToEntry(const TRGB& rgb)
{
    typedef T16bppBitmapBase<unsigned long> Format;
    return ((rgb.red >> (8 - Format::redBits())) << Format::redShift())
         | ((rgb.green >> (8 - Format::greenBits())) << Format::greenShift())
         | ((rgb.blue >> (8 - Format::blueBits())) << Format::blueShift());
}
