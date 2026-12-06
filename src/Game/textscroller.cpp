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

// The scroller's private slider.
class type_text_slider : public slider {
public:
    type_text_scroller* m_owner;

    type_text_slider(type_text_scroller* scroller, int newX, int newY, int w, int h,
                     int newId, int num, EGraphics graphics, int page,
                     bool hotKey);

    virtual void onValueChanged();
};

// Its caller passes the owning scroller first; no callback parameter is
// present.
type_text_slider::type_text_slider(type_text_scroller* scroller,
                                   int newX, int newY, int w, int h, int newId, int num,
                                   EGraphics graphics, int page,
                                   bool hotKey)
    : slider(newX, newY, w, h, newId, num, NULL, graphics, page, hotKey)
{
    m_owner = scroller;
}

// The only slot the scroller's private slider overrides.
void type_text_slider::onValueChanged()
{
    m_owner->refresh(currentState);
}

// x/y/w/h arguments go to the widget base with a literal -1 id
type_text_scroller::type_text_scroller(const char* text, int newX, int newY,
                                       int w, int h, const char* fontName,
                                       font::TColor color,
                                       slider::EGraphics graphics)
    : widget(newX, newY, w, h, -1, 1), m_fontFilename(fontName)
{
    font* textFont = ResourceManager::GetFont(m_fontFilename);
    int lineY = this->y;
    m_background = NULL;
    textFont->fillLinesVector(text, width - 24, m_textLines);

    int visibleLines = height / textFont->fs.height;
    if (m_textLines.size() <= visibleLines) {
        textFont->fillLinesVector(text, width - 3, m_textLines);
        for (int pad = m_textLines.size(); pad < visibleLines; pad++)
            m_textLines.push_back(std::string(""));
    }

    textWidget* lineWidget;
    for (int line = 0; line < visibleLines; line++) {
        lineWidget = new textWidget(
            this->x, lineY, width, textFont->fs.height,
            m_textLines[line].c_str(), m_fontFilename, color, -1,
            font::LEFT_JUSTIFIED, 0, 8);
        lineY += textFont->fs.height;
        m_lineImages.push_back(lineWidget);
    }

    m_textSlider = new type_text_slider(
        this, this->x + width - 16, this->y, 16, height, -1,
        max(1, m_textLines.size() - m_lineImages.size() + 1),
        graphics, m_lineImages.size(), true);
    // The resource-disposal wrapper setText also uses; the resource overload
    // has no null guard.
    ResourceManager::Dispose(textFont);
}

// Slot 1. Hands every line widget and the slider to the opening window at
// consecutive priorities above the scroller's own, then hides the slider
// when the text fits without scrolling.
int type_text_scroller::Open(int newPriority, heroWindow* parent)
{
    int result = widget::Open(newPriority, parent);
    if (result)
        return result;

    for (unsigned int i = 0; i < m_lineImages.size(); i++)
        parent->AddWidget(m_lineImages[i], priority + i + 1);
    parent->AddWidget(m_textSlider, priority + m_lineImages.size() + 1);

    if (m_textLines.size() <= m_lineImages.size()) {
        m_textSlider->SetState(0);
        m_textSlider->SetResolution(1);
        m_textSlider->hide();
    }
    return 0;
}

type_text_scroller::~type_text_scroller()
{
    for (unsigned int i = 0; i < m_lineImages.size(); i++)
        delete m_lineImages[i];
    delete m_textSlider;
    delete m_background;
}

// Slot 2. Only MESSAGE_WIDGET reaches the body: WIDGET_DRAW grabs the
// backdrop once, WIDGET_SET_STATUS / WIDGET_CLEAR_STATUS are relayed to
// every line and, when the text overflows, to the slider.
int type_text_scroller::Main(message& msg)
{
    if (msg.id == MESSAGE_WIDGET) {
        switch (msg.codeX) {
        case WIDGET_DRAW:
            if (!m_background) {
                m_background = new Bitmap16Bit(width, height);
                m_background->Grab(gpWindowManager->screenBitmap,
                    x + parentWindow->x, y + parentWindow->y);
            }
            break;
        case WIDGET_SET_STATUS:
        case WIDGET_CLEAR_STATUS:
            for (unsigned int i = 0; i < m_lineImages.size(); i++)
                m_lineImages[i]->send_message(
                    static_cast<widget::ECommands>(msg.codeX), msg.extra);
            if (m_textLines.size() > m_lineImages.size())
                m_textSlider->send_message(
                    static_cast<widget::ECommands>(msg.codeX), msg.extra);
            break;
        }
    }
    return widget::Main(msg);
}

// The repaint the slider's state-change hook drives: restore the grabbed
// backdrop, then re-text and redraw every visible line from `firstLine`.
void type_text_scroller::refresh(int firstLine)
{
    m_background->Draw(0, 0, width - 16, height,
                     gpWindowManager->screenBitmap,
                     x + parentWindow->x, y + parentWindow->y,
                     false);

    for (unsigned int i = 0; i < m_lineImages.size(); i++) {
        textWidget* lineWidget = m_lineImages[i];
        lineWidget->SetText(m_textLines[firstLine + i].c_str());
        lineWidget->Draw();
    }

    gpWindowManager->UpdateScreen(x + parentWindow->x, y + parentWindow->y,
                                  width, height);
}

// Re-wraps the whole scroller around a new string. The wrap width is
// re-tried at the narrow measure only when the wide one already fits, and
// the slider is re-ranged or hidden from the resulting line count.
void type_text_scroller::setText(const char* text)
{
    font* textFont = ResourceManager::GetFont(m_fontFilename);
    m_textLines.clear();
    textFont->fillLinesVector(text, width - 24, m_textLines);

    if (m_textLines.size() <= m_lineImages.size()) {
        m_textLines.clear();
        textFont->fillLinesVector(text, width - 3, m_textLines);
        for (unsigned int pad = m_textLines.size();
             pad < m_lineImages.size(); pad++)
            m_textLines.push_back(std::string(""));
        m_textSlider->SetState(0);
        m_textSlider->SetResolution(1);
        m_textSlider->hide();
    } else {
        if (status & WIDGET_DRAWN)
            m_textSlider->show();
        m_textSlider->SetResolution(
            m_textLines.size() - m_lineImages.size() + 1);
        m_textSlider->SetState(0);
    }

    for (unsigned int i = 0; i < m_lineImages.size(); i++)
        m_lineImages[i]->SetText(m_textLines[i].c_str());
    ResourceManager::Dispose(textFont);
}

// Child widgets draw the scroller's contents.
void type_text_scroller::zBufferDraw(unsigned short* zBuffer, int id) const
{
}

void type_text_scroller::Draw() const
{
}
