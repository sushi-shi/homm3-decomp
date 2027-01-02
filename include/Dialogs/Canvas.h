// An area of a window that the program draws itself: the map, a ruler, the
// object palette. It hears the pointer and can have scroll bars.
//
//     +-----------------+--+
//     |                 |^ |
//     |  client()       |# |   kScrollsDown
//     |                 |v |
//     +-----------------+--+
//     |<    ###        >|  |   kScrollsAcross
//     +-----------------+--+
//
// With kFrame a line runs around it all. Places on a canvas are pixels from
// the corner of its client area.
#ifndef HOMM3_DIALOGS_CANVAS_H
#define HOMM3_DIALOGS_CANVAS_H

#include "Platform/Utf8.h"

#include "Dialogs/Control.h"

namespace dialogs {

struct Point {
    i32 x = 0;
    i32 y = 0;
};

inline bool operator==(Point left, Point right)
{
    return left.x == right.x && left.y == right.y;
}

inline bool operator!=(Point left, Point right)
{
    return !(left == right);
}

// What a canvas draws with. Colors have red in the lowest byte and the
// opacity in the highest, as in an Image. What lies beyond the client area is
// cut off.
class Drawing {
public:
    virtual ~Drawing() = default;

    virtual void fill(const Rect& area, u32 color) = 0;
    // The editors' own pixels (imageFrom15Bit), in their size at a place. The
    // version changes with the pixels.
    virtual void picture(Point at, const u16* pixels, i32 width, i32 height, i32 pitch, u32 version) = 0;
    // One line in the middle of an area. A turned one reads upwards.
    enum class Turn : u8 { None, Up };
    virtual void text(const Rect& area, const utf8::Text& text, u32 color, Turn turn = Turn::None) = 0;
};

// How the pointer looks: one of the system's, or a picture of the program's.
struct Cursor {
    enum class Shape : u8 { Arrow, NoEntry, Picture };

    Shape shape = Shape::Arrow;
    Image image;
    Point hotspot; // the pixel that points
};

enum class MouseButton : u8 { Left, Right, Middle };
enum class Axis : u8 { Across, Down };
// A step of a scroll bar: its arrows, the room beside its thumb, the thumb.
enum class ScrollStep : u8 { LineBack, LineOn, PageBack, PageOn, To };

class Canvas : public Control {
public:
    // Its style can be kFrame, kScrollsAcross and kScrollsDown.
    explicit Canvas(u32 style = 0);
    ~Canvas() override;

    // The part inside the frame and the scroll bars, from the canvas's corner.
    Rect client() const;

    // page units of range are in sight, from position on. The canvas moves
    // nothing by itself: onScroll decides.
    struct ScrollBar {
        i32 range = 0;
        i32 page = 0;
        i32 position = 0;

        bool canScroll() const { return page < range; }
        // Where a step leads, no further than to an end. to is the place of
        // the thumb, and an arrow goes by a line.
        i32 after(ScrollStep step, i32 to, i32 line = 1) const;
    };
    const ScrollBar& scrollBar(Axis axis) const { return m_scrollBars[static_cast<size_t>(axis)]; }
    void setScrollBar(Axis axis, const ScrollBar& bar) { m_scrollBars[static_cast<size_t>(axis)] = bar; }
    // Takes a bar away, which leaves its room to the client area, or puts it back.
    void showScrollBar(Axis axis, bool shown) { change(axis == Axis::Across ? kScrollsAcross : kScrollsDown, shown); }

    // The cursor over the canvas, and wherever the pointer is while the canvas
    // has captured it. It must last as long as the canvas.
    void setCursor(const Cursor& cursor) { m_cursor = &cursor; }
    const Cursor& cursor() const { return *m_cursor; }
    // The words beside a pointer that rests on the canvas.
    void setTip(const utf8::Text& tip) { m_tip = tip; }
    const utf8::Text& tip() const { return m_tip; }

    Point pointer() const { return m_pointer; }
    // Whether the pointer is on the client area and nothing covers it there.
    bool isPointerOver() const { return m_over; }

    // The pointer is this canvas's alone, wherever it goes, until
    // releaseCapture, another canvas's capture or a dialog that opens.
    void capture();
    void releaseCapture();
    bool hasCapture() const;

    // Draws the client area. It is called for each picture of the window and
    // must leave the window's other controls as they are.
    virtual void onPaint(Drawing& drawing) = 0;

    // The player's. A button counts where the pointer is.
    void movePointer(Point at, bool over);
    void pressButton(MouseButton button, u32 modifiers = 0) { onButtonDown(button, modifiers); }
    void releaseButton(MouseButton button) { onButtonUp(button); }
    // The left button goes down again soon after a click at the same place.
    void doubleClick() { onDoubleClick(); }
    // Towards the player is negative.
    void turnWheel(i32 notches, u32 modifiers = 0) { onWheel(notches, modifiers); }
    // position is that of the thumb, for ScrollStep::To.
    void scroll(Axis axis, ScrollStep step, i32 position = 0) { onScroll(axis, step, position); }

protected:
    // On the client area, and anywhere while the canvas has the pointer.
    virtual void onPointerMoved(Point) {}
    virtual void onPointerLeft() {}
    virtual void onButtonDown(MouseButton, u32) {}
    virtual void onButtonUp(MouseButton) {}
    virtual void onDoubleClick() {}
    virtual void onWheel(i32, u32) {}
    virtual void onScroll(Axis, ScrollStep, i32) {}
    // The end of a capture, also by the canvas's own releaseCapture.
    virtual void onCaptureLost() {}
    // A key while it has the pointer. The program's shortcuts rest meanwhile.
    virtual void onKey(KeyPress) {}

private:
    friend class Desktop;

    ScrollBar m_scrollBars[2];
    const Cursor* m_cursor;
    utf8::Text m_tip;
    Point m_pointer;
    bool m_over = false;
};

}

#endif
