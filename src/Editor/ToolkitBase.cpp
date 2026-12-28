// The toolkit and tool bar bases.
#include "Editor/ToolkitBase.h"

#include "Dialogs/Desktop.h"
#include "Editor/ProgramPictures.h"

TToolkitBaseToolBar::TToolkitBaseToolBar(i32 id) : Toolbar(dialogs::Desktop::current().resources().toolbar(id))
{
    setPictures(getToolbarPictures(id));
}

TToolkitBase::TToolkitBase(i32 id) : Dialog(id)
{
}

void TToolkitBase::_addLabel(i32 id, const std::string& text)
{
    control(id).setText(text);
    _m_stack.push_back(&control(id));
}

void TToolkitBase::_addToolBar(i32 id)
{
    _m_stack.push_back(&adopt(std::make_unique<TToolkitBaseToolBar>(id)));
}

// Lay the stack out from the place that the dialog template gives its label:
//
//     left
//     |
//     Brush                      <- top
//     [ ][ ][ ][ ]                  as many buttons in a row as fit
//     Terrain type
//     [ ][ ][ ][ ]
//     [ ][ ][ ][ ]
//     [ ][ ]
//                                   each step a margin of 3 dialog units
void TToolkitBase::onSize()
{
    const dialogs::Rect start = dialogs::toPixels({ 7, 7, 0, 3 });
    const i32 width = rect().width - 2 * start.x;
    i32 y = start.y;
    for (dialogs::Control* pControl : _m_stack) {
        const auto* pToolBar = dynamic_cast<dialogs::Toolbar*>(pControl);
        const i32 height = pToolBar != nullptr ? pToolBar->heightFor(width) : pControl->rect().height;
        pControl->setRect({ start.x, y, width, height });
        y += height + start.height;
    }
}
