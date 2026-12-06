// common.h - what the map editor's sources share beyond the precompiled MFC
// header, read by each of them right behind stdafx.h. The editor's headers
// spell the library's names without std:: and use the sized integer names, so
// nearly every source needs the whole block; it is compiled in each source's
// own stream, outside the precompiled header (see stdafx.h).
//
// No header of this tree is common to exactly the objects that run them.
#ifndef HOMM3_EDITOR_COMMON_H
#define HOMM3_EDITOR_COMMON_H

#include <bitset>
#include <string>
#include <vector>

// The editor's source spells the library's names without std::.
using namespace std;

#include "exceptions.h"

// The sized integer names of the editor's source.
typedef unsigned char ubyte;
typedef unsigned short uword;

// A 15-bit (5:5:5) editor colour: TGUIGameObject::miniMapColor returns it.
typedef uword TColor;

#endif
