// T16bppPalette.cpp - the editor's 16-bit palette.
//
// The object reaches <istream>, as stdafx.h's <string> does. The campaign
// editor links the object too and drops its one function, which nothing
// there calls.
#include "Editor/stdafx.h"
#include "Editor/common.h"

#include "Editor/T16bppBitmap.h"
#include "Editor/T16bppPalette.h"

unsigned short T16bppPalette::rgbToEntry(const TRGB& rgb)
{
    typedef T16bppBitmapBase<unsigned long> Format;
    return ((rgb.red >> (8 - Format::redBits())) << Format::redShift())
         | ((rgb.green >> (8 - Format::greenBits())) << Format::greenShift())
         | ((rgb.blue >> (8 - Format::blueBits())) << Format::blueShift());
}
