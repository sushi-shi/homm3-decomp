#ifndef HOMM3_SCREENBUFFERS_H
#define HOMM3_SCREENBUFFERS_H

#include "fixed_ints.h"
#include "platform.h"

class Bitmap16Bit;

// The screen of a presenter that shows a copy of what the game draws, so
// that the software pointer can be drawn over it and taken away again
// without touching the buffer the game is drawing into:
//
//     back (the game draws) --Take--> front --+ pointer, Compose--> shown
//
// The pictures have the screen's size and the game's pixel format; their
// 16-bit pixels are RGB565 whatever the desktop uses.
class TScreenBuffers {
public:
    TScreenBuffers();
    ~TScreenBuffers();

    // Make the pictures, black, and point InitWin and the window manager's
    // screen bitmap at the back one.
    void Open();
    void Close();
    bool IsOpen() const { return m_back != NULL; }

    // Take over a rectangle the game has drawn. False when it has no part
    // on the screen; else changed is that part.
    bool Take(const RECT& rect, RECT& changed);
    // The rectangle, which lies on the screen, as it is shown: with the
    // pointer over it.
    const Bitmap16Bit& Compose(const RECT& rect);
    // The picture as shown last.
    const Bitmap16Bit& Shown() const { return *m_shown; }

private:
    TScreenBuffers(const TScreenBuffers&);
    TScreenBuffers& operator=(const TScreenBuffers&);

    Bitmap16Bit* m_back;
    Bitmap16Bit* m_front;
    Bitmap16Bit* m_shown;
};

// The part of a rectangle that lies on the screen; false when there is
// none.
bool ClipToScreen(const RECT& rect, RECT& clipped);

#endif
