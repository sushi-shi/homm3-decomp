// stdafx.h - the map editor's common header, included first by every
// editor object (C:\Dev\Heroes 3 Exp 2\Editor\). An MFC 4.2 AppWizard
// application: the static SP3 NAFXCW library supplies CWinApp, the frame,
// document and view classes, the property sheets and the OLE control
// container that InitInstance enables. Loki's port replaced these headers
// with a GTK+ shim under the same name.
//
// terrain.h's ten masks are not here, although Loki's stdafx.h includes
// them: retail h3maped runs no mask initializer in the objects compiled from
// its copies of the campaign editor's shared sources (Editor\TownTypeTraits.cpp
// beside CampaignEditor\TownTypeTraits.cpp in the two images' RTTI names),
// so the map editor's stdafx.h cannot carry them. No header of this tree is
// common to exactly the objects that run them, so each mask-running object
// includes terrain.h itself, right behind this header, as the game's do
// (h3maped GameMap.cpp 0x41e5c5: ten guarded bitset<10>(1) << K bodies).
#ifndef HOMM3_EDITOR_STDAFX_H
#define HOMM3_EDITOR_STDAFX_H

#define VC_EXTRALEAN

#include <afxwin.h>
#include <afxext.h>
#include <afxdisp.h>
#include <afxdtctl.h>
#include <afxcmn.h>

#include <bitset>
#include <string>
#include <vector>

// The editor's source spells the library's names without std:: (Loki's
// port compiles the same text against SGI's global names).
using namespace std;

#include "exceptions.h"

// The sized integer names of the editor's source: Loki's
// __PRETTY_FUNCTION__ texts spell uword (Tile.cpp's drawing functions take
// a uword* buffer) and assert texts spell numeric_limits< ubyte >.
typedef unsigned char ubyte;
typedef unsigned short uword;

// A 15-bit (5:5:5) editor colour: TGUIGameObject::miniMapColor returns it.
typedef uword TColor;

#endif  /* HOMM3_EDITOR_STDAFX_H */
