#ifndef HOMM3_SYSTEMCURSORS_H
#define HOMM3_SYSTEMCURSORS_H

#include "fixed_ints.h"
#include "platform.h"
#include "Platform/Pointer.h"

class CSprite;

// Pointers of the window system made from the frames of the game's pointer
// sprites (Graphics.SystemCursors). The window system draws the pointer: it
// moves at the desktop's pace whatever the game is doing and leaves no trace
// on the picture. Each frame keeps its look and its click point, scaled with
// the picture of the screen in the window, to at most 128 pixels a side.
//
// With the HD settings the game uses them when Graphics.SystemCursors is
// on, and always in mode 5.
bool SystemCursorsWanted();

// The pointers made so far, one for each frame of each pointer set.
class TSystemCursors {
public:
    TSystemCursors();
    ~TSystemCursors();

    // The pointer of a frame of a pointer set, made on first use at the
    // scale of that moment; hotSpot is the frame's click point. NULL when
    // the system cannot make it.
    platform::PointerPicture Get(CSprite& sprite, i32 set, i32 frame, POINT hotSpot);
    // Whether the picture in the window has another size than when the first
    // pointer was made.
    bool ScaleChanged() const;
    // Release every pointer made; the next Get makes it again.
    void Clear();

private:
    enum { SETS = 6, FRAMES = 144 };
    platform::PointerPicture m_cursor[SETS][FRAMES];
    // What the pointers were made for.
    i32 m_pictureWidth;
    i32 m_pictureHeight;
};

#endif
