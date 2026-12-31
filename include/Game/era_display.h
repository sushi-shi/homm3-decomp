#ifndef HOMM3_ERA_DISPLAY_H
#define HOMM3_ERA_DISPLAY_H

#include "screengeometry.h"

namespace Era {
// The mods need no screen of their own: they draw on the game's
// (gScreen), and every place is a place on the screen. A window laid out
// for 800 x 600 stands on the canvas, at gScreen.originX and originY.
//
// The wide panels of the launcher: without HD's large screen the game
// then opens one of this size (InitScreenGeometry), which has room for
// the bars beside the battle.
//
//    0                    1280
//    +-----------------------+
//    |    (240,49)           |
//    |    +-------------+    |
//    |   S| battle      |Q   |
//    |    |   window    |    |
//    |    +-------------+    |
//    +-----------------------+ 720
enum { WideWidth = 1280, WideHeight = 720 };
// The player asked for the wide panels and plays with mods. Known once
// setupProfile() has run, before the screen is measured.
bool wideBattles();
// The screen has room for the spell bar and the turn bar beside the battle
// window (gScreen.battleX, battleY) and for the large options window.
enum { PanelsWidth = 1076, PanelsHeight = 630 };
inline bool roomForPanels()
{
    return gScreen.width >= PanelsWidth && gScreen.height >= PanelsHeight;
}
}

#endif
