#include "va.h"
#include "includes.h"

#include "textwdgt.h"

#include "bitmap16.h"
#include "bitmap816.h"
#include "csprite.h"
#include "message.h"
#include "resourcemanager.h"
#include "window.h"
#include "winmgr.h"

DC_ADDRESS(0x164c14, 0x6c)
DC_LOC(36, 7)
textWidget::textWidget() : widget(0, 0, 0, 0, 0, 0)
{
    Font = NULL;
    Color = font::PRIMARY;
    BackColor = 0;
    Justify = font::CENTER_JUSTIFIED;
    style = 8;
}

VA_COMPGEN(0x005bc250, 0x21, SCALAR_DELETING_DTOR, textWidget)

// SoD 3.1 at 0x6ccfc0, Complete and the HD game at Thumb 0x1fea38
// take eleven arguments. Dreamcast has a twelfth, focusable, after
// textWidgetStyle. Both Windows builds pass 8 to the base constructor
// regardless of the supplied style.
VA(0x005bc280, 0x12D)
DC_ADDRESS(0x164c80, 0xa4)
MAC_ADDRESS(0x1b149c, 0xb4)  // anchor-vtable 0x642db0 + ret 0x2c
OD_ADDRESS(0x6ccfc0, 0xc6)
DC_LOC(62, 12)
textWidget::textWidget(int textWidgetX, int textWidgetY,
                       int textWidgetWidth, int textWidgetHeight,
                       const char* textString, const char* textFontName,
                       font::TColor color, int textWidgetId,
                       unsigned justify, int back_color, int textWidgetStyle)
    : widget(static_cast<short>(textWidgetX), static_cast<short>(textWidgetY),
             static_cast<short>(textWidgetWidth), static_cast<short>(textWidgetHeight),
             static_cast<short>(textWidgetId), 8)
{
    Font = ResourceManager::GetFont(textFontName);
    // DC textwdgt.cpp:64..65 records the conditional body's lexical scope;
    // the braces stay.
    if (textString) {
        Text = textString;
    }
    Color = color;
    BackColor = back_color;
    Justify = justify;
}

VA(0x005bc3b0, 0x8A)
DC_ADDRESS(0x164d24, 0x44)
MAC_ADDRESS(0x1b1550, 0x80)
OD_ADDRESS(0x6cd0c0, 0x6f)
DC_LOC(95, 3)
textWidget::~textWidget()
{
    ResourceManager::Dispose(Font);
}

// Complete has no widget::focusable member; the remaining fields and calls
// are shared with the retained parameterized constructor.
// The parameter went with the member: the /Od SoD 3.1 body (0x6cd150) is
// this one with ten arguments (ret 0x28); Dreamcast's older signature ends
// in `focusable`.
DC_ADDRESS(0x164d68, 0x6c)
DC_LOC(102, 14)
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

VA(0x005bc440, 0x1AD)
DC_ADDRESS(0x164dd4, 0x1a8)
MAC_ADDRESS(0x1b15d0, 0x260)  // vtable 0x642db0 slot 2 + widget-message protocol
OD_ADDRESS(0x6cd1e0, 0x2bd)
DC_LOC(120, 109)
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

// Both the textWidget and bitmapBackedTextWidget vtable slots point to
// this folded Windows body. Dreamcast emits a separate empty override.
VA(0x005bc7e0, 0x3)
DC_ADDRESS(0x164f7c, 0x4)
MAC_ADDRESS(0x1b1830, 0x4)
DC_LOC(232, 2)  // DC stub
void textWidget::zBufferDraw(unsigned short* zBuffer, int id) const
{
}

VA(0x005bc5f0, 0x92)
DC_ADDRESS(0x164f80, 0xb2)
MAC_ADDRESS(0x1b1834, 0xfc)
DC_LOC(235, 19)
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
    // Chinese: a label reaching the right edge is bounded by the width it
    // would have centred on the screen. Complete passes the widget's width.
    short drawWidth = width;
    if (drawWidth + drawX >= 800 && 800 - 2 * drawX > 0)
        drawWidth = 800 - 2 * drawX;
    int colorScheme;
    if (status & WIDGET_DIMMED)
        colorScheme = Color + 2;
    else
        colorScheme = Color;
    Font->DrawBoundedString(Text.c_str(), gpWindowManager->screenBitmap,
                            drawX, drawY, drawWidth, height,
                            font::TColor(colorScheme), Justify, -1);
}

VA(0x005bc690, 0x1)
DC_ADDRESS(0x165034, 0x4)
MAC_ADDRESS(0x1b1930, 0x4)
DC_LOC(257, 3)  // DC stub
void textWidget::Dim() const
{
}

DC_ADDRESS(0x165038, 0x58)
DC_LOC(266, 2)
iconBackedTextWidget::iconBackedTextWidget()
    : Background(NULL), BackgroundFrame(0)
{
}

DC_ADDRESS(0x165090, 0x7e)
DC_LOC(272, 4)
iconBackedTextWidget::iconBackedTextWidget(
    int x, int y, int w, int h, const char* text, const char* font,
    const char* back, font::TColor color, int id, unsigned int justify,
    int style)
    : textWidget(x, y, w, h, text, font, color, id, justify, 0, style)
{
    Background = ResourceManager::GetSprite(back);
    BackgroundFrame = 0;
}

DC_ADDRESS(0x165110, 0x4)
DC_LOC(295, 2)  // DC stub
void iconBackedTextWidget::zBufferDraw(unsigned short* zBuffer, int id) const {}

DC_ADDRESS(0x165114, 0x6e)
DC_LOC(299, 13)
void iconBackedTextWidget::Draw() const
{
    int drawX = parentWindow->x + x;
    int drawY = parentWindow->y + y;
    Background->DrawInterface(BackgroundFrame, 0, 0,
        Background->GetWidth(), Background->GetHeight(),
        gpWindowManager->screenBitmap, drawX, drawY, false);
    textWidget::Draw();
}

DC_ADDRESS(0x165184, 0x54)
DC_LOC(319, 2)
bitmapBackedTextWidget::bitmapBackedTextWidget() : Background(NULL) {}

VA_COMPGEN(0x005bc6a0, 0x21, SCALAR_DELETING_DTOR, bitmapBackedTextWidget)

// E:\gamedcs\textwdgt.cpp:320
// CodeView dc 0x1653b0: CV_fldattr_t.compgenx marks this destructor as
// implicit.
VA_COMPGEN(0x005bc6d0, 0x8A, IMPLICIT_DTOR, bitmapBackedTextWidget)
MAC_COMPGEN_ADDRESS(0x1b1a7c, 0x60, IMPLICIT_DTOR, bitmapBackedTextWidget)

VA(0x005bc760, 0x7B)
DC_ADDRESS(0x1651d8, 0x7a)
MAC_ADDRESS(0x1b1934, 0x74)
OD_ADDRESS(0x6cda40, 0x92)
DC_LOC(325, 3)
bitmapBackedTextWidget::bitmapBackedTextWidget(
    int x, int y, int w, int h, const char* text, const char* font,
    const char* back, font::TColor color, int id, unsigned justify,
    int style)
    : textWidget(x, y, w, h, text, font, color, id, justify, 0, style)
{
    Background = ResourceManager::GetBitmap816(back);
}

// Dreamcast proves a separate ordinary empty
// override; it shares textWidget's body above.
DC_ADDRESS(0x165254, 0x4)
MAC_ADDRESS(0x1b19a8, 0x4)
DC_LOC(345, 2)  // DC stub
void bitmapBackedTextWidget::zBufferDraw(unsigned short* zBuffer, int id) const
{
}

VA(0x005bc7f0, 0x7c)
DC_ADDRESS(0x165258, 0x9c)
MAC_ADDRESS(0x1b19ac, 0xd0)
OD_ADDRESS(0x6cdb20, 0xad)
DC_LOC(348, 15)
void bitmapBackedTextWidget::Draw() const
{
    int drawX = parentWindow->x + x;
    int drawY = parentWindow->y + y;
    int blitWidth = min(Background->GetWidth(), width);
    int blitHeight = min(Background->GetHeight(), height);
    Background->Draw(0, 0, blitWidth, blitHeight,
                gpWindowManager->screenBitmap, drawX, drawY, false);
    textWidget::Draw();
}
