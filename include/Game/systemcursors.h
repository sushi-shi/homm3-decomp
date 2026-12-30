#ifndef HOMM3_SYSTEMCURSORS_H
#define HOMM3_SYSTEMCURSORS_H

#include "fixed_ints.h"
#include "platform.h"

class CSprite;

// Windows cursors made from the frames of the game's pointer sprites
// (Graphics.SystemCursors). Windows draws the pointer: it moves at the
// desktop's pace whatever the game is doing and leaves no trace on the
// picture. Each frame keeps its look and its click point, scaled with
// the picture of a resizable window, or by the display's pixels per inch
// above 96, to at most 128 pixels a side.
//
// With the HD settings the game uses them when Graphics.SystemCursors is
// on, and always in mode 5; never under Wine inside gamescope, where the
// game draws its own pointer.
bool SystemCursorsWanted();

// The cursors made so far, one for each frame of each pointer set.
class TSystemCursors {
public:
    TSystemCursors();
    ~TSystemCursors();

    // The cursor of a frame of a pointer set, made on first use at the
    // pointer scale of that moment; hotSpot is the frame's click point.
    // NULL when Windows cannot make it.
    HCURSOR Get(CSprite& sprite, i32 set, i32 frame, POINT hotSpot);
    // Destroy every cursor made; the next Get makes it again.
    void Clear();

private:
    enum { SETS = 6, FRAMES = 144 };
    HCURSOR m_cursor[SETS][FRAMES];
};

#endif
