// What the map editor's sources share beyond the precompiled MFC header,
// read by each of them right behind stdafx.h. The editor's headers spell
// the library's names without std:: and use the sized integer names, so
// nearly every source needs the whole block. terrain.h's ten masks are not
// here: each object that runs them includes terrain.h itself, right behind
// this header, as the game's do.
#ifndef HOMM3_EDITOR_COMMON_H
#define HOMM3_EDITOR_COMMON_H

#include <bitset>
#include <string>
#include <vector>

using namespace std;

#include "fixed_ints.h"
#include "exceptions.h"

// The sized integer names of the editor's source.
typedef u8 ubyte;
typedef u16 uword;

// A 15-bit editor colour, five bits each of red, green and blue:
//
//     bit   15   14..10   9..5    4..0
//           .    red      green   blue
typedef uword TColor;

#endif
