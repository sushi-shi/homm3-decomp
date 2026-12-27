#include "Dialogs/Canvas.h"

#include "Dialogs/Desktop.h"
#include "Dialogs/Layout.h"

#include <algorithm>

namespace dialogs {
namespace {

const Cursor kArrow;

}

i32 Canvas::ScrollBar::after(ScrollStep step, i32 to, i32 line) const
{
    i32 next = to;
    switch (step) {
    case ScrollStep::LineBack:
        next = position - line;
        break;
    case ScrollStep::LineOn:
        next = position + line;
        break;
    case ScrollStep::PageBack:
        next = position - page;
        break;
    case ScrollStep::PageOn:
        next = position + page;
        break;
    case ScrollStep::To:
        break;
    }
    return std::clamp(next, 0, std::max(range - page, 0));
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
