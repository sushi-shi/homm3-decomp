#ifndef HOMM3_CURSOR_H
#define HOMM3_CURSOR_H

#include "fixed_ints.h"

class CMapChange;

void SendMapChange(CMapChange* pMapChange);

// HD's movement at 60 frames a second (UI.AdvMgr.HigherFPS): whether a
// hero's steps and the scrolling map are drawn that way now.
bool SmoothMovementIsOn();

// When frame `frame` of such a movement ends, in milliseconds after its
// start: 17, 33, 50, 67...
inline i32 SmoothFrameTime(i32 frame)
{
    return (frame * 100 + 3) / 6;
}

#endif
