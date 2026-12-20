#include "va.h"

#include "dialogbox.h"

#include "border.h"
#include "font.h"
#include "iconwdgt.h"
#include "kb.h"
#include "message.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"

VA(0x0048fdc0, 0x6F)
DC_ADDRESS(0x081748, 0x68)
MAC_ADDRESS(0x0a1500, 0x74)
OD_ADDRESS(0x500000, 0x82)
DC_LOC(36, 3)
TDialogBox::TDialogBox(int winX, int winY, int winWidth,
                       int winHeight, unsigned winType)
    : heroWindow(winX, winY, winWidth, winHeight, winType)
{
    Setup(winX, winY, winWidth, winHeight);
}

VA_COMPGEN(0x0048fe30, 0x21, SCALAR_DELETING_DTOR, TDialogBox)

VA(0x0048fe60, 0x2A)
DC_ADDRESS(0x0817b0, 0x48)
MAC_ADDRESS(0x0a1574, 0x4c)
OD_ADDRESS(0x500100, 0x3b)
DC_LOC(41, 2)
TDialogBox::TDialogBox(unsigned winType)
    : heroWindow(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, winType)
{
}

VA(0x0048fe90, 0x6B)
DC_ADDRESS(0x0817f8, 0x62)
MAC_ADDRESS(0x0a15c0, 0xac)
OD_ADDRESS(0x500150, 0xa8)
DC_LOC(46, 3)
TDialogBox::~TDialogBox()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

// Round the outside dimensions up to 64 pixels. Cover the area with
// 256-pixel background tiles, trimming the final column and row. Lay the
// dialgbox.def frames around the edge in 64-pixel steps.
//
//   Background tiles        Border frame numbers
//   +-------+---+            0 6 6 6 6 1
//   |       |   |            4         5
//   | full  | R |            4         5
//   |       |   |            4         5
//   +-------+---+            4         5
//   |   B   | C |            2 7 7 7 7 3
//   +-------+---+
//   R right strip, B bottom strip, C corner
VA(0x0048ff00, 0x833)
DC_ADDRESS(0x08185c, 0x52e)
MAC_ADDRESS(0x0a166c, 0xa48)
DC_LOC(52, 78)
bool TDialogBox::Setup(int winX, int winY,
                                int winWidth, int winHeight)
{
    int i;
    int j;
    int id = 200;
    x = winX;
    y = winY;

    int tilesWide = winWidth / TILE_SIZE;
    int tilesHigh = winHeight / TILE_SIZE;
    const int tilesWide2 = (winWidth + EDGE_SIZE - 1) / EDGE_SIZE;
    const int tilesHigh2 = (winHeight + EDGE_SIZE - 1) / EDGE_SIZE;
    width = tilesWide2 * EDGE_SIZE;
    height = tilesHigh2 * EDGE_SIZE;

    Widgets.reserve(tilesWide * tilesHigh + tilesWide2 * tilesHigh2);

    for (j = 0; j < tilesHigh; ++j) {
        for (i = 0; i < tilesWide; ++i) {
            Widgets.push_back(new bitmapBorder(
                i * TILE_SIZE, j * TILE_SIZE,
                TILE_SIZE, TILE_SIZE, id++, "diboxbck.pcx", widget::BITMAP_BORDER));
        }
    }

    const int moreWidth = width - tilesWide * TILE_SIZE;
    if (moreWidth > 0) {
        for (j = 0; j < tilesHigh; ++j) {
            Widgets.push_back(new bitmapBorder(
                tilesWide * TILE_SIZE, j * TILE_SIZE,
                moreWidth, TILE_SIZE, id++, "diboxbck.pcx", widget::BITMAP_BORDER));
        }
    }

    const int moreHeight = height - tilesHigh * TILE_SIZE;
    if (moreHeight > 0) {
        for (j = 0; j < tilesWide; ++j) {
            Widgets.push_back(new bitmapBorder(
                j * TILE_SIZE, tilesHigh * TILE_SIZE,
                TILE_SIZE, moreHeight, id++, "diboxbck.pcx", widget::BITMAP_BORDER));
        }
    }

    if (moreWidth > 0 && moreHeight > 0) {
        Widgets.push_back(new bitmapBorder(
            tilesWide * TILE_SIZE, tilesHigh * TILE_SIZE,
            moreWidth, moreHeight, id++, "diboxbck.pcx", widget::BITMAP_BORDER));
    }

    beginID = id;

    Widgets.push_back(new iconWidget(
        0, 0, EDGE_SIZE, EDGE_SIZE, id++, "dialgbox.def",
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(
        width - EDGE_SIZE, 0, EDGE_SIZE, EDGE_SIZE, id++, "dialgbox.def",
        1, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(
        0, height - EDGE_SIZE, EDGE_SIZE, EDGE_SIZE, id++, "dialgbox.def",
        2, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(
        width - EDGE_SIZE, height - EDGE_SIZE,
        EDGE_SIZE, EDGE_SIZE, id++, "dialgbox.def",
        3, 0, false, 0, widget::ICON_WIDGET));

    for (i = 1; i < tilesWide2 - 1; ++i) {
        Widgets.push_back(new iconWidget(
            i * EDGE_SIZE, 0, EDGE_SIZE, EDGE_SIZE,
            id++, "dialgbox.def", 6, 0, false, 0,
            widget::ICON_WIDGET));
        Widgets.push_back(new iconWidget(
            i * EDGE_SIZE, height - EDGE_SIZE,
            EDGE_SIZE, EDGE_SIZE, id++, "dialgbox.def",
            7, 0, false, 0, widget::ICON_WIDGET));
    }

    for (i = 1; i < tilesHigh2 - 1; ++i) {
        Widgets.push_back(new iconWidget(
            0, i * EDGE_SIZE, EDGE_SIZE, EDGE_SIZE,
            id++, "dialgbox.def", 4, 0, false, 0,
            widget::ICON_WIDGET));
        Widgets.push_back(new iconWidget(
            width - EDGE_SIZE, i * EDGE_SIZE,
            EDGE_SIZE, EDGE_SIZE, id++, "dialgbox.def",
            5, 0, false, 0, widget::ICON_WIDGET));
    }

    endID = id - 1;
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }

    return true;
}

VA_COMPGEN(0x00490740, 0x21, SCALAR_DELETING_DTOR, CTextDialog)

VA_COMPGEN(0x00490770, 0x6B, IMPLICIT_DTOR, CTextDialog)
MAC_COMPGEN_ADDRESS(0x0a23a8, 0x60, IMPLICIT_DTOR, CTextDialog)

// Dead in retail (never called; SoD 3.1 /Od 0x500e40, unconfirmed in Complete):
// Callers construct an empty text dialog and supply its contents later.
DC_ADDRESS(0x081d8c, 0x74)
OD_ADDRESS(0x500e40, 0x74)
DC_LOC(139, 5)
CTextDialog::CTextDialog(const char* cText, font* pFont, unsigned winType)
    : TDialogBox(winType)
{
    pTextWidget = NULL;
    Setup(cText, pFont);
}

VA(0x004907e0, 0x31)
DC_ADDRESS(0x081e00, 0x38)
MAC_ADDRESS(0x0a20b4, 0x40)
OD_ADDRESS(0x500f60, 0x37)
DC_LOC(146, 3)
CTextDialog::CTextDialog(unsigned winType)
    : TDialogBox(winType)
{
    pTextWidget = NULL;
}

VA(0x00490820, 0x26B)
DC_ADDRESS(0x081e38, 0xc8)
MAC_ADDRESS(0x0a20f4, 0x17c)
OD_ADDRESS(0x500fb0, 0x12b)
DC_LOC(151, 21)
bool CTextDialog::Setup(const char* cText, font* pFont)
{
    int winX;
    int winY;
    int winWidth;
    int winHeight;

    CalcDimensions(cText, pFont, winX, winY, winWidth, winHeight);
    x = winX;
    y = winY;
    width = winWidth;
    height = winHeight;
    TDialogBox::Setup(winX, winY, winWidth, winHeight);

    pTextWidget = new textWidget(
        20, 40, winWidth - 40, winHeight - 40,
        cText, pFont->get_Name(), font::PRIMARY, -1,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET);
    Widgets.push_back(pTextWidget);
    AddWidget(pTextWidget, -1);
    return true;
}

VA(0x00490a90, 0x8C)
DC_ADDRESS(0x081f00, 0x98)
MAC_ADDRESS(0x0a2270, 0xd4)
DC_LOC(175, 22)
void CTextDialog::CalcDimensions(const char* cText, font* pFont,
                                 int& winX, int& winY,
                                 int& winWidth, int& winHeight)
{
    int lines = pFont->LineLength(cText, 344);
    winHeight = lines * pFont->fs.height;
    winWidth = pFont->LongestLineWidth(cText);
    if (winWidth > 344)
        winWidth = pFont->LongestWrappedLineWidth(cText, 344);

    winWidth = (winWidth + EDGE_SIZE - 1) & ~(EDGE_SIZE - 1);
    winWidth += 40;
    winHeight += 40;
    winX = (SCREEN_WIDTH - winWidth) / 2;
    winY = (SCREEN_HEIGHT - winHeight) / 2;
}

VA(0x00490b20, 0x2C)
DC_ADDRESS(0x081f98, 0x16)
MAC_ADDRESS(0x0a2344, 0x2c)
OD_ADDRESS(0x501220, 0x46)
DC_LOC(200, 5)
int CTextDialog::ExitDialog(message& msg)
{
    msg.id = MESSAGE_WIDGET;
    gpWindowManager->dialogReturn = msg.codeY;
    msg.codeY = widget::WIDGET_END_DIALOG;
    msg.codeX = widget::WIDGET_END_DIALOG;
    return MESSAGE_DISPATCH_FORWARD;
}

VA(0x00490b50, 0x17)
DC_ADDRESS(0x081fb0, 0x50)
MAC_ADDRESS(0x0a2370, 0x38)
OD_ADDRESS(0x501280, 0x33)
DC_LOC(211, 6)
void CTextDialog::UpdateText(const char* cNewText)
{
    if (pTextWidget)
        pTextWidget->SetText(cNewText);
}
