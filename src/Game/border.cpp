#include "va.h"

// Evidence for <string>: SoD 3.1's border object ends in the guarded
// initializer pair the library's stream headers leave (0x4973a0, 0x4973c0);
// ours has it only with a header that includes them.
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

// Ordinary source-local body, inlined in the three derived constructors.
DC_ADDRESS(0x05433c, 0x3c)
MAC_ADDRESS(0x05e244, 0x38)
DC_LOC(34, 2)
border::border() {}

VA_COMPGEN(0x0044fee0, 0x21, SCALAR_DELETING_DTOR, border)

VA(0x0044ff10, 0x32)
DC_ADDRESS(0x054378, 0x60)
MAC_ADDRESS(0x05e27c, 0x50)
OD_ADDRESS(0x495ee0, 0x47)
DC_LOC(47, 3)
border::border(int x, int y, int w, int h, int id, int style)
    : widget(x, y, w, h, id, style)
{
}

VA(0x0044ff50, 0xB)
DC_ADDRESS(0x0543d8, 0x2e)
MAC_ADDRESS(0x05e2cc, 0x60)
OD_ADDRESS(0x495f40, 0x24)
DC_LOC(62, 2)
border::~border()
{
}

// Complete removes widget's focusable storage (see widget.h), and the
// parameter with it: the /Od SoD 3.1 body (0x495f70) takes six arguments
// (ret 0x18) where Dreamcast's takes a seventh `focusable`, and its four
// derived constructors push six. The derived constructors inline this
// forwarding call to widget::initialize.
DC_ADDRESS(0x054408, 0x36)
MAC_ADDRESS(0x05e32c, 0x20)
DC_LOC(67, 4)
void border::initialize(int x, int y, int w, int h, int id, int style)
{
    widget::initialize(x, y, w, h, id, style);
}

VA(0x0044ff60, 0x1CD)
DC_ADDRESS(0x054440, 0x150)
MAC_ADDRESS(0x05e34c, 0x230)
OD_ADDRESS(0x495fc0, 0x29e)
DC_LOC(74, 76)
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
                return 1;
            msg.id = MESSAGE_WIDGET;
            msg.codeY = id;
            return 2;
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

// E:\gamedcs\border.cpp:153/154. The DC body returns zero; its public
// UAA_N_N0 signature proves native bool for the return and both
// parameters. Shares iconWidget's body.
DC_ADDRESS(0x054590, 0x4)
MAC_ADDRESS(0x05e57c, 0x8)
DC_LOC(153, 2)  // DC stub
bool border::handle_click(bool down_click, bool right_click)
{
    return false;
}

// Shares textWidget's empty two-argument body.
DC_ADDRESS(0x054594, 0x4)
MAC_ADDRESS(0x05e584, 0x4)
DC_LOC(158, 2)  // DC stub
void border::zBufferDraw(unsigned short* zBuffer, int id) const {}

// Shares the empty no-argument body.
DC_ADDRESS(0x054598, 0x4)
MAC_ADDRESS(0x05e588, 0x4)
DC_LOC(161, 2)  // DC stub
void border::Draw() const {}

DC_ADDRESS(0x05459c, 0x78)
DC_LOC(174, 5)
coloredBorder::coloredBorder(int x, int y, int w, int h, int id,
                             int color_, int style)
{
    initialize(x, y, w, h, id, style);
    color = color_;
}

DC_ADDRESS(0x054614, 0x4)
DC_LOC(182, 2)  // DC stub
void coloredBorder::zBufferDraw(unsigned short* zBuffer, int id) const {}

DC_ADDRESS(0x054618, 0x38)
DC_LOC(185, 3)
void coloredBorder::Draw() const
{
    gpWindowManager->screenBitmap->FillRect(parentWindow->x + x,
        parentWindow->y + y, width, height, color);
}

// Six of the seven arguments go to
// widget::initialize in x,y,w,h,id,style order; the sixth argument is the
// colour stored at +0x30, which fixes the DC parameter order (..., int
// color_, int style). The colorize flag at +0x34 is a byte.
//
// widget::initialize runs in the constructor BODY, not a base initializer.
VA(0x00450130, 0x6D)
DC_ADDRESS(0x054650, 0x80)
MAC_ADDRESS(0x05e58c, 0x88)  // anchor-bracket + arity (`ret 0x1c`)
OD_ADDRESS(0x496560, 0x86)
DC_LOC(201, 6)
coloredBorderFrame::coloredBorderFrame(int x, int y, int w, int h, int id,
                                       int color_, int style)
{
    initialize(x, y, w, h, id, style);
    color = color_;
    colorize = false;
}

VA_COMPGEN(0x004501a0, 0x21, SCALAR_DELETING_DTOR, coloredBorderFrame)

// CodeView dc 0x54dd8: CV_fldattr_t.compgenx marks this destructor as
// implicit.
VA_COMPGEN(0x004501d0, 0xB, IMPLICIT_DTOR, coloredBorderFrame)
MAC_COMPGEN_ADDRESS(0x05ef68, 0x60, IMPLICIT_DTOR, coloredBorderFrame)

// Shares the empty two-argument body with border and textWidget.
DC_ADDRESS(0x0546d0, 0x4)
MAC_ADDRESS(0x05e614, 0x4)
DC_LOC(210, 2)  // DC stub
void coloredBorderFrame::zBufferDraw(unsigned short* zBuffer, int id) const {}

VA(0x004501e0, 0x5B)
DC_ADDRESS(0x0546d4, 0x6e)
MAC_ADDRESS(0x05e618, 0xa4)
OD_ADDRESS(0x4966b0, 0xb8)
DC_LOC(213, 6)
void coloredBorderFrame::Draw() const
{
    if (colorize)
        gpWindowManager->screenBitmap->Colorize(parentWindow->x + x,
            parentWindow->y + y, width, height, color);
    else
        gpWindowManager->screenBitmap->FrameRect(parentWindow->x + x,
            parentWindow->y + y, width, height, color);
}

VA(0x00450240, 0x82)
DC_ADDRESS(0x054744, 0x7c)
MAC_ADDRESS(0x05e6bc, 0xe4)
OD_ADDRESS(0x4967a0, 0xe5)
DC_LOC(221, 45)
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

VA(0x004502d0, 0x8C)
DC_ADDRESS(0x0547c0, 0xa0)
MAC_ADDRESS(0x05e7a0, 0x9c)
OD_ADDRESS(0x4968c0, 0x9a)
DC_LOC(280, 11)
bitmapBorder::bitmapBorder(int x, int y, int w, int h, int id,
                           const char* image, int style)
{
    initialize(x, y, w, h, id, style);
    if (image)
        borderBitmap = ResourceManager::GetBitmap816(image);
    else
        borderBitmap = NULL;
}

VA_COMPGEN(0x00450360, 0x21, SCALAR_DELETING_DTOR, bitmapBorder)

VA(0x00450390, 0x5B)
DC_ADDRESS(0x054860, 0x3c)
MAC_ADDRESS(0x05e83c, 0x7c)
OD_ADDRESS(0x4969d0, 0x69)
DC_LOC(294, 4)
bitmapBorder::~bitmapBorder()
{
    if (borderBitmap)
        ResourceManager::Dispose(borderBitmap);
}

VA(0x004503f0, 0x55)
DC_ADDRESS(0x05489c, 0x60)
MAC_ADDRESS(0x05e8b8, 0x7c)
OD_ADDRESS(0x496a60, 0x7a)
DC_LOC(301, 4)
void bitmapBorder::zBufferDraw(unsigned short* zBuffer, int id) const
{
    if (borderBitmap)
        borderBitmap->zBufferDraw(0, 0, width, height, zBuffer,
            parentWindow->x + x, parentWindow->y + y,
            WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT,
            WINDOW_SCREEN_WIDTH * 2, id);
}

VA(0x00450450, 0x44)
DC_ADDRESS(0x0548fc, 0x4a)
MAC_ADDRESS(0x05e934, 0x70)
OD_ADDRESS(0x496b00, 0x6d)
DC_LOC(307, 4)
void bitmapBorder::Draw() const
{
    if (borderBitmap)
        borderBitmap->Draw(0, 0, width, height, gpWindowManager->screenBitmap,
            parentWindow->x + x, parentWindow->y + y, true);
}

VA(0x004504a0, 0xE)
DC_ADDRESS(0x054948, 0x20)
MAC_ADDRESS(0x05e9a4, 0x1c)
DC_LOC(313, 2)
int bitmapBorder::GetRealWidth() const
{
    return borderBitmap ? borderBitmap->GetWidth() : 0;
}

VA(0x004504b0, 0xE)
DC_ADDRESS(0x054968, 0x20)
MAC_ADDRESS(0x05e9c0, 0x1c)
DC_LOC(318, 2)
int bitmapBorder::GetRealHeight() const
{
    return borderBitmap ? borderBitmap->GetHeight() : 0;
}

// Inlined in Main's SET_PALETTE arm.
DC_ADDRESS(0x054988, 0x38)
MAC_ADDRESS(0x05e9dc, 0x6c)
DC_LOC(323, 12)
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

VA(0x004504c0, 0x5B)
DC_ADDRESS(0x0549c0, 0x2a)
MAC_ADDRESS(0x05ea48, 0x74)
OD_ADDRESS(0x496ca0, 0x5d)
DC_LOC(338, 6)
void bitmapBorder::SetImage(const char* bitmap_name)
{
    if (borderBitmap != NULL) {
        if (strcmp(borderBitmap->get_Name(), bitmap_name) == 0)
            return;
        ResourceManager::Dispose(borderBitmap);
    }
    borderBitmap = ResourceManager::GetBitmap816(bitmap_name);
}

VA(0x00450520, 0x2D)
DC_ADDRESS(0x0549ec, 0x34)
MAC_ADDRESS(0x05eabc, 0x50)
OD_ADDRESS(0x496d40, 0x48)
DC_LOC(347, 5)
void bitmapBorder::SetPlayerPaletteColors(int whichPlayer)
{
    ::SetPlayerPaletteColors(borderBitmap->GetPalette().Palette, whichPlayer);
    ::SetPlayerPaletteColors(borderBitmap->GetPalette24(), whichPlayer);
}

VA(0x00450550, 0x132)
DC_ADDRESS(0x054a20, 0x76)
MAC_ADDRESS(0x05eb0c, 0xd8)
OD_ADDRESS(0x496da0, 0xeb)
DC_LOC(355, 39)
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
                return 1;
            case WIDGET_SET_IMAGE:
                SetImage(reinterpret_cast<const char*>(msg.extra));
                return 1;
            case WIDGET_SET_PLAYER_PALETTE_COLORS:
                SetPlayerPaletteColors(msg.extra);
                return 1;
            }
        }
    }
    return border::Main(msg);
}

VA(0x00450690, 0x8C)
DC_ADDRESS(0x054a98, 0xd0)
MAC_ADDRESS(0x05ebe4, 0x9c)
OD_ADDRESS(0x496ed0, 0x9a)
DC_LOC(398, 7)
bitmapBorder16::bitmapBorder16(int x, int y, int w, int h, int id,
                               const char* image, int style)
{
    initialize(x, y, w, h, id, style);
    if (image)
        borderBitmap16 = ResourceManager::GetBitmap16(image);
    else
        borderBitmap16 = NULL;
}

VA_COMPGEN(0x00450720, 0x21, SCALAR_DELETING_DTOR, bitmapBorder16)

VA(0x00450750, 0x5B)
DC_ADDRESS(0x054b68, 0x3c)
MAC_ADDRESS(0x05ec80, 0x7c)
OD_ADDRESS(0x496fe0, 0x69)
DC_LOC(408, 4)
bitmapBorder16::~bitmapBorder16()
{
    if (borderBitmap16)
        ResourceManager::Dispose(borderBitmap16);
}

// Shares the empty two-argument body.
DC_ADDRESS(0x054ba4, 0x4)
MAC_ADDRESS(0x05ecfc, 0x4)
DC_LOC(415, 2)  // DC stub
void bitmapBorder16::zBufferDraw(unsigned short* zBuffer, int id) const {}

VA(0x004507b0, 0x55)
DC_ADDRESS(0x054ba8, 0x48)
MAC_ADDRESS(0x05ed00, 0x8c)
OD_ADDRESS(0x497090, 0x6d)
DC_LOC(419, 4)
void bitmapBorder16::Draw() const
{
    if (borderBitmap16)
        borderBitmap16->Draw(0, 0, width, height, gpWindowManager->screenBitmap,
            parentWindow->x + x, parentWindow->y + y, false);
}

VA(0x00450810, 0x44)
DC_ADDRESS(0x054bf0, 0x3a)
MAC_ADDRESS(0x05ed8c, 0x78)
OD_ADDRESS(0x497120, 0x57)
DC_LOC(425, 4)
void bitmapBorder16::Draw2() const
{
    if (borderBitmap16)
        borderBitmap16->Draw(0, 0, width, height, gpWindowManager->screenBitmap,
            x, y, false);
}

// Shares bitmapBorder::GetRealWidth: both bitmap types put Width at +0x24
// after their resource base.
DC_ADDRESS(0x054c2c, 0x20)
MAC_ADDRESS(0x05ee04, 0x1c)
DC_LOC(431, 2)
int bitmapBorder16::GetRealWidth() const
{
    return borderBitmap16 ? borderBitmap16->GetWidth() : 0;
}

// Shares bitmapBorder::GetRealHeight.
DC_ADDRESS(0x054c4c, 0x20)
MAC_ADDRESS(0x05ee20, 0x1c)
DC_LOC(436, 2)
int bitmapBorder16::GetRealHeight() const
{
    return borderBitmap16 ? borderBitmap16->GetHeight() : 0;
}

// bitmapBorder::SetImage one class up with the
// hi-colour loader. No VA: inlined into Main.
DC_ADDRESS(0x054c6c, 0x2c)
MAC_ADDRESS(0x05ee3c, 0x74)
DC_LOC(441, 6)
void bitmapBorder16::SetImage(const char* bitmap_name)
{
    if (borderBitmap16 != NULL) {
        if (strcmp(borderBitmap16->get_Name(), bitmap_name) == 0)
            return;
        ResourceManager::Dispose(borderBitmap16);
    }
    borderBitmap16 = ResourceManager::GetBitmap16(bitmap_name);
}

// bitmapBorder::Main one class up, arm for arm.
// Only two commands survive on the 16-bit variant. SET_PALETTE is an EMPTY
// accepting arm, which is what a hi-colour image with no palette to retint
// leaves. The SET_IMAGE arm calls bitmapBorder16::SetImage, inlined here
// (Main is its only caller).
VA(0x00450860, 0xC6)
DC_ADDRESS(0x054c98, 0x84)
MAC_ADDRESS(0x05eeb0, 0xb0)
OD_ADDRESS(0x4972b0, 0xba)
DC_LOC(449, 33)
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
                return 1;
            case WIDGET_SET_IMAGE:
                SetImage(reinterpret_cast<const char*>(msg.extra));
                return 1;
            }
        }
    }
    return border::Main(msg);
}
