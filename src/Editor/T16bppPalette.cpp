// The editor's 16-bit palette: only the 5:5:5 conversion the map windows
// call.
#include "Editor/stdafx.h"
#include "Editor/common.h"

#include "va.h"
#include "Editor/T16bppBitmap.h"
#include "Editor/T16bppPalette.h"

// Keep the top five bits of each channel:
//
//     red   rrrrr...      green ggggg...      blue  bbbbb...
//     entry 0 rrrrr ggggg bbbbb
unsigned short T16bppPalette::rgbToEntry(const TRGB& rgb)
{
    typedef T16bppBitmapBase<unsigned long> Format;
    return ((rgb.red >> (8 - Format::redBits())) << Format::redShift())
         | ((rgb.green >> (8 - Format::greenBits())) << Format::greenShift())
         | ((rgb.blue >> (8 - Format::blueBits())) << Format::blueShift());
}
