// text_scroller.cpp - the scenario-description scroller.

// LINK-ORDER BRACKET: text.obj's last row ends at 0x5b9f7c and
// textntry.obj's own cinit/atexit thunk opens at 0x5ba8d0, so this
// compiland is exactly 0x5b9f80..0x5ba8cf - its own atexit thunk
// (0x5b9f80, the excluded cinit class) plus the eight rows below.
// textwdgt.obj is NOT the owner: its banked band runs 0x5bc230..0x5bc890,
// past textntry.obj entirely.
#include "va.h"
#include "includes.h"

#include <string>
#include <vector>

#include "textscroller.h"

#include "bitmap16.h"
#include "font.h"
#include "message.h"
#include "resourcemanager.h"
#include "slider.h"
#include "textwdgt.h"
#include "widget.h"
#include "window.h"
#include "winmgr.h"

namespace {

// The scroller's private slider. Retail proves the whole shape from the
// constructor 0x5b9fb0 and the vtable 0x642cc8: a 0x6c-byte object whose
// slider base ctor runs with the ten ordinary slider arguments, whose
// vptr is then re-stored to 0x642cc8, and whose one extra dword at +0x68
// is the owning scroller. That vtable copies slider's sixteen inherited
// slots and overrides only slot 16, the state-change hook, at 0x5b9fa0.
//
// Mac RTTI names @unnamed@text_scroller_cpp@::type_text_slider.
// The same scope fits all five SoD 3.1 jumps at 0x6c85a0..0x6c8690.
class type_text_slider : public slider {
public:
    type_text_scroller* m_owner;  // +0x68

    type_text_slider(type_text_scroller* scroller, int newX, int newY, int w, int h,
                     int newId, int num, EGraphics graphics, int page,
                     bool hotKey);

    virtual void on_state_change();  // slot 16, retail 0x5b9fa0
};
SIZE(type_text_slider, 0x6c);

// Mac saves the first argument (r4) as m_owner, forwards geometry from
// r5..r10, and supplies a null callback to slider. Its caller at 0x25b40c
// passes the owning scroller first. SoD 3.1 does the same at 0x6c896c
// and calls 0x6c85a0, which passes a null callback to the base.
MAC_ADDRESS(0x25b0c4, 0x80)
type_text_slider::type_text_slider(type_text_scroller* scroller,
                                   int newX, int newY, int w, int h, int newId, int num,
                                   EGraphics graphics, int page,
                                   bool hotKey)
    : slider(newX, newY, w, h, newId, num, NULL, graphics, page, hotKey)
{
    m_owner = scroller;
}

// The only slot the scroller's private slider overrides: it reads the
// slider's own currentState and the owner at +0x68 and calls the
// scroller's repaint.
VA(0x005B9FA0, 0xD)
MAC_ADDRESS(0x25b144, 0x2c)
OD_ADDRESS(0x6c8690, 0x25)
void type_text_slider::on_state_change()
{
    m_owner->scroll_to(currentState);
}

} // namespace

// x/y/w/h arguments go to the widget base with a literal -1 id
VA(0x005B9FB0, 0x2FF)
MAC_ADDRESS(0x25b170, 0x2d4)
OD_ADDRESS(0x6c86c0, 0x2f9)
type_text_scroller::type_text_scroller(const char* text, int newX, int newY,
                                       int w, int h, const char* fontName,
                                       font::TColor color,
                                       slider::EGraphics graphics)
    : widget(newX, newY, w, h, -1, 1), m_fontFilename(fontName)
{
    font* textFont = ResourceManager::GetFont(m_fontFilename);
    int i;
    int lineY = this->y;
    textWidget* lineWidget;
    int visibleLines;
    m_background = NULL;
    textFont->wrap_text(text, width - 24, m_textLines);

    visibleLines = height / textFont->fs.height;
    if (m_textLines.size() <= visibleLines) {
        textFont->wrap_text(text, width - 3, m_textLines);
        for (i = m_textLines.size(); i < visibleLines; i++)
            m_textLines.push_back(std::string(""));
    }

    for (i = 0; i < visibleLines; i++) {
        lineWidget = new textWidget(
            this->x, lineY, width, textFont->fs.height,
            m_textLines[i].c_str(), m_fontFilename, color, -1,
            font::LEFT_JUSTIFIED, 0, 8);
        lineY += textFont->fs.height;
        m_lineWidgets.push_back(lineWidget);
    }

    m_textSlider = new type_text_slider(
        this, this->x + width - 16, this->y, 16, height, -1,
        max(1, m_textLines.size() - m_lineWidgets.size() + 1),
        graphics, m_lineWidgets.size(), true);
    // The resource-disposal wrapper set_text also uses; the resource overload
    // has no null guard.
    ResourceManager::Dispose(textFont);
}

// The scalar deleting destructor, vtable slot 0.
VA_COMPGEN(0x005BA2B0, 0x21, SCALAR_DELETING_DTOR, type_text_scroller)

// Slot 1. Hands every line widget and the slider to the opening window at
// consecutive priorities above the scroller's own, then hides the slider
// when the text fits without scrolling.
VA(0x005BA2E0, 0xC6)
MAC_ADDRESS(0x25b444, 0xfc)
OD_ADDRESS(0x6c8ad0, 0xf8)
int type_text_scroller::Open(int newPriority, heroWindow* parent)
{
    unsigned int i;
    int result = widget::Open(newPriority, parent);
    if (result)
        return result;

    for (i = 0; i < m_lineWidgets.size(); i++)
        parent->AddWidget(m_lineWidgets[i], priority + i + 1);
    parent->AddWidget(m_textSlider, priority + m_lineWidgets.size() + 1);

    if (m_textLines.size() <= m_lineWidgets.size()) {
        m_textSlider->SetState(0);
        m_textSlider->SetResolution(1);
        m_textSlider->hide();
    }
    return 0;
}

VA(0x005BA3B0, 0x101)
MAC_ADDRESS(0x25b540, 0x12c)
OD_ADDRESS(0x6c8c10, 0x125)
type_text_scroller::~type_text_scroller()
{
    for (unsigned int i = 0; i < m_lineWidgets.size(); i++)
        delete m_lineWidgets[i];
    delete m_textSlider;
    delete m_background;
}

// Retail vtable 0x642d0c slots 3/4 share the empty ret 8 / ret bodies
// at 0x5bc7e0 / 0x5bc690. Child widgets draw the scroller's contents.
MAC_ADDRESS(0x25b66c, 0x4)
void type_text_scroller::zBufferDraw(unsigned short* zBuffer, int id) const
{
}

// Slot 2. Only MESSAGE_WIDGET reaches the body: WIDGET_DRAW grabs the
// backdrop once, WIDGET_SET_STATUS / WIDGET_CLEAR_STATUS are relayed to
// every line and, when the text overflows, to the slider.
VA(0x005BA4C0, 0x13D)
MAC_ADDRESS(0x25b670, 0x144)
OD_ADDRESS(0x6c8da0, 0x191)
int type_text_scroller::Main(message& msg)
{
    if (msg.id == MESSAGE_WIDGET) {
        switch (msg.codeX) {
        case WIDGET_DRAW:
            if (!m_background) {
                m_background = new Bitmap16Bit(width, height);
                m_background->Grab(gpWindowManager->screenBitmap,
                    parentWindow->x + x, parentWindow->y + y);
            }
            break;
        case WIDGET_SET_STATUS:
        case WIDGET_CLEAR_STATUS:
            for (unsigned int i = 0; i < m_lineWidgets.size(); i++)
                m_lineWidgets[i]->send_message(
                    static_cast<widget::ECommands>(msg.codeX), msg.extra);
            if (m_textLines.size() > m_lineWidgets.size())
                m_textSlider->send_message(
                    static_cast<widget::ECommands>(msg.codeX), msg.extra);
            break;
        }
    }
    return widget::Main(msg);
}

MAC_ADDRESS(0x25b7b4, 0x4)
void type_text_scroller::Draw() const
{
}

// The repaint the slider's state-change hook drives: restore the grabbed
// backdrop, then re-text and redraw every visible line from `firstLine`.
VA(0x005BA600, 0xD7)
MAC_ADDRESS(0x25b7b8, 0x120)
OD_ADDRESS(0x6c8fc0, 0x112)
void type_text_scroller::scroll_to(int firstLine)
{
    m_background->Draw(0, 0, width - 16, height,
                     gpWindowManager->screenBitmap,
                     parentWindow->x + x, parentWindow->y + y,
                     false);

    for (unsigned int i = 0; i < m_lineWidgets.size(); i++) {
        textWidget* lineWidget = m_lineWidgets[i];
        lineWidget->SetText(m_textLines[i + firstLine].c_str());
        lineWidget->Draw();
    }

    gpWindowManager->UpdateScreen(parentWindow->x + x, parentWindow->y + y,
                                  width, height);
}

// Re-wraps the whole scroller around a new string. It wraps first at the
// narrow measure (width - 24, room for the slider) and re-wraps at the wide
// one (width - 3) only when the narrow wrap already fits, and
// the slider is re-ranged or hidden from the resulting line count.
// The final font release uses ResourceManager's canonical inline disposal
// wrapper.
VA(0x005BA6E0, 0x1EF)
MAC_ADDRESS(0x25b8d8, 0x1dc)  // anchor-callee (font::FillLinesVector) + slider slots, retail-only
OD_ADDRESS(0x6c9120, 0x216)
void type_text_scroller::set_text(const char* text)
{
    font* textFont = ResourceManager::GetFont(m_fontFilename);
    unsigned int i;
    m_textLines.clear();
    textFont->wrap_text(text, width - 24, m_textLines);

    if (m_textLines.size() <= m_lineWidgets.size()) {
        m_textLines.clear();
        textFont->wrap_text(text, width - 3, m_textLines);
        for (i = m_textLines.size(); i < m_lineWidgets.size(); i++)
            m_textLines.push_back(std::string(""));
        m_textSlider->SetState(0);
        m_textSlider->SetResolution(1);
        m_textSlider->hide();
    } else {
        if (status & WIDGET_DRAWN)
            m_textSlider->show();
        m_textSlider->SetResolution(
            m_textLines.size() - m_lineWidgets.size() + 1);
        m_textSlider->SetState(0);
    }

    for (i = 0; i < m_lineWidgets.size(); i++)
        m_lineWidgets[i]->SetText(m_textLines[i].c_str());
    ResourceManager::Dispose(textFont);
}
