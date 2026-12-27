#include "Dialogs/Canvas.h"

#include "Dialogs/Desktop.h"
#include "Dialogs/Layout.h"

namespace dialogs {
namespace {

const Cursor kArrow;

}

Canvas::Canvas(u32 style) : Control({ Kind::Canvas, 0, {}, style, "" }), m_cursor(&kArrow) {}

Canvas::~Canvas()
{
    Desktop::drop(*this);
}

Rect Canvas::client() const
{
    const i32 edge = has(kFrame) ? 1 : 0;
    return { edge, edge, rect().width - 2 * edge - (has(kScrollsDown) ? i32{ kScrollBar } : 0),
             rect().height - 2 * edge - (has(kScrollsAcross) ? i32{ kScrollBar } : 0) };
}

void Canvas::capture()
{
    Desktop::current().setCaptured(this);
}

void Canvas::releaseCapture()
{
    if (hasCapture())
        Desktop::current().setCaptured(nullptr);
}

bool Canvas::hasCapture() const
{
    return Desktop::current().captured() == this;
}

void Canvas::movePointer(Point at, bool over)
{
    const bool left = m_over && !over;
    m_pointer = at;
    m_over = over;
    if (over || hasCapture())
        onPointerMoved(at);
    if (left)
        onPointerLeft();
}

}
