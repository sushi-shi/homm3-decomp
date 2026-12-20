// A scrolling scenario description uses one text widget per visible line.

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
// The slider calls the owning scroller when the first visible line changes.
class type_text_slider : public slider {
public:
    type_text_scroller* m_owner;

    type_text_slider(type_text_scroller* scroller, int newX, int newY, int w, int h,
                     int newId, int num, EGraphics graphics, int page,
                     bool hotKey);

    virtual void on_state_change();
};

type_text_slider::type_text_slider(type_text_scroller* scroller,
                                   int newX, int newY, int w, int h, int newId, int num,
                                   EGraphics graphics, int page,
                                   bool hotKey)
    : slider(newX, newY, w, h, newId, num, NULL, graphics, page, hotKey)
{
    m_owner = scroller;
}

void type_text_slider::on_state_change()
{
    m_owner->scroll_to(currentState);
}
} // namespace

// Wrap with room for a scroll bar. If all the lines fit, wrap again with
// only a three-pixel margin and fill unused rows with empty strings.
//
//   +--------------------------+------+----------+
//   |      width - 24          | gap  |  slider  |
//   |                          |  8   |    16    |
//   +--------------------------+------+----------+
//   |<------------ width - 16 ------->|
type_text_scroller::type_text_scroller(const char* text, int newX, int newY,
                                       int w, int h, const char* fontName,
                                       font::TColor color,
                                       slider::EGraphics graphics)
    : widget(newX, newY, w, h, NO_WIDGET_ID, 1), m_fontFilename(fontName)
{
    font* textFont = ResourceManager::GetFont(m_fontFilename);
    int i;
    int lineY = this->y;
    textWidget* lineWidget;
    int visibleLines;
    m_background = NULL;
    textFont->wrap_text(text, width - SLIDER_FRAME_SIZE - 8, m_textLines);

    visibleLines = height / textFont->fs.height;
    if (m_textLines.size() <= visibleLines) {
        textFont->wrap_text(text, width - 3, m_textLines);
        for (i = m_textLines.size(); i < visibleLines; i++)
            m_textLines.push_back(std::string(""));
    }

    for (i = 0; i < visibleLines; i++) {
        lineWidget = new textWidget(
            this->x, lineY, width, textFont->fs.height,
            m_textLines[i].c_str(), m_fontFilename, color,
            NO_WIDGET_ID, font::LEFT_JUSTIFIED);
        lineY += textFont->fs.height;
        m_lineWidgets.push_back(lineWidget);
    }

    m_textSlider = new type_text_slider(
        this, this->x + width - SLIDER_FRAME_SIZE, this->y, SLIDER_FRAME_SIZE, height,
        NO_WIDGET_ID, max(1, m_textLines.size() - m_lineWidgets.size() + 1),
        graphics, m_lineWidgets.size(), true);
    ResourceManager::Dispose(textFont);
}

// Add the lines and slider to the parent in drawing order.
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

type_text_scroller::~type_text_scroller()
{
    for (unsigned int i = 0; i < m_lineWidgets.size(); i++)
        delete m_lineWidgets[i];
    delete m_textSlider;
    delete m_background;
}

// Child widgets draw the contents and handle hit testing.
void type_text_scroller::zBufferDraw(unsigned short* zBuffer, int id) const
{
}

// Capture the background once. Pass status changes to all the visible
// rows and to the slider if there is another page.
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

void type_text_scroller::Draw() const
{
}

// Restore only the area left of the slider, then repaint the visible rows.
void type_text_scroller::scroll_to(int firstLine)
{
    m_background->Draw(0, 0, width - SLIDER_FRAME_SIZE, height,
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

// A new description starts at the top. Reuse the visible line widgets.
void type_text_scroller::set_text(const char* text)
{
    font* textFont = ResourceManager::GetFont(m_fontFilename);
    unsigned int i;
    m_textLines.clear();
    textFont->wrap_text(text, width - SLIDER_FRAME_SIZE - 8, m_textLines);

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
