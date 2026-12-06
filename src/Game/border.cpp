#include <bitset>
#include <string.h>

#include "border.h"

#include "bitmap16.h"
#include "bitmap816.h"
#include "resourcemanager.h"
#include "window.h"
#include "winmgr.h"

border::border() {}

border::border(int x, int y, int w, int h, int id, int style)
    : widget(x, y, w, h, id, style)
{
}

border::~border()
{
}

// Complete removes widget's focusable storage (see widget.h).
void border::initialize(int x, int y, int w, int h, int id, int style,
                        bool focusable)
{
    widget::initialize(x, y, w, h, id, style);
}

int border::Main(message& msg)
{
    if (m_sleepCount > 0)
        return 0;

    if (!(status & WIDGET_ACTIVE)) {
        if (msg.id == MESSAGE_WIDGET)
            return widget::Main(msg);
    } else {
        bool isDisabled = false;
        if (status & WIDGET_DISABLED)
            isDisabled = true;

        switch (msg.id) {
        case MESSAGE_LEFT_BUTTON_DOWN:
            if (isDisabled)
                break;
            // fall through
        case MESSAGE_RIGHT_BUTTON_DOWN: {
            short mouseX = msg.codeX - parentWindow->x;
            short mouseY = msg.codeY - parentWindow->y;
            if (mouseX >= x && mouseY >= y && mouseX < x + width
                && mouseY < y + height) {
                if (msg.id == MESSAGE_RIGHT_BUTTON_DOWN) {
                    msg.qualifier = MESSAGE_MODIFIER_RIGHT;
                    msg.codeX = WIDGET_RIGHT_SELECT;
                } else {
                    status |= WIDGET_SELECTED;
                    msg.codeX = WIDGET_SELECT;
                }
                if (handle_click(true, msg.id == MESSAGE_RIGHT_BUTTON_DOWN))
                    return 1;
                msg.id = MESSAGE_WIDGET;
                msg.codeY = id;
                return 2;
            }
            return 0;
        }

        case MESSAGE_LEFT_BUTTON_UP:
            if (isDisabled)
                break;
            // fall through
        case MESSAGE_RIGHT_BUTTON_UP:
            if (status & WIDGET_SELECTED) {
                status &= ~WIDGET_SELECTED;
                if (handle_click(false, msg.id == MESSAGE_RIGHT_BUTTON_UP))
                    return 1;
                msg.id = MESSAGE_WIDGET;
                msg.codeX = WIDGET_DESELECT;
                msg.codeY = id;
                return 2;
            }
            return 0;
        default:
            break;
        }
        return widget::Main(msg);
    }

    return 0;
}

bool border::handle_click(bool down_click, bool right_click)
{
    return false;
}

// Shares textWidget's empty two-argument body.
void border::zBufferDraw(unsigned short* zBuffer, int id) const {}

// Shares the empty no-argument body.
void border::Draw() const {}

coloredBorder::coloredBorder(int x, int y, int w, int h, int id,
                             int color_, int style)
{
    initialize(x, y, w, h, id, style);
    color = color_;
}

void coloredBorder::zBufferDraw(unsigned short* zBuffer, int id) const {}

void coloredBorder::Draw() const
{
    gpWindowManager->screenBitmap->FillRect(x + parentWindow->x,
        y + parentWindow->y, width, height, color);
}

// Six of the seven arguments go to widget::initialize in x,y,w,h,id,style
// order.
//
// widget::initialize runs in the constructor BODY, not a base initializer.
coloredBorderFrame::coloredBorderFrame(int x, int y, int w, int h, int id,
                                       int color_, int style)
{
    initialize(x, y, w, h, id, style);
    color = color_;
    colorize = false;
}

// Shares the empty two-argument body with border and textWidget.
void coloredBorderFrame::zBufferDraw(unsigned short* zBuffer, int id) const {}

void coloredBorderFrame::Draw() const
{
    if (colorize)
        gpWindowManager->screenBitmap->Colorize(x + parentWindow->x,
            y + parentWindow->y, width, height, color);
    else
        gpWindowManager->screenBitmap->FrameRect(x + parentWindow->x,
            y + parentWindow->y, width, height, color);
}

int coloredBorderFrame::Main(message& msg)
{
    if (m_sleepCount > 0)
        return 0;
    if (!(status & WIDGET_ACTIVE)) {
        if (msg.id == MESSAGE_WIDGET)
            return border::Main(msg);
        return 0;
    } else if (msg.id == MESSAGE_WIDGET) {
        switch (msg.codeX) {
        case WIDGET_SET_COLOR:
            if (msg.codeY == id) {
                color = msg.extra & 0xFFFF;
                return 1;
            }
            break;
        case WIDGET_SET_COLORIZE:
            if (msg.codeY == id) {
                colorize = msg.extra != 0;
                return 1;
            }
            break;
        }
    }
    return border::Main(msg);
}

bitmapBorder::bitmapBorder(int x, int y, int w, int h, int id,
                           const char* image, int style)
{
    initialize(x, y, w, h, id, style);
    if (image)
        borderBitmap = ResourceManager::GetBitmap816(image);
    else
        borderBitmap = NULL;
}

bitmapBorder::~bitmapBorder()
{
    if (borderBitmap)
        ResourceManager::Dispose(borderBitmap);
}

void bitmapBorder::zBufferDraw(unsigned short* zBuffer, int id) const
{
    if (borderBitmap)
        borderBitmap->zBufferDraw(0, 0, width, height, zBuffer,
            x + parentWindow->x, y + parentWindow->y,
            WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT,
            WINDOW_SCREEN_WIDTH * 2, id);
}

void bitmapBorder::Draw() const
{
    if (borderBitmap)
        borderBitmap->Draw(0, 0, width, height, gpWindowManager->screenBitmap,
            x + parentWindow->x, y + parentWindow->y, true);
}

void bitmapBorder::SetPalette(const char* palette_name)
{
    if (borderBitmap) {
        TPalette16* newPalette = ResourceManager::GetPalette(palette_name);
        if (newPalette) {
            borderBitmap->SetPalette(newPalette->Palette);
            ResourceManager::Dispose(newPalette);
        }
    }
}

int bitmapBorder::GetRealWidth() const
{
    if (borderBitmap)
        return borderBitmap->GetWidth();
    return 0;
}

int bitmapBorder::GetRealHeight() const
{
    if (borderBitmap)
        return borderBitmap->GetHeight();
    return 0;
}

void bitmapBorder::SetImage(const char* bitmap_name)
{
    if (borderBitmap != NULL) {
        if (strcmp(borderBitmap->get_Name(), bitmap_name) == 0)
            return;
        ResourceManager::Dispose(borderBitmap);
    }
    borderBitmap = ResourceManager::GetBitmap816(bitmap_name);
}

void bitmapBorder::SetPlayerPaletteColors(int whichPlayer)
{
    ::SetPlayerPaletteColors(borderBitmap->GetPalette().Palette, whichPlayer);
    ::SetPlayerPaletteColors(borderBitmap->GetPalette24(), whichPlayer);
}

int bitmapBorder::Main(message& msg)
{
    if (m_sleepCount > 0)
        return 0;
    if (!(status & WIDGET_ACTIVE)) {
        if (msg.id == MESSAGE_WIDGET)
            return border::Main(msg);
        return 0;
    } else if (msg.id == MESSAGE_WIDGET && msg.codeY == id) {
        switch (msg.codeX) {
        case WIDGET_SET_PALETTE:
            SetPalette(reinterpret_cast<const char*>(msg.extra));
            return 1;
        case WIDGET_SET_IMAGE:
            SetImage(reinterpret_cast<const char*>(msg.extra));
            return 1;
        case WIDGET_SET_PLAYER_PALETTE_COLORS:
            SetPlayerPaletteColors(msg.extra);
            return 1;
        }
    }
    return border::Main(msg);
}

bitmapBorder16::bitmapBorder16(int x, int y, int w, int h, int id,
                               const char* image, int style)
{
    initialize(x, y, w, h, id, style);
    if (image)
        borderBitmap16 = ResourceManager::GetBitmap16(image);
    else
        borderBitmap16 = NULL;
}

bitmapBorder16::~bitmapBorder16()
{
    if (borderBitmap16)
        ResourceManager::Dispose(borderBitmap16);
}

// Shares the empty two-argument body.
void bitmapBorder16::zBufferDraw(unsigned short* zBuffer, int id) const {}

void bitmapBorder16::Draw() const
{
    if (borderBitmap16) {
        Bitmap16Bit* screen = gpWindowManager->screenBitmap;
        borderBitmap16->Draw(0, 0, width, height, screen,
            x + parentWindow->x, y + parentWindow->y, false);
    }
}

void bitmapBorder16::Draw2() const
{
    if (borderBitmap16) {
        Bitmap16Bit* screen = gpWindowManager->screenBitmap;
        borderBitmap16->Draw(0, 0, width, height, screen, x, y, false);
    }
}

int bitmapBorder16::GetRealWidth() const
{
    return borderBitmap16 ? borderBitmap16->GetWidth() : 0;
}

// Shares bitmapBorder::GetRealHeight.
int bitmapBorder16::GetRealHeight() const
{
    return borderBitmap16 ? borderBitmap16->GetHeight() : 0;
}

// bitmapBorder::SetImage one class up with the hi-colour loader.
void bitmapBorder16::SetImage(const char* bitmap_name)
{
    if (borderBitmap16 != NULL) {
        if (strcmp(borderBitmap16->get_Name(), bitmap_name) == 0)
            return;
        ResourceManager::Dispose(borderBitmap16);
    }
    borderBitmap16 = ResourceManager::GetBitmap16(bitmap_name);
}

// bitmapBorder::Main one class up, arm for arm. Only two commands survive
// on the 16-bit variant. SET_PALETTE is an EMPTY accepting arm, which is
// what a hi-colour image with no palette to retint leaves.
int bitmapBorder16::Main(message& msg)
{
    if (m_sleepCount > 0)
        return 0;
    if (!(status & WIDGET_ACTIVE)) {
        if (msg.id == MESSAGE_WIDGET)
            return border::Main(msg);
        return 0;
    } else if (msg.id == MESSAGE_WIDGET && msg.codeY == id) {
        switch (msg.codeX) {
        case WIDGET_SET_PALETTE:
            return 1;
        case WIDGET_SET_IMAGE:
            SetImage(reinterpret_cast<const char*>(msg.extra));
            return 1;
        }
    }
    return border::Main(msg);
}
