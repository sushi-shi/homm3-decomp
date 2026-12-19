// What the map editor's sources share beyond the precompiled MFC header,
// read by each of them right behind stdafx.h. The editor's headers spell
// the library's names without std:: and use the sized integer names, so
// nearly every source needs the whole block. terrain.h's ten masks are not
// here: each object that runs them includes terrain.h itself, right behind
// this header, as the game's do.
//
// Evidence: The original name, and whether it was one header, is unknown;
// it is compiled in each source's own stream, outside the precompiled
// header (see stdafx.h). Loki's stdafx.h includes the masks, but h3maped
// runs no mask initializer in the objects compiled from its copies of the
// campaign editor's shared sources (Editor\TownTypeTraits.cpp beside
// CampaignEditor\TownTypeTraits.cpp in the two images' RTTI names), and no
// header of this tree is common to exactly the objects that run them
// (h3maped GameMap.cpp 0x41e5c5: ten guarded bitset<10>(1) << K bodies).
#ifndef HOMM3_EDITOR_COMMON_H
#define HOMM3_EDITOR_COMMON_H

#include <bitset>
#include <string>
#include <vector>

// Evidence: Loki's port compiles the same text against SGI's global
// names.
using namespace std;

#include "exceptions.h"

// The sized integer names of the editor's source.
//
// Evidence: Loki's __PRETTY_FUNCTION__ texts spell uword (Tile.cpp's
// drawing functions take a uword* buffer) and assert texts spell
// numeric_limits< ubyte >.
typedef unsigned char ubyte;
typedef unsigned short uword;

// A 15-bit editor colour, five bits each of red, green and blue:
//
//     bit   15   14..10   9..5    4..0
//           .    red      green   blue
//
// Evidence: TGUIGameObject::miniMapColor returns it.
typedef uword TColor;

#endif  /* HOMM3_EDITOR_COMMON_H */
