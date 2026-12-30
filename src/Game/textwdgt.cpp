#include "includes.h"

#include "textwdgt.h"

#include "bitmap16.h"
#include "bitmap816.h"
#include "csprite.h"
#include "message.h"
#include "resourcemanager.h"
#include "window.h"
#include "winmgr.h"

textWidget::textWidget() : widget(0, 0, 0, 0, 0, 0)
{
    Font = NULL;
    Color = font::PRIMARY;
    BackColor = 0;
    Justify = font::CENTER_JUSTIFIED;
    style = TEXT_WIDGET;
}

// All text labels start with the text widget style, regardless of the
// style passed by the caller.
textWidget::textWidget(int textWidgetX, int textWidgetY,
                       int textWidgetWidth, int textWidgetHeight,
                       const char* textString, const char* textFontName,
                       font::TColor color, int textWidgetId,
                       unsigned justify, int back_color, int textWidgetStyle)
    : widget(static_cast<short>(textWidgetX), static_cast<short>(textWidgetY),
             static_cast<short>(textWidgetWidth), static_cast<short>(textWidgetHeight),
             static_cast<short>(textWidgetId), TEXT_WIDGET)
{
    Font = ResourceManager::GetFont(textFontName);
    if (textString) {
        Text = textString;
    }
    Color = color;
    BackColor = back_color;
    Justify = justify;
}

textWidget::~textWidget()
{
    ResourceManager::Dispose(Font);
}

void textWidget::initialize(int x, int y, int w, int h, int id, int style,
                             const char* _text, const char* _font,
                             font::TColor _color, unsigned int _justify)
{
    widget::initialize(x, y, w, h, id, style);
    Font = ResourceManager::GetFont(_font);
    if (_text) {
        Text = _text;
    }
    Justify = _justify;
    Color = _color;
}

int textWidget::Main(message& msg)
{
    short mouseX;
    short mouseY;
    if (is_asleep())
        return 0;

    if (!(status & WIDGET_ACTIVE)) {
        if (msg.id == MESSAGE_WIDGET) {
            return widget::Main(msg);
        } else {
            return 0;
        }
    }

    bool isDisabled = false;
    if (status & WIDGET_DISABLED)
        isDisabled = true;

    switch (msg.id) {
    case MESSAGE_WIDGET:
        switch (msg.codeX) {
        case WIDGET_SET_TEXT:
            if (msg.codeY == id) {
                SetText(reinterpret_cast<const char*>(msg.extra));
                return MESSAGE_DISPATCH_CONSUME;
            }
            break;
        case WIDGET_SET_COLOR:
            if (msg.codeY == id) {
                SetColor(font::TColor(msg.extra));
                return MESSAGE_DISPATCH_CONSUME;
            }
            break;
        }
        break;

    case MESSAGE_LEFT_BUTTON_DOWN:
        if (isDisabled)
            return 0;
        // fall through
    case MESSAGE_RIGHT_BUTTON_DOWN:
        if (!(status & WIDGET_DRAWN))
            return 0;
        mouseX = msg.codeX - parentWindow->x;
        mouseY = msg.codeY - parentWindow->y;
        if (mouseX >= x && mouseY >= y && mouseX < x + width
            && mouseY < y + height) {
            if (msg.id == MESSAGE_RIGHT_BUTTON_DOWN) {
                msg.qualifier = MESSAGE_MODIFIER_RIGHT;
                msg.codeX = WIDGET_RIGHT_SELECT;
            } else {
                status |= WIDGET_SELECTED;
                msg.codeX = WIDGET_SELECT;
            }
            msg.id = MESSAGE_WIDGET;
            msg.codeY = id;
            return MESSAGE_DISPATCH_FORWARD;
        } else {
            return 0;
        }

    case MESSAGE_LEFT_BUTTON_UP:
        if (isDisabled)
            return 0;
        // fall through
    case MESSAGE_RIGHT_BUTTON_UP:
        if (!(status & WIDGET_DRAWN)) {
            return 0;
        }
        if (status & WIDGET_SELECTED) {
            status &= ~WIDGET_SELECTED;
            if (msg.id == MESSAGE_RIGHT_BUTTON_UP) {
                msg.qualifier = MESSAGE_MODIFIER_RIGHT;
            }
            msg.id = MESSAGE_WIDGET;
            msg.codeX = WIDGET_DESELECT;
            msg.codeY = id;
            return MESSAGE_DISPATCH_FORWARD;
        } else {
            return 0;
        }
    }

    return widget::Main(msg);
}

void textWidget::zBufferDraw(unsigned short* zBuffer, int id) const
{
}

void textWidget::Draw() const
{
    if (!(status & WIDGET_DRAWN))
        return;
    int drawX = parentWindow->x + x;
    int drawY = parentWindow->y + y;
    if (BackColor) {
        gpWindowManager->screenBitmap->FillRect(
            drawX, drawY, width, height,
            gGamePalette->Palette[BackColor]);
    }
    int colorScheme;
    if (status & WIDGET_DIMMED)
        colorScheme = Color + font::DIM_COLOR_OFFSET;
    else
        colorScheme = Color;
    Font->DrawBoundedString(Text.c_str(), gpWindowManager->screenBitmap,
                            drawX, drawY, width, height,
                            font::TColor(colorScheme), Justify);
}

void textWidget::Dim() const
{
}

iconBackedTextWidget::iconBackedTextWidget()
    : Background(NULL), BackgroundFrame(0)
{
}

iconBackedTextWidget::iconBackedTextWidget(
    int x, int y, int w, int h, const char* text, const char* font,
    const char* back, font::TColor color, int id, unsigned int justify,
    int style)
    : textWidget(x, y, w, h, text, font, color, id, justify, 0, style)
{
    Background = ResourceManager::GetSprite(back);
    BackgroundFrame = 0;
}

void iconBackedTextWidget::zBufferDraw(unsigned short* zBuffer, int id) const {}

void iconBackedTextWidget::Draw() const
{
    int drawX = parentWindow->x + x;
    int drawY = parentWindow->y + y;
    Background->DrawInterface(BackgroundFrame, 0, 0,
        Background->GetWidth(), Background->GetHeight(),
        gpWindowManager->screenBitmap, drawX, drawY, false);
    textWidget::Draw();
}

bitmapBackedTextWidget::bitmapBackedTextWidget() : Background(NULL) {}

bitmapBackedTextWidget::bitmapBackedTextWidget(
    int x, int y, int w, int h, const char* text, const char* font,
    const char* back, font::TColor color, int id, unsigned justify,
    int style)
    : textWidget(x, y, w, h, text, font, color, id, justify, 0, style)
{
    Background = ResourceManager::GetBitmap816(back);
}

void bitmapBackedTextWidget::zBufferDraw(unsigned short* zBuffer, int id) const
{
}

void bitmapBackedTextWidget::Draw() const
{
    int drawX = parentWindow->x + x;
    int drawY = parentWindow->y + y;
    int blitHeight = min(Background->GetHeight(), height);
    // A widget wider than its picture, as the status bar on a larger
    // screen, repeats the picture.
    for (int left = 0; left < width && Background->GetWidth() > 0;
         left += Background->GetWidth()) {
        const int blitWidth = min(Background->GetWidth(), width - left);
        Background->Draw(0, 0, blitWidth, blitHeight,
                    gpWindowManager->screenBitmap, drawX + left, drawY, false);
    }
    textWidget::Draw();
}
