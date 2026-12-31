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
    // Six frames take 100 ms. The time is rounded to the nearest one.
    const i32 frames = 6;
    const i32 framesTime = 100;
    return (frame * framesTime + frames / 2) / frames;
}

#endif
