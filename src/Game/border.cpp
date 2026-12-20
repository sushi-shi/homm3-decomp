#include "va.h"

#include <string>
#include <string.h>

#include "border.h"

#include "bitmap16.h"
#include "bitmap816.h"
#include "palette.h"
#include "resourcemanager.h"
#include "window.h"
#include "wingraph.h"
#include "winmgr.h"

border::border() {}

border::border(int x, int y, int w, int h, int id, int style)
    : widget(x, y, w, h, id, style)
{
}

border::~border()
{
}

void border::initialize(int x, int y, int w, int h, int id, int style)
{
    widget::initialize(x, y, w, h, id, style);
}

int border::Main(message& msg)
{
    short mouseX;
    short mouseY;
    if (is_asleep())
        return 0;

    if (!(status & WIDGET_ACTIVE)) {
        if (msg.id == MESSAGE_WIDGET)
            return widget::Main(msg);
        return 0;
    }

    bool isDisabled = false;
    if (status & WIDGET_DISABLED)
        isDisabled = true;

    switch (msg.id) {
    case MESSAGE_LEFT_BUTTON_DOWN:
        if (isDisabled)
            break;
        // fall through
    case MESSAGE_RIGHT_BUTTON_DOWN:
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
            if (handle_click(true, msg.id == MESSAGE_RIGHT_BUTTON_DOWN))
                return MESSAGE_DISPATCH_CONSUME;
            msg.id = MESSAGE_WIDGET;
            msg.codeY = id;
            return MESSAGE_DISPATCH_FORWARD;
        }
        return 0;

    case MESSAGE_LEFT_BUTTON_UP:
        if (isDisabled)
            break;
        // fall through
    case MESSAGE_RIGHT_BUTTON_UP:
        if (status & WIDGET_SELECTED) {
            status &= ~WIDGET_SELECTED;
            if (handle_click(false, msg.id == MESSAGE_RIGHT_BUTTON_UP))
                return MESSAGE_DISPATCH_CONSUME;
            msg.id = MESSAGE_WIDGET;
            msg.codeX = WIDGET_DESELECT;
            msg.codeY = id;
            return MESSAGE_DISPATCH_FORWARD;
        }
        return 0;
    default:
        break;
    }
    return widget::Main(msg);
}

// Returning false lets Main forward the selection to the parent.
bool border::handle_click(bool down_click, bool right_click)
{
    return false;
}

void border::zBufferDraw(unsigned short* zBuffer, int id) const {}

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
    gpWindowManager->screenBitmap->FillRect(parentWindow->x + x,
        parentWindow->y + y, width, height, color);
}

coloredBorderFrame::coloredBorderFrame(int x, int y, int w, int h, int id,
                                       int color_, int style)
{
    initialize(x, y, w, h, id, style);
    color = color_;
    colorize = false;
}

void coloredBorderFrame::zBufferDraw(unsigned short* zBuffer, int id) const {}

void coloredBorderFrame::Draw() const
{
    if (colorize)
        gpWindowManager->screenBitmap->Colorize(parentWindow->x + x,
            parentWindow->y + y, width, height, color);
    else
        gpWindowManager->screenBitmap->FrameRect(parentWindow->x + x,
            parentWindow->y + y, width, height, color);
}

int coloredBorderFrame::Main(message& msg)
{
    if (is_asleep())
        return 0;
    if (!(status & WIDGET_ACTIVE)) {
        if (msg.id == MESSAGE_WIDGET)
            return border::Main(msg);
        return 0;
    }
    switch (msg.id) {
    case MESSAGE_WIDGET:
        switch (msg.codeX) {
        case WIDGET_SET_COLOR:
            if (msg.codeY == id) {
                color = msg.extra & 0xFFFF;
                return MESSAGE_DISPATCH_CONSUME;
            }
            break;
        case WIDGET_SET_COLORIZE:
            if (msg.codeY == id) {
                colorize = msg.extra != 0;
                return MESSAGE_DISPATCH_CONSUME;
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
            parentWindow->x + x, parentWindow->y + y,
            SCREEN_WIDTH, SCREEN_HEIGHT,
            SCREEN_WIDTH * 2, id);
}

void bitmapBorder::Draw() const
{
    if (borderBitmap)
        borderBitmap->Draw(0, 0, width, height, gpWindowManager->screenBitmap,
            parentWindow->x + x, parentWindow->y + y, true);
}

int bitmapBorder::GetRealWidth() const
{
    return borderBitmap ? borderBitmap->GetWidth() : 0;
}

int bitmapBorder::GetRealHeight() const
{
    return borderBitmap ? borderBitmap->GetHeight() : 0;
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
    if (is_asleep())
        return 0;
    if (!(status & WIDGET_ACTIVE)) {
        if (msg.id == MESSAGE_WIDGET)
            return border::Main(msg);
        return 0;
    }
    switch (msg.id) {
    case MESSAGE_WIDGET:
        if (msg.codeY == id) {
            switch (msg.codeX) {
            case WIDGET_SET_PALETTE:
                SetPalette(reinterpret_cast<const char*>(msg.extra));
                return MESSAGE_DISPATCH_CONSUME;
            case WIDGET_SET_IMAGE:
                SetImage(reinterpret_cast<const char*>(msg.extra));
                return MESSAGE_DISPATCH_CONSUME;
            case WIDGET_SET_PLAYER_PALETTE_COLORS:
                SetPlayerPaletteColors(msg.extra);
                return MESSAGE_DISPATCH_CONSUME;
            }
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

void bitmapBorder16::zBufferDraw(unsigned short* zBuffer, int id) const {}

void bitmapBorder16::Draw() const
{
    if (borderBitmap16)
        borderBitmap16->Draw(0, 0, width, height, gpWindowManager->screenBitmap,
            parentWindow->x + x, parentWindow->y + y, false);
}

// Draw2 takes the stored position as screen coordinates.
void bitmapBorder16::Draw2() const
{
    if (borderBitmap16)
        borderBitmap16->Draw(0, 0, width, height, gpWindowManager->screenBitmap,
            x, y, false);
}

int bitmapBorder16::GetRealWidth() const
{
    return borderBitmap16 ? borderBitmap16->GetWidth() : 0;
}

int bitmapBorder16::GetRealHeight() const
{
    return borderBitmap16 ? borderBitmap16->GetHeight() : 0;
}

void bitmapBorder16::SetImage(const char* bitmap_name)
{
    if (borderBitmap16 != NULL) {
        if (strcmp(borderBitmap16->get_Name(), bitmap_name) == 0)
            return;
        ResourceManager::Dispose(borderBitmap16);
    }
    borderBitmap16 = ResourceManager::GetBitmap16(bitmap_name);
}

// Direct-color bitmaps accept palette messages without changing the image.
int bitmapBorder16::Main(message& msg)
{
    if (is_asleep())
        return 0;
    if (!(status & WIDGET_ACTIVE)) {
        if (msg.id == MESSAGE_WIDGET)
            return border::Main(msg);
        return 0;
    }
    switch (msg.id) {
    case MESSAGE_WIDGET:
        if (msg.codeY == id) {
            switch (msg.codeX) {
            case WIDGET_SET_PALETTE:
                return MESSAGE_DISPATCH_CONSUME;
            case WIDGET_SET_IMAGE:
                SetImage(reinterpret_cast<const char*>(msg.extra));
                return MESSAGE_DISPATCH_CONSUME;
            }
        }
    }
    return border::Main(msg);
}
