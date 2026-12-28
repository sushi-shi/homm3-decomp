#include "Dialogs/Desktop.h"
#include "Dialogs/Layout.h"

#include <algorithm>

namespace dialogs {
namespace {

enum { kTabsId = 0x3020, kMargin = 10, kInset = 6, kButtonWidth = 100, kButtonHeight = 28, kButtonGap = 8 };

const DialogTemplate kSheet = { 0, "kSheet", 0, 0, 0, "", {} };

// The eleven pages of Map Specifications have two rows of tabs.
enum { kMostTabRows = 2 };

//     +-kMargin-----------------+
//     | tabs                    |
//     | +-kInset--------------+ |
//     | | page                | |
//     | +---------------------+ |
//     |         [ OK ] [Cancel] |
//     +-------------------------+
Rect sheetAround(i32 pageWidth, i32 pageHeight, i32 tabsHeight)
{
    return { 0, 0, pageWidth + 2 * (kInset + kMargin),
             kMargin + tabsHeight + kInset + pageHeight + kInset + kMargin + kButtonHeight + kMargin };
}

// The buttons of a page are the sheet's.
bool isPage(const DialogTemplate& dialog)
{
    return (dialog.style & (kInside | kNoClose | kNoTitle)) == 0
           && std::none_of(dialog.controls.begin(), dialog.controls.end(),
                           [](const ControlTemplate& control) { return control.id == IDOK || control.id == IDCANCEL; });
}

}

Rect roomForDialogs(const Resources& resources)
{
    Rect room{ 0, 0, 0, 0 };
    for (const DialogTemplate& dialog : resources.dialogs) {
        Rect size = toPixels({ 0, 0, dialog.width, dialog.height });
        if (isPage(dialog))
            size = sheetAround(size.width, size.height, kMostTabRows * kTabHeight);
        room.width = std::max(room.width, size.width);
        room.height = std::max(room.height, size.height);
    }
    return room;
}

void Page::onShow()
{
    // onInit has shown them the first time, and the page may have gone on
    // from there.
    if (m_shown)
        showValues();
    m_shown = true;
}

Sheet::Sheet(const std::string& title)
    : Dialog(kSheet),
      m_tabs(static_cast<TabStrip&>(adopt(makeControl({ Kind::TabStrip, kTabsId, {}, 0, "" })))),
      m_ok(static_cast<Button&>(adopt(makeControl({ Kind::PushButton, IDOK, {}, kDefault, "" })))),
      m_cancel(static_cast<Button&>(adopt(makeControl({ Kind::PushButton, IDCANCEL, {}, 0, "" }))))
{
    // The Tab key goes over the page and the buttons to the tabs.
    m_tabs.placeAfter(m_cancel);
    setText(title);
    m_ok.setText(Desktop::current().words().ok);
    m_cancel.setText(Desktop::current().words().cancel);
    onSelect(kTabsId, &Sheet::onTab);
}

void Sheet::addPage(Page& page)
{
    page.m_parent = this;
    page.m_visible = false;
    m_children.insert(std::find(m_children.begin(), m_children.end(), &m_ok), &page);
    m_pages.push_back(&page);
}

void Sheet::removePage(Page& page)
{
    page.detach();
    m_pages.erase(std::find(m_pages.begin(), m_pages.end(), &page));
    if (m_active == &page)
        m_active = nullptr;
}

void Sheet::layOut()
{
    i32 width = 0;
    i32 height = 0;
    for (const Page* page : m_pages) {
        width = std::max(width, page->rect().width);
        height = std::max(height, page->rect().height);
        m_tabs.add(page->text());
    }
    m_tabs.setRect({ kMargin, kMargin, width + 2 * kInset, 0 });
    const i32 pageTop = kMargin + m_tabs.tabsHeight() + kInset;
    m_tabs.setRect({ kMargin, kMargin, width + 2 * kInset, pageTop + height + kInset - kMargin });
    for (Page* page : m_pages)
        page->setRect({ kMargin + kInset, pageTop, page->rect().width, page->rect().height });
    const i32 right = m_tabs.rect().right();
    const i32 buttonTop = m_tabs.rect().bottom() + kMargin;
    m_cancel.setRect({ right - kButtonWidth, buttonTop, kButtonWidth, kButtonHeight });
    m_ok.setRect({ right - 2 * kButtonWidth - kButtonGap, buttonTop, kButtonWidth, kButtonHeight });
    setRect(sheetAround(width, height, m_tabs.tabsHeight()));
}

void Sheet::onInit()
{
    layOut();
    if (!m_active && !m_pages.empty())
        setActivePage(*m_pages.front());
}

void Sheet::setActivePage(Page& page)
{
    if (m_active == &page)
        return;
    if (m_active) {
        m_active->onHide();
        m_active->show(false);
    }
    m_active = &page;
    m_tabs.select(static_cast<i32>(std::find(m_pages.begin(), m_pages.end(), &page) - m_pages.begin()));
    if (!page.m_initialized) {
        page.m_initialized = true;
        page.start();
    }
    page.show();
    page.onShow();
}

void Sheet::onTab()
{
    setActivePage(*m_pages[static_cast<size_t>(m_tabs.selected())]);
}

void Sheet::pressKey(KeyPress press)
{
    if (press.key != Key::Tab || !(press.modifiers & kControl) || m_pages.empty()) {
        Dialog::pressKey(press);
        return;
    }
    const i32 count = m_tabs.count();
    m_tabs.choose((m_tabs.selected() + (press.modifiers & kShift ? count - 1 : 1)) % count);
    stepFocus(false);
}

void Sheet::onOK()
{
    if (m_active)
        m_active->onHide();
    for (Page* page : m_pages)
        if (page->m_initialized && !page->onApply())
            return;
    for (Page* page : m_pages)
        if (page->m_initialized)
            page->onOK();
    close(IDOK);
}

}
