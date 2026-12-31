#include "includes.h"

#include "textwdgt.h"

#include "bitmap16.h"
#include "bitmap816.h"
#include "csprite.h"
#include "message.h"
#include "resourcemanager.h"
#include "screengeometry.h"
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
textWidget::textWidget(i32 textWidgetX, i32 textWidgetY,
                       i32 textWidgetWidth, i32 textWidgetHeight,
                       const char* textString, const char* textFontName,
                       font::TColor color, i32 textWidgetId,
                       u32 justify, i32 back_color, i32 textWidgetStyle)
    : widget(static_cast<i16>(textWidgetX), static_cast<i16>(textWidgetY),
             static_cast<i16>(textWidgetWidth), static_cast<i16>(textWidgetHeight),
             static_cast<i16>(textWidgetId), TEXT_WIDGET)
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

void textWidget::initialize(i32 x, i32 y, i32 w, i32 h, i32 id, i32 style,
                             const char* _text, const char* _font,
                             font::TColor _color, u32 _justify)
{
    widget::initialize(x, y, w, h, id, style);
    Font = ResourceManager::GetFont(_font);
    if (_text) {
        Text = _text;
    }
    Justify = _justify;
    Color = _color;
}

i32 textWidget::Main(message& msg)
{
    i16 mouseX;
    i16 mouseY;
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

void textWidget::zBufferDraw(u16* zBuffer, i32 id) const
{
}

void textWidget::Draw() const
{
    if (!(status & WIDGET_DRAWN))
        return;
    i32 drawX = parentWindow->x + x;
    i32 drawY = parentWindow->y + y;
    if (BackColor) {
        gpWindowManager->screenBitmap->FillRect(
            drawX, drawY, width, height,
            gGamePalette->Palette[BackColor]);
    }
    i32 colorScheme;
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
    i32 x, i32 y, i32 w, i32 h, const char* text, const char* font,
    const char* back, font::TColor color, i32 id, u32 justify,
    i32 style)
    : textWidget(x, y, w, h, text, font, color, id, justify, 0, style)
{
    Background = ResourceManager::GetSprite(back);
    BackgroundFrame = 0;
}

void iconBackedTextWidget::zBufferDraw(u16* zBuffer, i32 id) const {}

void iconBackedTextWidget::Draw() const
{
    i32 drawX = parentWindow->x + x;
    i32 drawY = parentWindow->y + y;
    Background->DrawInterface(BackgroundFrame, 0, 0,
        Background->GetWidth(), Background->GetHeight(),
        gpWindowManager->screenBitmap, drawX, drawY, false);
    textWidget::Draw();
}

bitmapBackedTextWidget::bitmapBackedTextWidget() : Background(NULL) {}

bitmapBackedTextWidget::bitmapBackedTextWidget(
    i32 x, i32 y, i32 w, i32 h, const char* text, const char* font,
    const char* back, font::TColor color, i32 id, u32 justify,
    i32 style)
    : textWidget(x, y, w, h, text, font, color, id, justify, 0, style)
{
    Background = ResourceManager::GetBitmap816(back);
}

void bitmapBackedTextWidget::SetBackground(const char* name)
{
    ResourceManager::Dispose(Background);
    Background = ResourceManager::GetBitmap816(name);
}

void bitmapBackedTextWidget::zBufferDraw(u16* zBuffer, i32 id) const
{
}

const char* bitmapBackedTextWidget::GetBackgroundName() const
{
    return Background ? Background->get_Name() : NULL;
}

void bitmapBackedTextWidget::Draw() const
{
    i32 drawX = parentWindow->x + x;
    i32 drawY = parentWindow->y + y;
    i32 blitHeight = min(Background->GetHeight(), height);
    // On a larger screen a widget wider than its picture, as the status
    // bar, repeats the picture. The original draws it once.
    const i32 backEnd = gScreen.highResolutionLayout
        ? static_cast<i32>(width) : min(Background->GetWidth(), static_cast<i32>(width));
    for (i32 left = 0; left < backEnd && Background->GetWidth() > 0;
         left += Background->GetWidth()) {
        const i32 blitWidth = min(Background->GetWidth(), width - left);
        Background->Draw(0, 0, blitWidth, blitHeight,
                    gpWindowManager->screenBitmap, drawX + left, drawY, false);
    }
    textWidget::Draw();
}
