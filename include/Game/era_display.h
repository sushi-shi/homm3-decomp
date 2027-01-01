#ifndef HOMM3_ERA_DISPLAY_H
#define HOMM3_ERA_DISPLAY_H

#include "screen.h"

class Bitmap16Bit;
class heroWindow;

namespace Era {
// Coordinates in the game and in saved pictures still refer to the central 800 x 600.
// The physical client has room for the two ERA panels when the player asks for it.
//
//    0                    1280
//    +-----------------------+
//    |    (240,60)           |
//    |    +-------------+    |
//    |   S|    field    |Q   |
//    |    +-------------+    |
//    +-----------------------+ 720
enum { WideWidth = 1280, WideHeight = 720 };
void chooseDisplay();
void fitWindow(int& x, int& y, int width, int height);
int fieldLeft();
int fieldTop();
inline int displayWidth() { return SCREEN_WIDTH + 2 * fieldLeft(); }
inline int displayHeight() { return SCREEN_HEIGHT + 2 * fieldTop(); }
inline bool roomForPanels(int width, int height) { return width >= 1076 && height >= 630; }

// The rest of the display in client coordinates. Only valid until the next blit.
Bitmap16Bit* battleDisplay();
// The changed rectangle is relative to the field and may lie outside it.
void updateMargin(int x, int y, int width, int height);

// A modal window entered from a battle bar may straddle the edge of the field.
// The spell chooser can itself open a description at the pointer.
class MarginPopup {
public:
    MarginPopup();
    ~MarginPopup();
};
bool marginPopup();

// While the widgets draw, give them a view of the entire back buffer. Restore
// the normal coordinate system before a blit, which releases the surface lock.
class MarginDrawing {
    heroWindow* m_window;
    Bitmap16Bit* m_field;
    bool m_update;
    int m_left, m_top, m_width, m_height;
    void start(heroWindow& window, int x, int y, int width, int height, bool& update);

public:
    MarginDrawing(heroWindow& window, bool& update);
    MarginDrawing(heroWindow& parent, int x, int y, int width, int height, bool& update);
    ~MarginDrawing();
};
}

#endif
